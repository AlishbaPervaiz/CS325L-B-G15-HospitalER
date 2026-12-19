/* Lab manager (Andleeb), step 4: signals.
   SIGALRM: a test that runs too long is killed (timeout).
   SIGINT:  Ctrl+C stops the manager cleanly and removes the FIFO. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../app/messages.h"

#define TEST_TIMEOUT 5                 /* seconds a test may run */

static volatile sig_atomic_t timed_out = 0;
static volatile sig_atomic_t stopping = 0;

static void on_alarm(int sig) { (void)sig; timed_out = 1; }
static void on_int(int sig) { (void)sig; stopping = 1; }

/* No SA_RESTART: blocking calls (waitpid, open, read) return EINTR on the signal. */
static void install(int sig, void (*handler)(int)) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(sig, &sa, NULL);
}

/* Waits for pid. If the timer fired, the child is killed so the wait ends. */
static int wait_child(pid_t pid, int *status) {
    for (;;) {
        if (waitpid(pid, status, 0) >= 0) return 0;
        if (errno != EINTR) return -1;
        if (timed_out) kill(pid, SIGKILL);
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

static int run_request(const struct lab_request *q) {
    char id[16];
    snprintf(id, sizeof id, "%d", q->patient_id);

    int fd[2];
    if (pipe(fd) < 0) {
        perror("pipe");
        return -1;
    }

    pid_t worker = fork();
    if (worker < 0) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        return -1;
    }
    if (worker == 0) {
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
        wait_child(worker, NULL);
        return -1;
    }
    if (handler == 0) {
        close(fd[1]);
        dup2(fd[0], STDIN_FILENO);
        close(fd[0]);
        execl("./result_handler", "result_handler", (char *)NULL);
        perror("execl");
        _exit(127);
    }

    close(fd[0]);
    close(fd[1]);

    timed_out = 0;
    alarm(TEST_TIMEOUT);
    int worker_status = 0, handler_status = 0;
    wait_child(worker, &worker_status);
    wait_child(handler, &handler_status);
    alarm(0);

    if (timed_out) {
        printf("Test timed out for patient %d: %s\n", q->patient_id, q->test);
        fflush(stdout);
        return 0;
    }

    if (WIFEXITED(handler_status) && WEXITSTATUS(handler_status) == 1) {
        printf("Patient %d: %s result is normal\n", q->patient_id, q->test);
        send_to_m1(q->patient_id, q->test, "normal");
    } else if (WIFEXITED(handler_status) && WEXITSTATUS(handler_status) == 2) {
        printf("Patient %d: %s result is abnormal\n", q->patient_id, q->test);
        send_to_m1(q->patient_id, q->test, "abnormal");
    } else {
        printf("Test failed for patient %d\n", q->patient_id);
    }
    fflush(stdout);
    return 0;
}

int main(void) {
    install(SIGALRM, on_alarm);
    install(SIGINT, on_int);

    if (mkfifo(FIFO_M2_M3, 0600) < 0 && errno != EEXIST) {
        perror("mkfifo");
        return 1;
    }
    printf("Lab manager ready. Waiting for requests on %s (Ctrl+C to stop)\n", FIFO_M2_M3);
    fflush(stdout);

    while (!stopping) {
        int in = open(FIFO_M2_M3, O_RDONLY);
        if (in < 0) {
            if (errno == EINTR) continue;      /* Ctrl+C while waiting */
            perror("open");
            break;
        }
        struct lab_request q;
        while (!stopping && read(in, &q, sizeof q) == (ssize_t)sizeof q) {
            q.test[sizeof q.test - 1] = '\0';
            run_request(&q);
        }
        close(in);
    }

    unlink(FIFO_M2_M3);
    printf("\nLab manager stopped cleanly.\n");
    return 0;
}
