#ifndef MESSAGES_H
#define MESSAGES_H

/* Shared by all modules. Change it only after telling the group. */
#define FIFO_M1_M2 "/tmp/er_m1_m2"

struct admit_msg {
    int patient_id;
    int priority;        /* 1 = most urgent */
};

#define FIFO_M3_M1 "/tmp/er_m3_m1"

struct lab_result {          /* Member 3 -> Member 1 */
    int  patient_id;
    char test[32];
    char result[64];
};

#endif
