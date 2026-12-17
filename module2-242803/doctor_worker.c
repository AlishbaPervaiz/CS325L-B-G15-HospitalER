/* Picks an available doctor, taking turns. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
    if (argc != 3 || atoi(argv[1]) < 1 || strlen(argv[2]) != 3) return 100;
    int start = (atoi(argv[1]) - 1) % 3;
    for (int i = 0; i < 3; i++) {
        int k = (start + i) % 3;
        if (argv[2][k] == '1') {
            printf("[doctor worker %d] chose doctor %d\n", (int)getpid(), k + 1);
            return k + 1;
        }
    }
    printf("[doctor worker %d] no doctor available\n", (int)getpid());
    return 100;
}
