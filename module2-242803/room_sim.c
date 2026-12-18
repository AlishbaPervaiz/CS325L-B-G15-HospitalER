/* Experiment: First Fit vs Best Fit on a larger hospital (100 rooms). */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define ROOMS 100

static int size[ROOMS];
static int busy_until[ROOMS];

static long long now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000000000LL + t.tv_nsec;
}

static int find(int need, int best, int time) {
    int chosen = -1;
    for (int i = 0; i < ROOMS; i++) {
        if (busy_until[i] > time || size[i] < need) continue;
        if (!best) return i;
        if (chosen < 0 || size[i] < size[chosen]) chosen = i;
    }
    return chosen;
}

int main(void) {
    int sizes[] = {100, 500, 1000, 5000, 10000};
    const int trials = 20;
    printf("requests,first_us,best_us,first_rejected_pct,best_rejected_pct\n");
    for (int s = 0; s < 5; s++) {
        int n = sizes[s];
        double t[2] = {0}, rej[2] = {0};
        for (int trial = 0; trial < trials; trial++) {
            for (int best = 0; best < 2; best++) {
                srand(242803 + trial);              /* same requests for both */
                for (int i = 0; i < ROOMS; i++) {
                    int r = rand() % 10;            /* 60% size 1, 30% size 2, 10% size 4 */
                    size[i] = r < 6 ? 1 : r < 9 ? 2 : 4;
                    busy_until[i] = 0;
                }
                int rejected = 0;
                long long spent = 0;
                for (int k = 0; k < n; k++) {
                    int r = rand() % 10;
                    int need = r < 5 ? 1 : r < 8 ? 2 : 4;
                    int stay = 5 + rand() % 20;
                    long long a = now_ns();
                    int room = find(need, best, k / 2);   /* 2 requests per time unit */
                    spent += now_ns() - a;
                    if (room < 0) rejected++;
                    else busy_until[room] = k / 2 + stay;
                }
                t[best] += spent / 1000.0;
                rej[best] += 100.0 * rejected / n;
            }
        }
        printf("%d,%.1f,%.1f,%.1f,%.1f\n", n, t[0] / trials, t[1] / trials,
               rej[0] / trials, rej[1] / trials);
    }
    return 0;
}
