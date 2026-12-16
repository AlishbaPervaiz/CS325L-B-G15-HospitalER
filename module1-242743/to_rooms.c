/* Sends admitted patients to Member 2 through a named FIFO. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../app/messages.h"
#include "to_rooms.h"

static int fd = -1;                 /* stays open while admission runs */

int send_to_rooms(int patient_id, int priority) {
    if (fd < 0) {
        if (mkfifo(FIFO_M1_M2, 0600) < 0 && errno != EEXIST) {
            perror("mkfifo");
            return -1;
        }
        /* O_RDWR: open does not block and data waits for the reader (Linux) */
        fd = open(FIFO_M1_M2, O_RDWR | O_CLOEXEC);
        if (fd < 0) {
            perror("open");
            return -1;
        }
    }

    struct admit_msg m = { patient_id, priority };
    if (write(fd, &m, sizeof m) != (ssize_t)sizeof m) {
        perror("write");
        return -1;
    }
    printf("Sent patient %d to rooms module\n", patient_id);
    return 0;
}

void close_rooms(void) {
    if (fd >= 0) close(fd);
    unlink(FIFO_M1_M2);
}
