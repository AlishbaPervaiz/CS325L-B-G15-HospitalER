/* Admission: takes a patient, then starts a triage worker process. */
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    char name[50];
    char severity[10];

    printf("Patient name: ");
    fflush(stdout);
    if (scanf("%49s", name) != 1) return 1;

    printf("Severity (1-10): ");
    fflush(stdout);
    if (scanf("%9s", severity) != 1) return 1;

    pid_t pid = fork();               /* make a copy of this process */
    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {                   /* child */
        execl("./triage_worker", "triage_worker", name, severity, (char *)NULL);
        perror("execl");              /* reached only if exec failed */
        _exit(127);
    }

    int status;                       /* parent */
    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        return 1;
    }

    if (WIFEXITED(status) && WEXITSTATUS(status) >= 1 && WEXITSTATUS(status) <= 3)
        printf("Admitted %s with priority %d\n", name, WEXITSTATUS(status));
    else
        printf("Triage failed for %s\n", name);
    return 0;
}
