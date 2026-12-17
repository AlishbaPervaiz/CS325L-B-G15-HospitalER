#ifndef ASSIGNMENT_H
#define ASSIGNMENT_H

/* Sent from the dispatcher to the room worker through a pipe. */
struct assignment {
    int patient_id;
    int priority;
    int doctor;
};

#endif
