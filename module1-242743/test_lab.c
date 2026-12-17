/* Test only: stands in for Member 3. Usage: ./test_lab <id> <test> <result> */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "../app/messages.h"

int main(int argc, char *argv[]) {
    if (argc != 4) {
        printf("Usage: ./test_lab <patient id> <test> <result>\n");
        return 1;
    }
    struct lab_result r = { .patient_id = atoi(argv[1]) };
    snprintf(r.test, sizeof r.test, "%s", argv[2]);
    snprintf(r.result, sizeof r.result, "%s", argv[3]);

    int fd = open(FIFO_M3_M1, O_WRONLY | O_NONBLOCK);
    if (fd < 0) {
        perror("open (is admission running?)");
        return 1;
    }
    if (write(fd, &r, sizeof r) != (ssize_t)sizeof r) perror("write");
    else printf("Sent\n");
    close(fd);
    return 0;
}
