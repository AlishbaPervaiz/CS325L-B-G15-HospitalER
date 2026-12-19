/* Test worker: pretends to run a lab test. Exit code 1 = normal, 2 = abnormal. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
    if (argc != 3 || atoi(argv[1]) < 1) return 100;

    const char *test = argv[2];
    if (strcmp(test, "cbc") != 0 && strcmp(test, "xray") != 0 &&
        strcmp(test, "sugar") != 0)
        return 100;                   /* unknown test */

    sleep(1);                         /* the test takes some time */
    int result = atoi(argv[1]) % 3 == 0 ? 2 : 1;   /* every third patient is abnormal */
    printf("[test worker %d] patient %s, %s -> %s\n",
           (int)getpid(), argv[1], test, result == 1 ? "normal" : "abnormal");
    return result;
}
