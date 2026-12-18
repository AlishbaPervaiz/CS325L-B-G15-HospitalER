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

#define STAY_SECONDS 20          /* how long a patient keeps a room */

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;  /* protects: */
static char doctors[4] = "111";              /* 1 = available */
static char rooms[ROOMS + 1] = "00000";      /* 1 = occupied */
static time_t free_at[ROOMS];

static sem_t free_rooms;                     /* counts free rooms */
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

static int use_best_fit = 0;

static void assign(const struct admit_msg *m) {
    struct assignment a = { .patient_id = m->patient_id, .priority = m->priority,
                            .need = m->priority == 1 ? 4 : m->priority == 2 ? 2 : 1,
                            .best_fit = use_best_fit };
    printf("\nReceived patient %d, priority %d\n", m->patient_id, m->priority);

    if (sem_trywait(&free_rooms) < 0) {
        printf("All rooms busy, patient %d waits...\n", m->patient_id);
        sem_wait(&free_rooms);
    }

    a.doctor = pick_doctor(a.patient_id);
    int room = a.doctor < 0 ? -1 : pick_room(&a);
    if (room < 1 || room > ROOMS) {
        printf("No suitable room for patient %d (needs size %d)\n", a.patient_id, a.need);
        sem_post(&free_rooms);             /* the room was not used */
        return;
    }

    pthread_mutex_lock(&lock);
    rooms[room - 1] = '1';
    free_at[room - 1] = time(NULL) + STAY_SECONDS;
    pthread_mutex_unlock(&lock);
    printf("Patient %d: doctor %d, room %d (size %d, needs %d)\n",
           a.patient_id, a.doctor, room, ROOM_SIZE[room - 1], a.need);
}

static void *allocator_thread(void *arg) {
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
        while (read(in, &m, sizeof m) == (ssize_t)sizeof m)
            assign(&m);
        close(in);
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
                sem_post(&free_rooms);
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

    sem_init(&free_rooms, 0, ROOMS);
    load_doctors();

    pthread_t monitor, allocator;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 256 * 1024);   /* non-default stack size */
    if (pthread_create(&monitor, &attr, monitor_thread, NULL) != 0 ||
        pthread_create(&allocator, NULL, allocator_thread, NULL) != 0) {
        fprintf(stderr, "pthread_create failed\n");
        return 1;
    }
    pthread_attr_destroy(&attr);
    printf("Rooms module waiting for patients. Press Ctrl+C to stop.\n");

    int sig;
    while (sigwait(&set, &sig) == 0 && sig != SIGINT)
        load_doctors();            /* SIGUSR1 */

    stopping = 1;
    pthread_cancel(allocator);     /* it may be waiting in open, read or sem_wait */
    pthread_join(allocator, NULL);
    pthread_join(monitor, NULL);
    sem_destroy(&free_rooms);
    unlink(FIFO_M1_M2);
    printf("\nRooms module stopped cleanly.\n");
    return 0;
}
