/* SJF vs Round Robin for lab tests. All jobs arrive at time 0.
   Each job takes 1..5 time units (one unit = one lab test step).
   Output: requests, average completion time for SJF, for RR (quantum 1). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define QUANTUM 1
#define TRIALS  20
#define MAXJOBS 200
#define MAXQ    (MAXJOBS * 5 + 10)

static int cmp(const void *a, const void *b) {
    return *(const int *)a - *(const int *)b;
}

/* SJF (non-preemptive): run the shortest job first. */
static double sjf_avg(const int *d, int n) {
    int tmp[MAXJOBS];
    memcpy(tmp, d, n * sizeof tmp[0]);
    qsort(tmp, n, sizeof tmp[0], cmp);
    long t = 0, sum = 0;
    for (int i = 0; i < n; i++) {
        t += tmp[i];
        sum += t;
    }
    return (double)sum / n;
}

/* Round Robin: each job runs for QUANTUM, then goes to the back of the queue. */
static double rr_avg(const int *d, int n) {
    int rem[MAXJOBS], queue[MAXQ];
    memcpy(rem, d, n * sizeof rem[0]);
    int head = 0, tail = 0;
    for (int i = 0; i < n; i++) queue[tail++] = i;
    long t = 0, sum = 0;
    while (head < tail) {
        int j = queue[head++];
        int run = rem[j] < QUANTUM ? rem[j] : QUANTUM;
        t += run;
        rem[j] -= run;
        if (rem[j] > 0) queue[tail++] = j;
        else sum += t;
    }
    return (double)sum / n;
}

int main(void) {
    int sizes[] = {5, 10, 20, 50, 100, 200};
    srand(242710);
    printf("requests,sjf_avg,rr_avg\n");
    for (int s = 0; s < 6; s++) {
        int n = sizes[s];
        double sjf = 0, rr = 0;
        for (int trial = 0; trial < TRIALS; trial++) {
            int d[MAXJOBS];
            for (int i = 0; i < n; i++)
                d[i] = rand() % 5 + 1;
            sjf += sjf_avg(d, n);
            rr += rr_avg(d, n);
        }
        printf("%d,%.2f,%.2f\n", n, sjf / TRIALS, rr / TRIALS);
    }
    return 0;
}
