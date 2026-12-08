/*
 * Module: CLI Menu, Argument Parsing, Input Validation & Execution Orchestrator
 * Author: Sukanto Biswas Shrabon (ID: 232-115-242) - Team Leader
 */
#include "lock_demo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int read_int_range(const char *prompt, int min_v, int max_v) {
    char buf[64];
    char *endptr;
    while (1) {
        printf("%s [%d..%d]: ", prompt, min_v, max_v);
        if (!fgets(buf, sizeof(buf), stdin)) exit(EXIT_SUCCESS);
        long val = strtol(buf, &endptr, 10);
        if (endptr != buf && (*endptr == '\n' || *endptr == '\0') &&
            val >= min_v && val <= max_v) {
            return (int)val;
        }
        printf("Invalid input. Enter an integer between %d and %d.\n", min_v, max_v);
    }
}

int main(int argc, char *argv[]) {
    /* Non-interactive CLI mode for automated testing: ./lock_demo <mode> <procs> <ops> */
    if (argc == 4) {
        int mode = atoi(argv[1]);
        int procs = atoi(argv[2]);
        int ops = atoi(argv[3]);
        if (mode < 1 || mode > 5 || procs < 1 || procs > MAX_PROCS || ops < 1 || ops > MAX_OPS) {
            fprintf(stderr, "Usage: %s <mode 1..5> <procs 1..%d> <ops 1..%d>\n",
                    argv[0], MAX_PROCS, MAX_OPS);
            return EXIT_FAILURE;
        }
        log_init(EVENT_LOG_FILE);
        RunSummary s = run_counter_experiment((LockMode)mode, procs, ops, true);
        print_summary_table(&s);
        log_close();
        return EXIT_SUCCESS;
    }

    int num_procs = 5;
    int ops_per_proc = 1000;
    log_init(EVENT_LOG_FILE);

    while (1) {
        printf("\n======================================================\n");
        printf(" POSIX File Locking & Race Condition Demonstrator\n");
        printf(" Current Config: %d Processes x %d Ops/Process\n", num_procs, ops_per_proc);
        printf("======================================================\n");
        printf(" 1. Configure Processes & Operations\n");
        printf(" 2. Run Unlocked Mode (Lost Updates Demo)\n");
        printf(" 3. Run Locked Mode: fcntl() Whole-File + Contention Chart\n");
        printf(" 4. Compare Mechanisms: fcntl() vs flock() vs lockf()\n");
        printf(" 5. Benchmark: Whole-File vs Byte-Range Locking\n");
        printf(" 6. Readers-Writers Demo (Starvation vs Fair Fix)\n");
        printf(" 7. Two-File Deadlock Demo (Detection vs Lock Ordering)\n");
        printf(" 0. Exit\n");

        int choice = read_int_range("Select option", 0, 7);
        if (choice == 0) break;

        switch (choice) {
            case 1:
                num_procs = read_int_range("Number of child processes", 1, MAX_PROCS);
                ops_per_proc = read_int_range("Operations per process", 1, MAX_OPS);
                break;
            case 2: {
                RunSummary s = run_counter_experiment(MODE_UNLOCKED, num_procs, ops_per_proc, true);
                print_summary_table(&s);
                break;
            }
            case 3: {
                RunSummary s = run_counter_experiment(MODE_FCNTL_WHOLE, num_procs, ops_per_proc, true);
                print_summary_table(&s);
                break;
            }
            case 4:
                run_mechanism_comparison(num_procs, ops_per_proc, 5);
                break;
            case 5:
                run_byterange_benchmark(num_procs, ops_per_proc, 5);
                break;
            case 6:
                demo_readers_writers(false);
                demo_readers_writers(true);
                break;
            case 7:
                demo_deadlock(false);
                demo_deadlock(true);
                break;
        }
    }

    log_close();
    printf("Event log saved to %s\n", EVENT_LOG_FILE);
    return EXIT_SUCCESS;
}
