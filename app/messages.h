#ifndef MESSAGES_H
#define MESSAGES_H

/* Shared by all modules. Change it only after telling the group. */
#define FIFO_M1_M2 "/tmp/er_m1_m2"

struct admit_msg {
    int patient_id;
    int priority;        /* 1 = most urgent */
};

#endif
