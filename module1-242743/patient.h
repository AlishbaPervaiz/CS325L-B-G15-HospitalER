#ifndef PATIENT_H
#define PATIENT_H

/* The record that travels through the pipe. */
struct patient {
    int  id;
    char name[50];
    int  severity;
};

#endif
