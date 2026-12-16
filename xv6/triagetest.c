// Test: the most urgent process should finish first.
#include "types.h"
#include "stat.h"
#include "user.h"

int
main(void)
{
  int order[3] = {3, 2, 1};     // least urgent is created first
  int i;

  if(settriage(9) != -1)
    printf(1, "FAIL: bad priority accepted\n");
  settriage(1);                 // parent creates all children first

  for(i = 0; i < 3; i++){
    if(fork() == 0){
      volatile int x = 0;
      int k;
      settriage(order[i]);
      sleep(10);
      for(k = 0; k < 200000000; k++)
        x++;
      printf(1, "finished: priority %d\n", order[i]);
      exit();
    }
  }
  for(i = 0; i < 3; i++)
    wait();
  exit();
}
