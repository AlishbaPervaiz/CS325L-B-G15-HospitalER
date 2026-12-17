/* Dispatcher: gets patients from Module 1 and assigns a doctor and a room. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../app/messages.h"
#include "assignment.h"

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

static int pick_doctor(int patient_id) {
    char id[12];
    snprintf(id, sizeof id, "%d", patient_id);
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return -1;
    }
    if (pid == 0) {
        execl("./doctor_worker", "doctor_worker", id, (char *)NULL);
        perror("execl");
        _exit(127);
    }
    return wait_worker(pid);
}

static int pick_room(const struct assignment *a) {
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
    if (pid == 0) {                   /* room worker reads from the pipe */
        close(fd[1]);
        dup2(fd[0], STDIN_FILENO);
        close(fd[0]);
        execl("./room_worker", "room_worker", (char *)NULL);
        perror("execl");
        _exit(127);
    }
    close(fd[0]);                     /* dispatcher writes into the pipe */
    if (write(fd[1], a, sizeof *a) != (ssize_t)sizeof *a)
        perror("write");
    close(fd[1]);
    return wait_worker(pid);
}

int main(void) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("Rooms module waiting for patients. Press Ctrl+C to stop.\n");
    for (;;) {
        if (mkfifo(FIFO_M1_M2, 0600) < 0 && errno != EEXIST) {
            perror("mkfifo");
            return 1;
        }
        int in = open(FIFO_M1_M2, O_RDONLY);   /* waits for Module 1 */
        if (in < 0) {
            perror("open");
            return 1;
        }
        struct admit_msg m;
        while (read(in, &m, sizeof m) == (ssize_t)sizeof m) {
            struct assignment a = { m.patient_id, m.priority, 0 };
            printf("\nReceived patient %d, priority %d\n", m.patient_id, m.priority);
            a.doctor = pick_doctor(a.patient_id);
            int room = a.doctor < 0 ? -1 : pick_room(&a);
            if (room < 0)
                printf("Assignment failed for patient %d\n", a.patient_id);
            else
                printf("Patient %d: doctor %d, room %d\n", a.patient_id, a.doctor, room);
        }
        close(in);                    /* Module 1 stopped: wait again */
    }
}
