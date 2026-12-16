/* Triage worker: reads a patient from the pipe. 1 = most urgent. */
#include <stdio.h>
#include <unistd.h>
#include "patient.h"

int main(void) {
    struct patient p;

    if (read(STDIN_FILENO, &p, sizeof p) != (ssize_t)sizeof p) return 100;
    if (p.severity < 1 || p.severity > 10) return 100;

    int priority;
    if (p.severity >= 8)  priority = 1;
    else if (p.severity >= 4) priority = 2;
    else                      priority = 3;

    printf("[triage pid %d] patient %d %s: severity %d -> priority %d\n",
           (int)getpid(), p.id, p.name, p.severity, priority);
    return priority;
}
