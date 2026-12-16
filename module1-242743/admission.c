/* Admission: sends a patient record to the triage worker through a pipe. */
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include "patient.h"
#include "to_rooms.h"

int main(void) {
    struct patient p = { .id = 1 };

    printf("Patient name: ");
    fflush(stdout);
    if (scanf("%49s", p.name) != 1) return 1;

    printf("Severity (1-10): ");
    fflush(stdout);
    if (scanf("%d", &p.severity) != 1) return 1;

    int fd[2];                        /* fd[0] = read end, fd[1] = write end */
    if (pipe(fd) < 0) {
        perror("pipe");
        return 1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {                   /* child: reads from the pipe */
        close(fd[1]);
        dup2(fd[0], STDIN_FILENO);    /* pipe becomes the child's input */
        close(fd[0]);
        execl("./triage_worker", "triage_worker", (char *)NULL);
        perror("execl");
        _exit(127);
    }

    close(fd[0]);                     /* parent: writes into the pipe */
    if (write(fd[1], &p, sizeof p) != (ssize_t)sizeof p)
        perror("write");
    close(fd[1]);

    int status;
    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        return 1;
    }

    if (WIFEXITED(status) && WEXITSTATUS(status) >= 1 && WEXITSTATUS(status) <= 3)
        {
        printf("Admitted %s with priority %d\n", p.name, WEXITSTATUS(status));
        send_to_rooms(p.id, WEXITSTATUS(status));
        }
    else
        printf("Triage failed for %s\n", p.name);
    return 0;
}
