#include "types.h"
#include "stat.h"
#include "user.h"

int
main(void)
{
  int pid;

  if(setroom(9) == -1)
    printf(1, "PASS: invalid room -> -1\n");
  else
    printf(1, "FAIL: invalid room\n");

  setroom(2);
  if(setroom(3) == -1)
    printf(1, "PASS: doosra room -> -1 (room 2 pehle se hai)\n");
  else
    printf(1, "FAIL: doosra room mil gaya\n");
  setroom(2);

  // Blocking test: A room 0 lega, B wait karega
  pid = fork();
  if(pid == 0){
    setroom(0);
    printf(1, "A: room 0 mila\n");
    sleep(100);
    setroom(0);
    printf(1, "A: room 0 chhoda\n");
    exit();
  }
  sleep(20);
  if(fork() == 0){
    printf(1, "B: room 0 maang raha\n");
    setroom(0);
    printf(1, "B: room 0 mila (A ke baad)\n");
    setroom(0);
    exit();
  }
  wait();
  wait();

  // exit() release test: C room 1 le ke bina chhode exit karega
  if(fork() == 0){
    setroom(1);
    printf(1, "C: room 1 mila, bina chhode exit\n");
    exit();
  }
  wait();
  if(setroom(1) == 0){
    printf(1, "PASS: exit() ne room 1 azaad kiya\n");
    setroom(1);
  } else {
    printf(1, "FAIL: room 1 azaad nahi hua\n");
  }

  printf(1, "roomtest khatam\n");
  exit();
}
