/* Test for setlabdeadline (Module 3): a valid deadline is accepted, a bad one is refused. */
#include "types.h"
#include "stat.h"
#include "user.h"

int
main(void)
{
  if(setlabdeadline(0) == -1)
    printf(1, "PASS: delta 0 -> -1\n");
  else
    printf(1, "FAIL: delta 0 accept hua\n");

  if(setlabdeadline(50) == 0)
    printf(1, "PASS: deadline 50 ticks set\n");
  else
    printf(1, "FAIL: deadline set nahi hua\n");

  printf(1, "labtest khatam\n");
  exit();
}
