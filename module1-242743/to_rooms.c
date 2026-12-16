/* Sends an admitted patient to Member 2 through a named FIFO. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../app/messages.h"
#include "to_rooms.h"

int send_to_rooms(int patient_id, int priority) {
    if (mkfifo(FIFO_M1_M2, 0600) < 0 && errno != EEXIST) {
        perror("mkfifo");
        return -1;
    }

    printf("Waiting for the rooms module to open the FIFO...\n");
    fflush(stdout);
    int fd = open(FIFO_M1_M2, O_WRONLY);     /* blocks until there is a reader */
    if (fd < 0) {
        perror("open");
        return -1;
    }

    struct admit_msg m = { patient_id, priority };
    int ok = write(fd, &m, sizeof m) == (ssize_t)sizeof m;
    if (!ok) perror("write");
    close(fd);
    if (ok) printf("Sent patient %d to rooms module\n", patient_id);
    return ok ? 0 : -1;
}
