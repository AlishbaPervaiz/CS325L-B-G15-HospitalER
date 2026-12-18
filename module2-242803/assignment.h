#ifndef ASSIGNMENT_H
#define ASSIGNMENT_H

#define ROOMS 5

/* Sent from the dispatcher to the room worker through a pipe. */
struct assignment {
    int patient_id;
    int priority;
    int doctor;
    char rooms[ROOMS + 1];    /* '0' = free, '1' = occupied */
};

#endif
