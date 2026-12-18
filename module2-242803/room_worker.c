/* Picks a free room that is big enough: First Fit or Best Fit. */
#include <stdio.h>
#include <unistd.h>
#include "assignment.h"

int main(void) {
    struct assignment a;
    if (read(STDIN_FILENO, &a, sizeof a) != (ssize_t)sizeof a) return 100;

    int chosen = -1;
    for (int i = 0; i < ROOMS; i++) {
        if (a.rooms[i] != '0' || ROOM_SIZE[i] < a.need) continue;
        if (!a.best_fit) {                 /* First Fit: first room that fits */
            chosen = i;
            break;
        }
        if (chosen < 0 || ROOM_SIZE[i] < ROOM_SIZE[chosen])
            chosen = i;                    /* Best Fit: smallest room that fits */
    }
    if (chosen < 0) return 100;
    printf("[room worker %d] patient %d -> room %d\n", (int)getpid(), a.patient_id, chosen + 1);
    return chosen + 1;
}
