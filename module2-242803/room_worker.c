/* Picks a room for the patient it reads from the pipe (5 rooms, in turn). */
#include <stdio.h>
#include <unistd.h>
#include "assignment.h"

int main(void) {
    struct assignment a;
    if (read(STDIN_FILENO, &a, sizeof a) != (ssize_t)sizeof a || a.patient_id < 1)
        return 100;
    int room = (a.patient_id - 1) % 5 + 1;
    printf("[room worker %d] patient %d (priority %d, doctor %d) -> room %d\n",
           (int)getpid(), a.patient_id, a.priority, a.doctor, room);
    return room;
}
