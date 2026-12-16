/* Experiment: FCFS vs non-preemptive Priority Scheduling (one triage desk). */
#include <stdio.h>
#include <stdlib.h>

struct job {
    int arrival, service, priority, done;   /* priority 1 = most urgent */
};

/* Fills the average waiting time of all patients and of critical ones. */
static void simulate(struct job *j, int n, int use_priority,
                     double *all, double *critical) {
    int time = 0, total = 0, total_critical = 0, count_critical = 0;
    for (int i = 0; i < n; i++) j[i].done = 0;

    for (int finished = 0; finished < n; ) {
        int pick = -1;
        for (int i = 0; i < n; i++) {       /* jobs are in arrival order */
            if (j[i].done || j[i].arrival > time) continue;
            if (pick < 0 || (use_priority && j[i].priority < j[pick].priority))
                pick = i;
        }
        if (pick < 0) { time++; continue; } /* nobody has arrived yet */

        int wait = time - j[pick].arrival;
        total += wait;
        if (j[pick].priority == 1) { total_critical += wait; count_critical++; }
        time += j[pick].service;
        j[pick].done = 1;
        finished++;
    }
    *all = (double)total / n;
    *critical = count_critical ? (double)total_critical / count_critical : 0.0;
}

int main(void) {
    int sizes[] = {5, 10, 20, 50, 100};
    const int trials = 200;                 /* average over many random runs */
    struct job jobs[100];
    srand(242743);                          /* same numbers every run */

    printf("patients,fcfs_all,priority_all,fcfs_critical,priority_critical\n");
    for (int s = 0; s < 5; s++) {
        int n = sizes[s];
        double sum[4] = {0};
        for (int t = 0; t < trials; t++) {
            int arrival = 0;
            for (int i = 0; i < n; i++) {
                arrival += rand() % 4;              /* 0-3 minutes apart */
                jobs[i].arrival = arrival;
                jobs[i].service = 2 + rand() % 5;   /* 2-6 minutes */
                jobs[i].priority = 1 + rand() % 3;
            }
            double a, c;
            simulate(jobs, n, 0, &a, &c); sum[0] += a; sum[2] += c;
            simulate(jobs, n, 1, &a, &c); sum[1] += a; sum[3] += c;
        }
        printf("%d,%.2f,%.2f,%.2f,%.2f\n", n, sum[0] / trials, sum[1] / trials,
               sum[2] / trials, sum[3] / trials);
    }
    return 0;
}
