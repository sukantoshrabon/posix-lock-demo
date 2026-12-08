/*
 * Module: Timestamped Process Event Logger (events.log Recorder)
 * Author: Sukanto Biswas Shrabon (ID: 232-115-242) - Team Leader
 */
#include "lock_demo.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <time.h>

static int log_fd = -1;

void log_init(const char *filepath) {
    log_fd = open(filepath, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644);
    if (log_fd < 0) die_perror("open event log");
    const char *hdr = "timestamp_ms,pid,mode,event,record_idx,wait_ms\n";
    if (write(log_fd, hdr, strlen(hdr)) < 0) die_perror("write log header");
}

void log_event(pid_t pid, const char *mode, const char *event, int record_idx, double wait_ms) {
    if (log_fd < 0) return;
    char buf[256];
    int len = snprintf(buf, sizeof(buf), "%.3f,%d,%s,%s,%d,%.4f\n",
                       now_ms(), (int)pid, mode, event, record_idx, wait_ms);
    if (len > 0) {
        /* O_APPEND ensures atomic line appends for small writes (< PIPE_BUF) */
        if (write(log_fd, buf, (size_t)len) < 0) {
            fprintf(stderr, "Warning: log write failed: %s\n", strerror(errno));
        }
    }
}

void log_close(void) {
    if (log_fd >= 0) {
        close(log_fd);
        log_fd = -1;
    }
}

void export_csv_header(const char *filepath) {
    FILE *fp = fopen(filepath, "w");
    if (!fp) die_perror("fopen csv header");
    fprintf(fp, "run_id,mode,procs,ops_per_proc,expected,actual,lost_updates,min_wait_ms,avg_wait_ms,max_wait_ms,wall_time_ms\n");
    fclose(fp);
}

void export_csv_row(const char *filepath, int run_id, const RunSummary *s) {
    FILE *fp = fopen(filepath, "a");
    if (!fp) die_perror("fopen csv append");
    int64_t lost = s->expected_total - s->actual_total;
    fprintf(fp, "%d,%s,%d,%d,%ld,%ld,%ld,%.4f,%.4f,%.4f,%.4f\n",
            run_id, s->mode_name, s->num_procs, s->ops_per_proc,
            (long)s->expected_total, (long)s->actual_total, (long)lost,
            s->min_wait_ms, s->avg_wait_ms, s->max_wait_ms, s->wall_time_ms);
    fclose(fp);
}
