/* Test only: stands in for Member 2. Press Ctrl+C to stop it. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../app/messages.h"

int main(void) {
    for (;;) {
        if (mkfifo(FIFO_M1_M2, 0600) < 0 && errno != EEXIST) {
            perror("mkfifo");
            return 1;
        }
        int fd = open(FIFO_M1_M2, O_RDONLY);
        if (fd < 0) {
            perror("open");
            return 1;
        }
        struct admit_msg m;
        while (read(fd, &m, sizeof m) == (ssize_t)sizeof m) {
            printf("Received: patient %d, priority %d\n", m.patient_id, m.priority);
            fflush(stdout);
        }
        close(fd);
    }
}
