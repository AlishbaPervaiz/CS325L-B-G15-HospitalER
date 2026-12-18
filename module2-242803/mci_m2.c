/* Module 2 Mass Casualty listener: reads ON/OFF from /er_ctrl_m2, reports to /er_status. */
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "../app/mci_queues.h"

static volatile sig_atomic_t stopping = 0;
static void on_sigint(int sig) { (void)sig; stopping = 1; }

int main(void) {
    struct mq_attr attr = { .mq_maxmsg = MQ_MAX_MSG, .mq_msgsize = MQ_MSG_SIZE };
    char msg[MQ_MSG_SIZE + 1];
    char text[MQ_MSG_SIZE];
    unsigned prio;
    int mci = 0;

    signal(SIGINT, on_sigint);
    mqd_t ctrl = mq_open(MQ_CTRL_M2, O_CREAT | O_RDONLY | O_NONBLOCK, 0600, &attr);
    if (ctrl == (mqd_t)-1) { perror("mq_open ctrl"); return 1; }
    mqd_t st = mq_open(MQ_STATUS, O_CREAT | O_WRONLY | O_NONBLOCK, 0600, &attr);
    if (st == (mqd_t)-1) { perror("mq_open status"); return 1; }

    printf("M2 Mass Casualty listener ready. Ctrl+C to stop.\n");
    while (!stopping) {
        ssize_t n = mq_receive(ctrl, msg, MQ_MSG_SIZE, &prio);
        if (n < 0) {
            if (errno == EAGAIN) { usleep(200000); continue; }
            perror("mq_receive");
            break;
        }
        msg[n] = '\0';
        mci = strcmp(msg, "ON") == 0;
        printf("Mass Casualty mode %s\n", mci ? "ON" : "OFF");
        snprintf(text, sizeof text, "M2: mode %s", mci ? "ON" : "OFF");
        if (mq_send(st, text, strlen(text) + 1, PRIO_NORMAL) < 0)
            perror("mq_send status");
    }
    printf("\nM2 listener stopped.\n");
    mq_close(ctrl);
    mq_close(st);
    return 0;
}
