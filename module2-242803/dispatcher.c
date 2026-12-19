/* Rooms module: a monitor thread and an allocator thread. */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "../app/messages.h"
#include "assignment.h"
#include <mqueue.h>
#include "../app/mci_queues.h"

#define STAY_SECONDS 20          /* how long a patient keeps a room */

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;  /* protects: */
static char doctors[4] = "111";              /* 1 = available */
static char rooms[ROOMS + 1] = "00000";      /* 1 = occupied */
static time_t free_at[ROOMS];

static pthread_cond_t room_freed = PTHREAD_COND_INITIALIZER;  /* signalled when a room frees or a patient arrives */
static volatile sig_atomic_t stopping = 0;

static void load_doctors(void) {
    char text[4] = "";
    FILE *f = fopen("doctors.txt", "r");
    int ok = f && fscanf(f, "%3s", text) == 1 &&
             strlen(text) == 3 && strspn(text, "01") == 3;
    if (f) fclose(f);
    if (ok) {
        pthread_mutex_lock(&lock);
        strcpy(doctors, text);
        pthread_mutex_unlock(&lock);
    } else {
        printf("doctors.txt is missing or wrong, keeping old list\n");
    }
    printf("Doctor availability (1,2,3): %s\n", ok ? text : doctors);
}

/* Child processes must not inherit our blocked signals. */
static void unblock_signals(void) {
    sigset_t none;
    sigemptyset(&none);
    sigprocmask(SIG_SETMASK, &none, NULL);
}

static int wait_worker(pid_t pid) {
    int status;
    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        return -1;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) < 1 || WEXITSTATUS(status) > 99)
        return -1;
    return WEXITSTATUS(status);
}

static int pick_doctor(int patient_id) {
    char id[12], list[4];
    snprintf(id, sizeof id, "%d", patient_id);
    pthread_mutex_lock(&lock);
    strcpy(list, doctors);
    pthread_mutex_unlock(&lock);

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return -1;
    }
    if (pid == 0) {
        unblock_signals();
        execl("./doctor_worker", "doctor_worker", id, list, (char *)NULL);
        perror("execl");
        _exit(127);
    }
    return wait_worker(pid);
}

static int pick_room(struct assignment *a) {
    pthread_mutex_lock(&lock);
    strcpy(a->rooms, rooms);
    pthread_mutex_unlock(&lock);

    int fd[2];
    if (pipe(fd) < 0) {
        perror("pipe");
        return -1;
    }
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        return -1;
    }
    if (pid == 0) {
        unblock_signals();
        close(fd[1]);
        dup2(fd[0], STDIN_FILENO);
        close(fd[0]);
        execl("./room_worker", "room_worker", (char *)NULL);
        perror("execl");
        _exit(127);
    }
    close(fd[0]);
    if (write(fd[1], a, sizeof *a) != (ssize_t)sizeof *a)
        perror("write");
    close(fd[1]);
    return wait_worker(pid);
}

/* ---- Mass Casualty (Module 2) ---- */
static int mci_on = 0;                       /* protected by lock */
static mqd_t ctrl_q = (mqd_t)-1;             /* /er_ctrl_m2: ON / OFF from controller */
static mqd_t status_q = (mqd_t)-1;           /* /er_status: reports to controller */

static void report(const char *text) {
    if (status_q == (mqd_t)-1) return;
    if (mq_send(status_q, text, strlen(text) + 1, PRIO_NORMAL) < 0)
        perror("mq_send status");
}

static void *mci_thread(void *arg) {
    char msg[MQ_MSG_SIZE + 1];
    unsigned prio;
    (void)arg;
    if (ctrl_q == (mqd_t)-1) return NULL;
    while (!stopping) {
        ssize_t n = mq_receive(ctrl_q, msg, MQ_MSG_SIZE, &prio);
        if (n < 0) {
            if (errno == EAGAIN) { usleep(200000); continue; }
            perror("mq_receive");
            break;
        }
        msg[n] = '\0';
        int on = strcmp(msg, "ON") == 0;
        pthread_mutex_lock(&lock);
        mci_on = on;
        pthread_mutex_unlock(&lock);
        printf("Mass Casualty mode %s\n", on ? "ON" : "OFF");
        report(on ? "M2: mode ON" : "M2: mode OFF");
    }
    return NULL;
}

static int use_best_fit = 0;

static int fits_free(int need) {          /* caller must hold lock */
    for (int i = 0; i < ROOMS; i++)
        if (rooms[i] == '0' && ROOM_SIZE[i] >= need) return 1;
    return 0;
}

static void unlock_mutex(void *arg) {
    pthread_mutex_unlock((pthread_mutex_t *)arg);
}

/* Waiting list: the reader thread fills it, the allocator takes from it. */
#define PENDING_MAX 64
static struct admit_msg pending[PENDING_MAX];      /* protected by lock */
static int npending = 0;

static int need_of(int priority) {
    return priority == 1 ? 4 : priority == 2 ? 2 : 1;
}

/* Caller holds lock. Returns the index of the patient to serve now, or -1.
   Mode OFF: first come, first served.
   Mode ON: among patients who fit a free room, the most urgent (lowest priority
   number) goes first, so a critical patient is not stuck behind normal ones. */
static int pick_next(void) {
    if (npending == 0) return -1;
    if (!mci_on)
        return fits_free(need_of(pending[0].priority)) ? 0 : -1;
    int best = -1;
    for (int i = 0; i < npending; i++) {
        if (!fits_free(need_of(pending[i].priority))) continue;
        if (best < 0 || pending[i].priority < pending[best].priority) best = i;
    }
    return best;
}

static void assign(const struct admit_msg *m) {
    struct assignment a = { .patient_id = m->patient_id, .priority = m->priority,
                            .need = m->priority == 1 ? 4 : m->priority == 2 ? 2 : 1,
                            .best_fit = use_best_fit };
    a.doctor = pick_doctor(a.patient_id);
    int room = a.doctor < 0 ? -1 : pick_room(&a);
    if (room < 1 || room > ROOMS) {
        printf("No suitable room for patient %d (needs size %d)\n", a.patient_id, a.need);
        return;
    }

    pthread_mutex_lock(&lock);
    rooms[room - 1] = '1';
    free_at[room - 1] = time(NULL) + STAY_SECONDS;
    int mode_on = mci_on;
    pthread_mutex_unlock(&lock);
    printf("Patient %d: doctor %d, room %d (size %d, needs %d)\n",
           a.patient_id, a.doctor, room, ROOM_SIZE[room - 1], a.need);

    char text[MQ_MSG_SIZE];
    snprintf(text, sizeof text, "M2: patient %d room %d mode %s",
             a.patient_id, room, mode_on ? "ON" : "OFF");
    report(text);

    /* Step 11: tell Module 3 to run a lab test (non-blocking: skipped if lab module is not running) */
    {
        struct lab_request lr;
        memset(&lr, 0, sizeof lr);
        lr.patient_id = a.patient_id;
        lr.priority = a.priority;
        snprintf(lr.test, sizeof lr.test, "%s", "cbc");
        int lfd = open(FIFO_M2_M3, O_WRONLY | O_NONBLOCK);
        if (lfd >= 0) {
            if (write(lfd, &lr, sizeof lr) != (ssize_t)sizeof lr)
                perror("lab request");
            close(lfd);
        } else {
            printf("Lab module not running, test not sent for patient %d\n", a.patient_id);
        }
    }
}

/* Reads patients from Module 1 as soon as they arrive, even while rooms are full. */
static void *reader_thread(void *arg) {
    (void)arg;
    for (;;) {
        if (mkfifo(FIFO_M1_M2, 0600) < 0 && errno != EEXIST) {
            perror("mkfifo");
            return NULL;
        }
        int in = open(FIFO_M1_M2, O_RDONLY);   /* waits for Module 1 */
        if (in < 0) {
            perror("open");
            return NULL;
        }
        struct admit_msg m;
        while (read(in, &m, sizeof m) == (ssize_t)sizeof m) {
            printf("\nReceived patient %d, priority %d\n", m.patient_id, m.priority);
            pthread_mutex_lock(&lock);
            if (npending < PENDING_MAX)
                pending[npending++] = m;
            else
                printf("Waiting list full, patient %d dropped\n", m.patient_id);
            pthread_mutex_unlock(&lock);
            pthread_cond_broadcast(&room_freed);
        }
        close(in);
    }
}

/* Takes the next patient from the waiting list and gives a doctor and a room. */
static void *allocator_thread(void *arg) {
    (void)arg;
    for (;;) {
        struct admit_msg m;
        int announced = 0;

        pthread_mutex_lock(&lock);
        pthread_cleanup_push(unlock_mutex, &lock);   /* unlock if thread is cancelled */
        int i;
        while ((i = pick_next()) < 0) {
            if (npending > 0 && !announced) {
                printf("All rooms busy, %d patient(s) waiting...\n", npending);
                announced = 1;
            }
            pthread_cond_wait(&room_freed, &lock);
        }
        if (mci_on && i > 0)
            printf("Mass casualty mode: patient %d goes before %d earlier patient(s)\n",
                   pending[i].patient_id, i);
        m = pending[i];
        for (int j = i; j < npending - 1; j++)
            pending[j] = pending[j + 1];
        npending--;
        pthread_cleanup_pop(1);                      /* unlocks */

        assign(&m);
    }
}

/* Every second: free the rooms whose patients have finished. */
static void *monitor_thread(void *arg) {
    (void)arg;
    while (!stopping) {
        sleep(1);
        for (int i = 0; i < ROOMS; i++) {
            int freed = 0;
            pthread_mutex_lock(&lock);
            if (rooms[i] == '1' && time(NULL) >= free_at[i]) {
                rooms[i] = '0';
                freed = 1;
            }
            pthread_mutex_unlock(&lock);
            if (freed) {
                printf("Room %d is free again\n", i + 1);
                pthread_cond_broadcast(&room_freed);
            }
        }
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    use_best_fit = argc > 1 && strcmp(argv[1], "best") == 0;
    printf("Algorithm: %s\n", use_best_fit ? "Best Fit" : "First Fit");

    sigset_t set;                  /* blocked in all threads, read by sigwait */
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGUSR1);
    pthread_sigmask(SIG_BLOCK, &set, NULL);

    load_doctors();

    pthread_t monitor, allocator, reader;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 256 * 1024);   /* non-default stack size */
    if (pthread_create(&monitor, &attr, monitor_thread, NULL) != 0 ||
        pthread_create(&allocator, NULL, allocator_thread, NULL) != 0 ||
        pthread_create(&reader, NULL, reader_thread, NULL) != 0) {
        fprintf(stderr, "pthread_create failed\n");
        return 1;
    }
    pthread_attr_destroy(&attr);

    struct mq_attr mqa = { .mq_maxmsg = MQ_MAX_MSG, .mq_msgsize = MQ_MSG_SIZE };
    ctrl_q = mq_open(MQ_CTRL_M2, O_CREAT | O_RDONLY | O_NONBLOCK, 0600, &mqa);
    if (ctrl_q == (mqd_t)-1) perror("mq_open ctrl");
    status_q = mq_open(MQ_STATUS, O_CREAT | O_WRONLY | O_NONBLOCK, 0600, &mqa);
    if (status_q == (mqd_t)-1) perror("mq_open status");
    pthread_t mci;
    if (pthread_create(&mci, NULL, mci_thread, NULL) != 0) {
        fprintf(stderr, "mci pthread_create failed\n");
        return 1;
    }
    printf("Rooms module waiting for patients. Press Ctrl+C to stop.\n");

    int sig;
    while (sigwait(&set, &sig) == 0 && sig != SIGINT)
        load_doctors();            /* SIGUSR1 */

    stopping = 1;
    pthread_cancel(allocator);     /* it may be waiting in cond wait */
    pthread_cancel(reader);        /* it may be waiting in open or read */
    pthread_join(allocator, NULL);
    pthread_join(reader, NULL);
    pthread_join(monitor, NULL);
    pthread_join(mci, NULL);
    if (ctrl_q != (mqd_t)-1) mq_close(ctrl_q);
    if (status_q != (mqd_t)-1) mq_close(status_q);
    pthread_cond_destroy(&room_freed);
    unlink(FIFO_M1_M2);
    printf("\nRooms module stopped cleanly.\n");
    return 0;
}
