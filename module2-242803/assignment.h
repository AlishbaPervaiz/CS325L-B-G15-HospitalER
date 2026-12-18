#ifndef ASSIGNMENT_H
#define ASSIGNMENT_H

#define ROOMS 5

/* Room sizes: 1 = normal bed, 2 = monitored bed, 4 = intensive care. */
static const int ROOM_SIZE[ROOMS] = {1, 1, 2, 2, 4};

/* Sent from the dispatcher to the room worker through a pipe. */
struct assignment {
    int patient_id;
    int priority;
    int doctor;
    int need;                 /* room size the patient needs: 1, 2 or 4 */
    int best_fit;             /* 0 = First Fit, 1 = Best Fit */
    char rooms[ROOMS + 1];    /* '0' = free, '1' = occupied */
};

#endif
