/* Member 1 part of Mass Casualty Mode. */
#include <fcntl.h>
#include <mqueue.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include "../app/mci_queues.h"
#include "mci.h"

static atomic_int active = 0;
static mqd_t ctrl = (mqd_t)-1;
static mqd_t status_q = (mqd_t)-1;

static void *listen_thread(void *arg) {
    (void)arg;
    char msg[MQ_MSG_SIZE + 1];
    for (;;) {
        ssize_t n = mq_receive(ctrl, msg, MQ_MSG_SIZE, NULL);
        if (n < 0) break;
        msg[n] = '\0';
        if (strcmp(msg, "ON") == 0) {
            atomic_store(&active, 1);
            printf("\n*** MASS CASUALTY MODE ON ***\n");
        } else if (strcmp(msg, "OFF") == 0) {
            atomic_store(&active, 0);
            printf("\n*** Mass casualty mode off ***\n");
        }
        fflush(stdout);
    }
    return NULL;
}

void mci_start(void) {
    struct mq_attr a = { .mq_maxmsg = MQ_MAX_MSG, .mq_msgsize = MQ_MSG_SIZE };
    ctrl = mq_open(MQ_CTRL_M1, O_CREAT | O_RDONLY, 0600, &a);
    status_q = mq_open(MQ_STATUS, O_CREAT | O_WRONLY | O_NONBLOCK, 0600, &a);
    if (ctrl == (mqd_t)-1 || status_q == (mqd_t)-1) {
        perror("mq_open");
        return;
    }
    pthread_t t;
    if (pthread_create(&t, NULL, listen_thread, NULL) == 0)
        pthread_detach(t);
}

int mci_on(void) {
    return atomic_load(&active);
}

void mci_report(int patient_id, int priority) {
    if (!mci_on() || status_q == (mqd_t)-1) return;
    char msg[MQ_MSG_SIZE];
    snprintf(msg, sizeof msg, "M1 admitted patient %d priority %d", patient_id, priority);
    if (mq_send(status_q, msg, strlen(msg) + 1,
                priority == 1 ? PRIO_CRITICAL : PRIO_NORMAL) < 0)
        perror("mq_send");          /* queue full: nobody is reading */
}

void mci_stop(void) {
    mq_unlink(MQ_CTRL_M1);
}
