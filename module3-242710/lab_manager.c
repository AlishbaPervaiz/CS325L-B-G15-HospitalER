/* Lab manager: starts a test worker and a result handler joined by a pipe. */
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    char id[10];
    char test[20];

    printf("Patient ID: ");
    fflush(stdout);
    if (scanf("%9s", id) != 1) return 1;

    printf("Test (cbc, xray, sugar): ");
    fflush(stdout);
    if (scanf("%19s", test) != 1) return 1;

    int fd[2];                        /* fd[0] = read end, fd[1] = write end */
    if (pipe(fd) < 0) {
        perror("pipe");
        return 1;
    }

    pid_t worker = fork();
    if (worker < 0) {
        perror("fork");
        return 1;
    }
    if (worker == 0) {                /* test worker writes into the pipe */
        close(fd[0]);
        dup2(fd[1], STDOUT_FILENO);   /* its output goes into the pipe */
        close(fd[1]);
        execl("./test_worker", "test_worker", id, test, (char *)NULL);
        perror("execl");
        _exit(127);
    }

    pid_t handler = fork();
    if (handler < 0) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        waitpid(worker, NULL, 0);
        return 1;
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
    waitpid(worker, &worker_status, 0);     /* reap both: no zombies */
    waitpid(handler, &handler_status, 0);

    if (WIFEXITED(handler_status) && WEXITSTATUS(handler_status) == 1)
        printf("Patient %s: %s result is normal\n", id, test);
    else if (WIFEXITED(handler_status) && WEXITSTATUS(handler_status) == 2)
        printf("Patient %s: %s result is abnormal\n", id, test);
    else
        printf("Test failed for patient %s\n", id);
    return 0;
}
