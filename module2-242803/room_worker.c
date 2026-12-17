/* Picks a room (5 rooms, in turn). */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
    if (argc != 2 || atoi(argv[1]) < 1) return 100;
    int room = (atoi(argv[1]) - 1) % 5 + 1;
    printf("[room worker %d] chose room %d\n", (int)getpid(), room);
    return room;
}
