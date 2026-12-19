/* Result handler: reads a result from the pipe. Exit code 1 = normal, 2 = abnormal. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "../app/messages.h"

int main(void) {
    struct lab_result r;
    if (read(STDIN_FILENO, &r, sizeof r) != (ssize_t)sizeof r) return 100;
    r.test[sizeof r.test - 1] = '\0';
    r.result[sizeof r.result - 1] = '\0';

    printf("[result handler %d] patient %d: %s -> %s\n",
           (int)getpid(), r.patient_id, r.test, r.result);
    return strcmp(r.result, "abnormal") == 0 ? 2 : 1;
}
