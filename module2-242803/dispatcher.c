/* Dispatcher: starts a doctor worker and a room worker for a patient. */
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t start_worker(const char *path, const char *id) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        exit(1);
    }
    if (pid == 0) {
        execl(path, path, id, (char *)NULL);
        perror("execl");              /* reached only if exec failed */
        _exit(127);
    }
    return pid;
}

/* Waits for one worker. Returns its answer, or -1 on failure. */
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

int main(void) {
    char id[10];

    printf("Patient ID: ");
    fflush(stdout);
    if (scanf("%9s", id) != 1) return 1;

    pid_t doctor_pid = start_worker("./doctor_worker", id);
    pid_t room_pid = start_worker("./room_worker", id);

    int doctor = wait_worker(doctor_pid);
    int room = wait_worker(room_pid);

    if (doctor < 0 || room < 0) {
        printf("Assignment failed for patient %s\n", id);
        return 1;
    }
    printf("Patient %s: doctor %d, room %d\n", id, doctor, room);
    return 0;
}
