/* Lab manager: starts a test worker process for a lab request. */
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

    pid_t pid = fork();               /* make a copy of this process */
    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {                   /* child becomes the test worker */
        execl("./test_worker", "test_worker", id, test, (char *)NULL);
        perror("execl");              /* reached only if exec failed */
        _exit(127);
    }

    int status;                       /* parent waits, so no zombie remains */
    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        return 1;
    }

    if (WIFEXITED(status) && WEXITSTATUS(status) == 1)
        printf("Patient %s: %s result is normal\n", id, test);
    else if (WIFEXITED(status) && WEXITSTATUS(status) == 2)
        printf("Patient %s: %s result is abnormal\n", id, test);
    else
        printf("Test failed for patient %s\n", id);
    return 0;
}
