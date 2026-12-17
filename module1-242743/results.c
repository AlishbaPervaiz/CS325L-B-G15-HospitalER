/* Reads lab results sent by Member 3. */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../app/messages.h"
#include "results.h"

static int fd = -1;

static void *results_thread(void *arg) {
    (void)arg;
    struct lab_result r;
    while (read(fd, &r, sizeof r) == (ssize_t)sizeof r) {
        r.test[sizeof r.test - 1] = '\0';
        r.result[sizeof r.result - 1] = '\0';
        printf("\nLab result for patient %d: %s - %s\n",
               r.patient_id, r.test, r.result);
        fflush(stdout);
    }
    return NULL;
}

void results_start(void) {
    if (mkfifo(FIFO_M3_M1, 0600) < 0 && errno != EEXIST) {
        perror("mkfifo");
        return;
    }
    /* O_RDWR: open does not block and read never sees end of file (Linux) */
    fd = open(FIFO_M3_M1, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        perror("open");
        return;
    }
    pthread_t t;
    if (pthread_create(&t, NULL, results_thread, NULL) == 0)
        pthread_detach(t);
}

void results_stop(void) {
    unlink(FIFO_M3_M1);
}
