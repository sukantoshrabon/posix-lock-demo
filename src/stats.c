/*
 * Module: Lock Contention Telemetry, Min/Avg/Max Statistics & CSV Export
 * Author: Ratul Chakraborty (ID: 242-115-244)
 */
#include "lock_demo.h"
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <time.h>

void die_perror(const char *msg) {
    fprintf(stderr, "[FATAL] %s: %s (errno=%d)\n", msg, strerror(errno), errno);
    exit(EXIT_FAILURE);
}

double now_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        die_perror("clock_gettime");
    }
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

const char *mode_to_str(LockMode mode) {
    switch (mode) {
        case MODE_UNLOCKED:        return "UNLOCKED";
        case MODE_FCNTL_WHOLE:     return "FCNTL_WHOLE";
        case MODE_FLOCK:           return "FLOCK";
        case MODE_LOCKF:           return "LOCKF";
        case MODE_FCNTL_BYTERANGE: return "FCNTL_BYTERANGE";
        default:                   return "UNKNOWN";
    }
}

void print_summary_table(const RunSummary *s) {
    int64_t lost = s->expected_total - s->actual_total;
    printf("\n+-------------------------------------------------------------+\n");
    printf("| Mode: %-20s | Procs: %-3d | Ops/Proc: %-6d |\n",
           s->mode_name, s->num_procs, s->ops_per_proc);
    printf("+-------------------------------------------------------------+\n");
    printf("| Expected Final Value : %-36ld |\n", (long)s->expected_total);
    printf("| Actual Final Value   : %-36ld |\n", (long)s->actual_total);
    printf("| Lost Updates         : %-36ld |\n", (long)lost);
    printf("| Contention (Min/Avg/Max ms): %.3f / %.3f / %.3f ms\n",
           s->min_wait_ms, s->avg_wait_ms, s->max_wait_ms);
    printf("| Total Wall Time      : %.3f ms\n", s->wall_time_ms);
    printf("+-------------------------------------------------------------+\n");
}

void print_wait_bar_chart(const WorkerResult *results, int num_procs) {
    double max_val = 0.001;
    for (int i = 0; i < num_procs; i++) {
        if (results[i].total_wait_ms > max_val) {
            max_val = results[i].total_wait_ms;
        }
    }

    printf("\nPer-Process Lock Contention Wait Time (ms):\n");
    for (int i = 0; i < num_procs; i++) {
        int bar_len = (int)((results[i].total_wait_ms / max_val) * 40.0);
        printf("  Worker %2d (PID %6d) | ", results[i].worker_id, (int)results[i].pid);
        for (int b = 0; b < bar_len; b++) putchar('#');
        printf(" %.3f ms\n", results[i].total_wait_ms);
    }
}
