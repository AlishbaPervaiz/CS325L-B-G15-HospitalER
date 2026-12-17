/* Picks a doctor (3 doctors, in turn). */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
    if (argc != 2 || atoi(argv[1]) < 1) return 100;
    int doctor = (atoi(argv[1]) - 1) % 3 + 1;
    printf("[doctor worker %d] chose doctor %d\n", (int)getpid(), doctor);
    return doctor;
}
