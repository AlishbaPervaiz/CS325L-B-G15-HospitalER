/* Triage worker: turns severity into priority. 1 = most urgent. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
    if (argc != 3) return 100;

    int severity = atoi(argv[2]);
    if (severity < 1 || severity > 10) return 100;

    int priority;
    if (severity >= 8)      priority = 1;
    else if (severity >= 4) priority = 2;
    else                    priority = 3;

    printf("[triage pid %d] %s: severity %d -> priority %d\n",
           (int)getpid(), argv[1], severity, priority);
    return priority;                  /* parent reads this with waitpid */
}
