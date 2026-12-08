/*
 * Header: Shared Constants, Data Structures & Module Function Prototypes
 * Author: Sukanto Biswas Shrabon (ID: 232-115-242) - Team Leader
 */
#ifndef LOCK_DEMO_H
#define LOCK_DEMO_H

#include <stdint.h>
#include <stdbool.h>
#include <sys/types.h>

#define DATA_FILE      "shared_counter.dat"
#define FILE_A         "deadlock_A.dat"
#define FILE_B         "deadlock_B.dat"
#define EVENT_LOG_FILE "events.log"
#define CSV_OUT_FILE   "results.csv"

#define MAX_PROCS      64
#define MAX_OPS        100000
#define NUM_RECORDS    8

typedef enum {
    MODE_UNLOCKED = 1,
    MODE_FCNTL_WHOLE,
    MODE_FLOCK,
    MODE_LOCKF,
    MODE_FCNTL_BYTERANGE
} LockMode;

typedef struct {
    pid_t pid;
    int worker_id;
    int ops_completed;
    double total_wait_ms;
    double max_wait_ms;
} WorkerResult;

typedef struct {
    const char *mode_name;
    int num_procs;
    int ops_per_proc;
    int64_t expected_total;
    int64_t actual_total;
    double min_wait_ms;
    double avg_wait_ms;
    double max_wait_ms;
    double wall_time_ms;
} RunSummary;

/* Utility & Error Handling */
void die_perror(const char *msg);
double now_ms(void);
const char *mode_to_str(LockMode mode);

/* Logger & CSV */
void log_init(const char *filepath);
void log_event(pid_t pid, const char *mode, const char *event, int record_idx, double wait_ms);
void log_close(void);
void export_csv_header(const char *filepath);
void export_csv_row(const char *filepath, int run_id, const RunSummary *s);

/* Core & Benchmark Experiments */
RunSummary run_counter_experiment(LockMode mode, int num_procs, int ops_per_proc, bool verbose_log);
void run_mechanism_comparison(int num_procs, int ops_per_proc, int repeats);
void run_byterange_benchmark(int num_procs, int ops_per_proc, int repeats);

/* Stats & Terminal Chart */
void print_summary_table(const RunSummary *s);
void print_wait_bar_chart(const WorkerResult *results, int num_procs);

/* Advanced Demos */
void demo_readers_writers(bool apply_fair_fix);
void demo_deadlock(bool apply_ordering_fix);

#endif
