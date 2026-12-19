/* Lab manager (Andleeb), step 3: reads lab requests from FIFO /tmp/er_m2_m3
   and runs one test per request (test worker -> pipe -> result handler). */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../app/messages.h"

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

    int fd[2];                        /* fd[0] = read end, fd[1] = write end */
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
    if (worker == 0) {                /* test worker writes into the pipe */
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
        waitpid(worker, NULL, 0);
        return -1;
    }
    if (handler == 0) {               /* result handler reads from the pipe */
        close(fd[1]);
        dup2(fd[0], STDIN_FILENO);
        close(fd[0]);
        execl("./result_handler", "result_handler", (char *)NULL);
        perror("execl");
        _exit(127);
    }

    close(fd[0]);                     /* the manager does not use the pipe */
    close(fd[1]);

    int worker_status, handler_status;
    waitpid(worker, &worker_status, 0);
    waitpid(handler, &handler_status, 0);

    if (WIFEXITED(handler_status) && WEXITSTATUS(handler_status) == 1)
        printf("Patient %d: %s result is normal\n", q->patient_id, q->test);
    else if (WIFEXITED(handler_status) && WEXITSTATUS(handler_status) == 2)
        printf("Patient %d: %s result is abnormal\n", q->patient_id, q->test);
    else
        printf("Test failed for patient %d\n", q->patient_id);
    if (WIFEXITED(handler_status) && WEXITSTATUS(handler_status) == 1)
        send_to_m1(q->patient_id, q->test, "normal");
    else if (WIFEXITED(handler_status) && WEXITSTATUS(handler_status) == 2)
        send_to_m1(q->patient_id, q->test, "abnormal");
    fflush(stdout);
    return 0;
}

int main(void) {
    if (mkfifo(FIFO_M2_M3, 0600) < 0 && errno != EEXIST) {
        perror("mkfifo");
        return 1;
    }
    printf("Lab manager ready. Waiting for requests on %s\n", FIFO_M2_M3);
    fflush(stdout);

    for (;;) {
        int in = open(FIFO_M2_M3, O_RDONLY);     /* waits for the sender */
        if (in < 0) {
            perror("open");
            return 1;
        }
        struct lab_request q;
        while (read(in, &q, sizeof q) == (ssize_t)sizeof q) {
            q.test[sizeof q.test - 1] = '\0';
            run_request(&q);
        }
        close(in);                             /* sender closed: wait for the next one */
    }
}
