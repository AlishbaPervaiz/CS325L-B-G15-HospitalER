/* Dispatcher: gets patients from Module 1 and assigns a doctor and a room. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../app/messages.h"
#include "assignment.h"

static volatile sig_atomic_t stop = 0;      /* set by Ctrl+C (SIGINT) */
static volatile sig_atomic_t reload = 0;    /* set by SIGUSR1 */
static char doctors[4] = "111";             /* 1 = available, 0 = busy/off */

static void on_signal(int sig) {
    if (sig == SIGINT) stop = 1;
    else reload = 1;
}

static void load_doctors(void) {
    FILE *f = fopen("doctors.txt", "r");
    char text[4];
    if (f && fscanf(f, "%3s", text) == 1 &&
        strlen(text) == 3 && strspn(text, "01") == 3)
        strcpy(doctors, text);
    else
        printf("doctors.txt is missing or wrong, keeping old list\n");
    if (f) fclose(f);
    printf("Doctor availability (1,2,3): %s\n", doctors);
}

/* Runs the work a signal asked for, outside the handler. */
static void handle_signals(void) {
    if (reload) {
        reload = 0;
        load_doctors();
    }
}

/* Waits for one worker. Returns its answer, or -1 on failure. */
static int wait_worker(pid_t pid) {
    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {          /* a signal only interrupted us */
            perror("waitpid");
            return -1;
        }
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
        execl("./doctor_worker", "doctor_worker", id, doctors, (char *)NULL);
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
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;                  /* no restart: open/read return EINTR */
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGUSR1, &sa, NULL);

    load_doctors();
    printf("Rooms module waiting for patients. Press Ctrl+C to stop.\n");
    while (!stop) {
        handle_signals();
        if (mkfifo(FIFO_M1_M2, 0600) < 0 && errno != EEXIST) {
            perror("mkfifo");
            return 1;
        }
        int in = open(FIFO_M1_M2, O_RDONLY);   /* waits for Module 1 */
        if (in < 0) {
            if (errno == EINTR) continue;
            perror("open");
            return 1;
        }
        while (!stop) {
            struct admit_msg m;
            ssize_t n = read(in, &m, sizeof m);
            if (n < 0 && errno == EINTR) {
                handle_signals();
                continue;
            }
            if (n != (ssize_t)sizeof m) break; /* Module 1 stopped */

            handle_signals();
            struct assignment a = { m.patient_id, m.priority, 0 };
            printf("\nReceived patient %d, priority %d\n", m.patient_id, m.priority);
            a.doctor = pick_doctor(a.patient_id);
            int room = a.doctor < 0 ? -1 : pick_room(&a);
            if (room < 0)
                printf("Assignment failed for patient %d\n", a.patient_id);
            else
                printf("Patient %d: doctor %d, room %d\n", a.patient_id, a.doctor, room);
        }
        close(in);
    }

    unlink(FIFO_M1_M2);
    printf("\nRooms module stopped cleanly.\n");
    return 0;
}
