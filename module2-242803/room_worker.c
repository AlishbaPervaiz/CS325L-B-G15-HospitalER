/* Picks the first free room for the patient it reads from the pipe. */
#include <stdio.h>
#include <unistd.h>
#include "assignment.h"

int main(void) {
    struct assignment a;
    if (read(STDIN_FILENO, &a, sizeof a) != (ssize_t)sizeof a) return 100;
    for (int i = 0; i < ROOMS; i++) {
        if (a.rooms[i] == '0') {
            printf("[room worker %d] patient %d -> room %d\n",
                   (int)getpid(), a.patient_id, i + 1);
            return i + 1;
        }
    }
    return 100;
}
