/* Test controller for Mass Casualty Mode. Commands: on, off, status, quit */
#include <fcntl.h>
#include <mqueue.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "../app/mci_queues.h"

static struct mq_attr attr = { .mq_maxmsg = MQ_MAX_MSG, .mq_msgsize = MQ_MSG_SIZE };

static void send_mode(const char *queue, const char *mode) {
    mqd_t q = mq_open(queue, O_CREAT | O_WRONLY | O_NONBLOCK, 0600, &attr);
    if (q == (mqd_t)-1) { perror(queue); return; }
    if (mq_send(q, mode, strlen(mode) + 1, PRIO_CRITICAL) < 0) perror("mq_send");
    mq_close(q);
}

int main(void) {
    mqd_t status = mq_open(MQ_STATUS, O_CREAT | O_RDONLY | O_NONBLOCK, 0600, &attr);
    if (status == (mqd_t)-1) { perror("mq_open"); return 1; }

    char cmd[32];
    printf("Commands: on, off, status, quit\n> ");
    while (fgets(cmd, sizeof cmd, stdin)) {
        cmd[strcspn(cmd, "\n")] = '\0';
        if (strcmp(cmd, "on") == 0 || strcmp(cmd, "off") == 0) {
            const char *mode = cmd[1] == 'n' ? "ON" : "OFF";
            send_mode(MQ_CTRL_M1, mode);
            send_mode(MQ_CTRL_M2, mode);
            send_mode(MQ_CTRL_M3, mode);
            printf("Sent %s\n", mode);
        } else if (strcmp(cmd, "status") == 0) {
            char msg[MQ_MSG_SIZE + 1];
            unsigned prio;
            ssize_t n;
            while ((n = mq_receive(status, msg, MQ_MSG_SIZE, &prio)) >= 0) {
                msg[n] = '\0';
                printf("[priority %u] %s\n", prio, msg);
            }
            printf("(no more messages)\n");
        } else if (strcmp(cmd, "quit") == 0) {
            break;
        }
        printf("> ");
    }
    mq_close(status);
    mq_unlink(MQ_STATUS);
    mq_unlink(MQ_CTRL_M1);
    mq_unlink(MQ_CTRL_M2);
    mq_unlink(MQ_CTRL_M3);
    return 0;
}
