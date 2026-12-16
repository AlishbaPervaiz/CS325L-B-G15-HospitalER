/* Admission: takes patients one by one until Ctrl+C. */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../app/messages.h"
#include "patient.h"
#include "to_rooms.h"

static volatile sig_atomic_t stop = 0;        /* set by Ctrl+C */
static volatile sig_atomic_t child_done = 0;  /* set when a child ends */
static volatile sig_atomic_t child_status = 0;

static void on_sigint(int sig) {
    (void)sig;
    stop = 1;
}

static void on_sigchld(int sig) {
    (void)sig;
    int saved = errno;
    int status;
    while (waitpid(-1, &status, WNOHANG) > 0) {   /* reap: no zombies */
        child_status = status;
        child_done = 1;
    }
    errno = saved;
}

static void set_handler(int sig, void (*handler)(int), int flags) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = flags;
    if (sigaction(sig, &sa, NULL) < 0) {
        perror("sigaction");
        exit(1);
    }
}

/* Returns 0 when input ends or Ctrl+C is pressed. */
static int ask(const char *question, char *out, int size) {
    printf("%s", question);
    fflush(stdout);
    if (stop || fgets(out, size, stdin) == NULL) return 0;
    out[strcspn(out, "\n")] = '\0';
    return !stop;
}

/* Returns the priority (1-3), or -1 if triage failed. */
static int run_triage(const struct patient *p) {
    int fd[2];
    if (pipe(fd) < 0) {
        perror("pipe");
        return -1;
    }

    sigset_t block, old;                       /* hold SIGCHLD until we wait */
    sigemptyset(&block);
    sigaddset(&block, SIGCHLD);
    sigprocmask(SIG_BLOCK, &block, &old);
    child_done = 0;

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        sigprocmask(SIG_SETMASK, &old, NULL);
        return -1;
    }
    if (pid == 0) {
        sigprocmask(SIG_SETMASK, &old, NULL);
        close(fd[1]);
        dup2(fd[0], STDIN_FILENO);
        close(fd[0]);
        execl("./triage_worker", "triage_worker", (char *)NULL);
        perror("execl");
        _exit(127);
    }

    close(fd[0]);
    if (write(fd[1], p, sizeof *p) != (ssize_t)sizeof *p)
        perror("write");
    close(fd[1]);

    while (!child_done)
        sigsuspend(&old);                      /* sleep until a signal */
    sigprocmask(SIG_SETMASK, &old, NULL);

    int status = child_status;
    if (WIFEXITED(status) && WEXITSTATUS(status) >= 1 && WEXITSTATUS(status) <= 3)
        return WEXITSTATUS(status);
    return -1;
}

int main(void) {
    set_handler(SIGINT, on_sigint, 0);         /* no restart: input stops */
    set_handler(SIGCHLD, on_sigchld, SA_RESTART);
    signal(SIGPIPE, SIG_IGN);                  /* reader gone: do not crash */

    printf("Admission running. Press Ctrl+C to stop.\n");
    for (int id = 1; !stop; id++) {
        struct patient p;
        char text[20];
        memset(&p, 0, sizeof p);
        p.id = id;

        if (!ask("Patient name: ", p.name, sizeof p.name)) break;
        if (!ask("Severity (1-10): ", text, sizeof text)) break;
        p.severity = atoi(text);

        int priority = run_triage(&p);
        if (priority < 0) {
            printf("Triage failed for %s\n", p.name);
            continue;
        }
        printf("Admitted %s with priority %d\n", p.name, priority);
        send_to_rooms(p.id, priority);
    }

    unlink(FIFO_M1_M2);
    printf("\nAdmission stopped. FIFO removed.\n");
    return 0;
}
