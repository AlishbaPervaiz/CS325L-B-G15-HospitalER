/* Admission: a registration thread fills a queue, a triage thread empties it. */
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../app/messages.h"
#include "patient.h"
#include "to_rooms.h"
#include "mci.h"
#include "results.h"

static volatile sig_atomic_t stop = 0;        /* set by Ctrl+C */
static volatile sig_atomic_t child_done = 0;  /* set when a child ends */
static volatile sig_atomic_t child_status = 0;

#define MAX_WAITING 5

static struct patient queue[MAX_WAITING];     /* waiting room (circular) */
static int head = 0, tail = 0, waiting = 0, admitted = 0;
static int closing = 0;
static int use_priority = 0;    /* 0 = FCFS, 1 = Priority */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; /* protects the above */
static sem_t slots;      /* free places in the waiting room */
static sem_t items;      /* patients ready for triage */
static sem_t finished;   /* triage thread has ended */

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

static const char *volatile asking = "";   /* question on screen */

/* Returns 0 when input ends or Ctrl+C is pressed. */
static int ask(const char *question, char *out, int size) {
    asking = question;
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

    sigset_t wait_mask;             /* SIGCHLD is blocked until sigsuspend */
    pthread_sigmask(SIG_BLOCK, NULL, &wait_mask);
    sigdelset(&wait_mask, SIGCHLD);
    child_done = 0;

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        return -1;
    }
    if (pid == 0) {
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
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
        sigsuspend(&wait_mask);                /* sleep until a signal */

    int status = child_status;
    if (WIFEXITED(status) && WEXITSTATUS(status) >= 1 && WEXITSTATUS(status) <= 3)
        return WEXITSTATUS(status);
    return -1;
}

static void *registration_thread(void *arg) {
    (void)arg;
    sigset_t set;                   /* only this thread receives Ctrl+C */
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    pthread_sigmask(SIG_UNBLOCK, &set, NULL);

    for (int id = 1; !stop; id++) {
        struct patient p;
        char text[20];
        memset(&p, 0, sizeof p);
        p.id = id;

        if (!ask("Patient name: ", p.name, sizeof p.name)) break;
        if (p.name[0] == '\0') { id--; continue; }
        if (!ask("Severity (1-10): ", text, sizeof text)) break;
        p.severity = atoi(text);
        if (p.severity < 1 || p.severity > 10) {
            printf("Severity must be 1 to 10. Enter the patient again.\n");
            id--;
            continue;
        }

        if (sem_trywait(&slots) < 0) {
            printf("Waiting room full, please wait...\n");
            if (sem_wait(&slots) < 0) break;       /* Ctrl+C */
        }
        pthread_mutex_lock(&lock);
        queue[tail] = p;
        tail = (tail + 1) % MAX_WAITING;
        waiting++;
        printf("Registered %s (%d waiting)\n", p.name, waiting);
        pthread_mutex_unlock(&lock);
        sem_post(&items);
    }

    pthread_mutex_lock(&lock);
    closing = 1;
    pthread_mutex_unlock(&lock);
    sem_post(&items);               /* wake triage so it can finish */
    return NULL;
}

static void *triage_thread(void *arg) {
    (void)arg;
    for (;;) {
        sem_wait(&items);
        pthread_mutex_lock(&lock);
        if (waiting == 0 && closing) {
            pthread_mutex_unlock(&lock);
            break;
        }
        if (use_priority || mci_on()) {          /* move the most severe patient to the front */
            int best = 0;
            for (int i = 1; i < waiting; i++)
                if (queue[(head + i) % MAX_WAITING].severity >
                    queue[(head + best) % MAX_WAITING].severity)
                    best = i;
            struct patient chosen = queue[(head + best) % MAX_WAITING];
            for (int i = best; i > 0; i--)   /* others keep their order */
                queue[(head + i) % MAX_WAITING] = queue[(head + i - 1) % MAX_WAITING];
            queue[head] = chosen;
        }
        struct patient p = queue[head];
        head = (head + 1) % MAX_WAITING;
        waiting--;
        pthread_mutex_unlock(&lock);
        sem_post(&slots);

        sleep(mci_on() ? 1 : 2);                   /* triage takes some time */
        int priority = run_triage(&p);
        if (priority < 0) {
            printf("Triage failed for %s\n", p.name);
            continue;
        }
        if (mci_on() && p.severity >= 6) priority = 1;   /* emergency rule */
        pthread_mutex_lock(&lock);
        admitted++;
        pthread_mutex_unlock(&lock);
        printf("Admitted %s with priority %d\n", p.name, priority);
        send_to_rooms(p.id, priority);
        mci_report(p.id, priority);
        printf("\n%s", asking);     /* show the question again */
        fflush(stdout);
    }
    sem_post(&finished);
    return NULL;
}

int main(int argc, char *argv[]) {
    setvbuf(stdout, NULL, _IOLBF, 0);   /* the GUI reads line by line */
    use_priority = argc > 1 && strcmp(argv[1], "priority") == 0;
    printf("Algorithm: %s\n", use_priority ? "Priority Scheduling" : "FCFS");
    set_handler(SIGINT, on_sigint, 0);         /* no restart: input stops */
    set_handler(SIGCHLD, on_sigchld, SA_RESTART);
    signal(SIGPIPE, SIG_IGN);                  /* reader gone: do not crash */

    sigset_t set;                   /* threads inherit this blocked set */
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGCHLD);
    pthread_sigmask(SIG_BLOCK, &set, NULL);
    mci_start();
    results_start();

    sem_init(&slots, 0, MAX_WAITING);
    sem_init(&items, 0, 0);
    sem_init(&finished, 0, 0);

    printf("Admission running. Press Ctrl+C to stop.\n");

    pthread_t reg, triage;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&triage, &attr, triage_thread, NULL) != 0 ||
        pthread_create(&reg, NULL, registration_thread, NULL) != 0) {
        fprintf(stderr, "pthread_create failed\n");
        return 1;
    }
    pthread_attr_destroy(&attr);

    pthread_join(reg, NULL);
    sem_wait(&finished);            /* a detached thread cannot be joined */

    results_stop();
    mci_stop();
    close_rooms();
    printf("\nAdmission stopped. Admitted: %d. FIFO removed.\n", admitted);
    return 0;
}
