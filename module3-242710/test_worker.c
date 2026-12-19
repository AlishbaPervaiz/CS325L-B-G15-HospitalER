/* Test worker: runs a lab test and writes the result into the pipe (stdout). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../app/messages.h"

int main(int argc, char *argv[]) {
    if (argc != 3 || atoi(argv[1]) < 1) return 100;

    const char *test = argv[2];
    if (strcmp(test, "cbc") != 0 && strcmp(test, "xray") != 0 &&
        strcmp(test, "sugar") != 0)
        return 100;                   /* unknown test: nothing is sent */

    sleep(1);                         /* the test takes some time */

    struct lab_result r;
    memset(&r, 0, sizeof r);
    r.patient_id = atoi(argv[1]);
    snprintf(r.test, sizeof r.test, "%s", test);
    snprintf(r.result, sizeof r.result, "%s",
             r.patient_id % 3 == 0 ? "abnormal" : "normal");

    if (write(STDOUT_FILENO, &r, sizeof r) != (ssize_t)sizeof r) {
        perror("write");
        return 1;
    }
    fprintf(stderr, "[test worker %d] sent result for patient %d\n",
            (int)getpid(), r.patient_id);
    return 0;
}
