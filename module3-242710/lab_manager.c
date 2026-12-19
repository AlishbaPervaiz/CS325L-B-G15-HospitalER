/* Lab manager (Andleeb), step 5: threads, semaphore, mutex.
   Reader thread: FIFO -> queue (mutex + condition variable).
   Worker threads: take requests from the queue; a semaphore allows
   at most MAX_CONCURRENT lab tests at the same time.
   Main thread: waits for Ctrl+C (SIGINT), then shuts down cleanly. */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <mqueue.h>
#include "../app/messages.h"
#include "../app/mci_queues.h"

#define TEST_TIMEOUT   5      /* seconds a test may run */
#define MAX_CONCURRENT 2      /* semaphore: tests running at once */
#define WORKERS        3      /* worker threads (more than MAX_CONCURRENT) */
#define QUEUE_MAX      64

static struct lab_request queue[QUEUE_MAX];   /* protected by qlock */
static int qcount = 0;                        /* protected by qlock */
static int stopping = 0;                      /* protected by qlock */
static pthread_mutex_t qlock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t qnonempty = PTHREAD_COND_INITIALIZER;
static sem_t slots;
static int mci_on = 0;                       /* Mass Casualty mode, protected by qlock */

/* Child processes must not inherit the blocked SIGINT. */
static void unblock_signals(void) {
    sigset_t none;
    sigemptyset(&none);
    sigprocmask(SIG_SETMASK, &none, NULL);
}

/* Waits for pid up to deadline. Kills it on timeout. Returns 1 if it finished in time. */
static int wait_timed(pid_t pid, int *status, time_t deadline) {
    for (;;) {
        pid_t r = waitpid(pid, status, WNOHANG);
        if (r == pid) return 1;
        if (r < 0) return 0;
        if (time(NULL) >= deadline) {
            kill(pid, SIGKILL);
            waitpid(pid, status, 0);
            return 0;
        }
        usleep(50000);
    }
}

/* Sends the final result to Module 1 (admission) through FIFO_M3_M1. */
static void send_to_m1(int patient, const char *test, const char *result) {
    struct lab_result r;
    memset(&r, 0, sizeof r);
    r.patient_id = patient;
    snprintf(r.test, sizeof r.test, "%s", test);
    snprintf(r.result, sizeof r.result, "%s", result);
    int fd = open(FIFO_M3_M1, O_WRONLY | O_NONBLOCK);
    if (fd < 0) {
        printf("Admission (Module 1) nahi chal raha, result nahi bheja.\n");
        return;
    }
    if (write(fd, &r, sizeof r) != (ssize_t)sizeof r)
        perror("write to M1");
    close(fd);
}

static void run_request(const struct lab_request *q) {
    char id[16];
    snprintf(id, sizeof id, "%d", q->patient_id);

    int fd[2];
    if (pipe(fd) < 0) {
        perror("pipe");
        return;
    }

    pid_t worker = fork();
    if (worker < 0) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        return;
    }
    if (worker == 0) {
        unblock_signals();
        close(fd[0]);
        dup2(fd[1], STDOUT_FILENO);
        close(fd[1]);
        execl("./test_worker", "test_worker", id, q->test, (char *)NULL);
        perror("execl");
        _exit(127);
    }

    pid_t handler = fork();
    if (handler < 0) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        int ws;
        waitpid(worker, &ws, 0);
        return;
    }
    if (handler == 0) {
        unblock_signals();
        close(fd[1]);
        dup2(fd[0], STDIN_FILENO);
        close(fd[0]);
        execl("./result_handler", "result_handler", (char *)NULL);
        perror("execl");
        _exit(127);
    }

    close(fd[0]);
    close(fd[1]);

    time_t deadline = time(NULL) + TEST_TIMEOUT;
    int worker_status = 0, handler_status = 0;
    int ok1 = wait_timed(worker, &worker_status, deadline);
    int ok2 = wait_timed(handler, &handler_status, deadline);

    if (!ok1 || !ok2) {
        printf("Test timed out for patient %d: %s\n", q->patient_id, q->test);
    } else if (WIFEXITED(handler_status) && WEXITSTATUS(handler_status) == 1) {
        printf("Patient %d: %s result is normal\n", q->patient_id, q->test);
        send_to_m1(q->patient_id, q->test, "normal");
    } else if (WIFEXITED(handler_status) && WEXITSTATUS(handler_status) == 2) {
        printf("Patient %d: %s result is abnormal\n", q->patient_id, q->test);
        send_to_m1(q->patient_id, q->test, "abnormal");
    } else {
        printf("Test failed for patient %d\n", q->patient_id);
    }
}

/* Sends a short status line to the controller through /er_status. */
static void report_m3(int patient, const char *what) {
    char text[MQ_MSG_SIZE];
    snprintf(text, sizeof text, "M3: patient %d %s", patient, what);
    mqd_t st = mq_open(MQ_STATUS, O_WRONLY | O_NONBLOCK);
    if (st == (mqd_t)-1) return;
    mq_send(st, text, strlen(text) + 1, PRIO_NORMAL);
    mq_close(st);
}

/* Reads requests from the FIFO and puts them in the queue (producer). */
static void *reader_thread(void *arg) {
    (void)arg;
    for (;;) {
        int in = open(FIFO_M2_M3, O_RDONLY);
        if (in < 0) {
            perror("open");
            return NULL;
        }
        struct lab_request q;
        while (read(in, &q, sizeof q) == (ssize_t)sizeof q) {
            q.test[sizeof q.test - 1] = '\0';
            pthread_mutex_lock(&qlock);
            if (qcount < QUEUE_MAX)
                queue[qcount++] = q;
            else
                printf("Queue full, patient %d dropped\n", q.patient_id);
            pthread_cond_signal(&qnonempty);
            pthread_mutex_unlock(&qlock);
        }
        close(in);
    }
}

/* Takes requests from the queue (consumer) and runs them, at most MAX_CONCURRENT at once. */
static void *worker_thread(void *arg) {
    long id = (long)arg;
    for (;;) {
        pthread_mutex_lock(&qlock);
        while (qcount == 0 && !stopping)
            pthread_cond_wait(&qnonempty, &qlock);
        if (stopping) {
            pthread_mutex_unlock(&qlock);
            break;
        }
        int pick = 0;                              /* default: first come, first served */
        if (mci_on)                                /* Mass Casualty: most urgent first */
            for (int k = 1; k < qcount; k++)
                if (queue[k].priority < queue[pick].priority) pick = k;
        struct lab_request q = queue[pick];
        memmove(&queue[pick], &queue[pick + 1], (size_t)(qcount - pick - 1) * sizeof queue[0]);
        qcount--;
        pthread_mutex_unlock(&qlock);

        sem_wait(&slots);
        printf("[worker %ld] starts patient %d\n", id, q.patient_id);
        run_request(&q);
        report_m3(q.patient_id, "done");
        sem_post(&slots);
    }
    return NULL;
}

/* Mass Casualty: reads ON/OFF from /er_ctrl_m3 and reports the mode to /er_status. */
static void *mci_thread(void *arg) {
    (void)arg;
    struct mq_attr attr = { .mq_maxmsg = MQ_MAX_MSG, .mq_msgsize = MQ_MSG_SIZE };
    mqd_t ctrl = mq_open(MQ_CTRL_M3, O_CREAT | O_RDONLY | O_NONBLOCK, 0600, &attr);
    if (ctrl == (mqd_t)-1) { perror("mq_open ctrl m3"); return NULL; }
    char msg[MQ_MSG_SIZE + 1];
    unsigned prio;
    for (;;) {
        ssize_t n = mq_receive(ctrl, msg, MQ_MSG_SIZE, &prio);   /* cancellation point */
        if (n < 0) { usleep(200000); continue; }
        msg[n] = '\0';
        int on = strcmp(msg, "ON") == 0;
        pthread_mutex_lock(&qlock);
        mci_on = on;
        pthread_mutex_unlock(&qlock);
        printf("Mass Casualty mode %s\n", on ? "ON" : "OFF");
        report_m3(0, on ? "mode ON" : "mode OFF");
    }
    return NULL;
}

int main(void) {
    setvbuf(stdout, NULL, _IOLBF, 0);

    /* Block SIGINT everywhere; only main waits for it with sigwait. */
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    pthread_sigmask(SIG_BLOCK, &set, NULL);

    if (mkfifo(FIFO_M2_M3, 0600) < 0 && errno != EEXIST) {
        perror("mkfifo");
        return 1;
    }
    sem_init(&slots, 0, MAX_CONCURRENT);

    pthread_t reader, workers[WORKERS];
    if (pthread_create(&reader, NULL, reader_thread, NULL) != 0) {
        fprintf(stderr, "reader thread failed\n");
        return 1;
    }
    for (long i = 0; i < WORKERS; i++)
        if (pthread_create(&workers[i], NULL, worker_thread, (void *)(i + 1)) != 0) {
            fprintf(stderr, "worker thread failed\n");
            return 1;
        }

    pthread_t mci;
    if (pthread_create(&mci, NULL, mci_thread, NULL) != 0) {
        fprintf(stderr, "mci thread failed\n");
        return 1;
    }
    printf("Lab manager ready. %d workers, %d tests at once. Waiting on %s (Ctrl+C to stop)\n",
           WORKERS, MAX_CONCURRENT, FIFO_M2_M3);

    int sig;
    sigwait(&set, &sig);

    pthread_mutex_lock(&qlock);
    stopping = 1;
    pthread_cond_broadcast(&qnonempty);
    pthread_mutex_unlock(&qlock);

    pthread_cancel(mci);
    pthread_join(mci, NULL);
    pthread_cancel(reader);          /* it may be blocked in open or read */
    pthread_join(reader, NULL);
    for (int i = 0; i < WORKERS; i++)
        pthread_join(workers[i], NULL);

    sem_destroy(&slots);
    pthread_mutex_destroy(&qlock);
    pthread_cond_destroy(&qnonempty);
    unlink(FIFO_M2_M3);
    printf("\nLab manager stopped cleanly.\n");
    return 0;
}
