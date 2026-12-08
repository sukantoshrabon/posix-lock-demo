/*
 * Module: Core Multi-Process Engine, POSIX File Locking (fcntl/flock/lockf) & Byte-Range Locking
 * Author: Sukanto Biswas Shrabon (ID: 232-115-242) - Team Leader
 */
#include <sched.h>
#include "lock_demo.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <errno.h>
#include <string.h>

static void init_data_file(const char *path, int num_records) {
    int fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) die_perror("open init_data_file");

    int64_t zero = 0;
    for (int i = 0; i < num_records; i++) {
        if (write(fd, &zero, sizeof(int64_t)) != sizeof(int64_t)) {
            die_perror("write init zero");
        }
    }
    if (close(fd) < 0) die_perror("close init_data_file");
}

static int64_t sum_data_file(const char *path, int num_records) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) die_perror("open sum_data_file");

    int64_t total = 0, val = 0;
    for (int i = 0; i < num_records; i++) {
        if (read(fd, &val, sizeof(int64_t)) != sizeof(int64_t)) {
            die_perror("read sum_data_file");
        }
        total += val;
    }
    close(fd);
    return total;
}

static void acquire_lock(int fd, LockMode mode, off_t offset, off_t len) {
    if (mode == MODE_UNLOCKED) return;

    if (mode == MODE_FCNTL_WHOLE || mode == MODE_FCNTL_BYTERANGE) {
        struct flock fl = {
            .l_type   = F_WRLCK,
            .l_whence = SEEK_SET,
            .l_start  = (mode == MODE_FCNTL_BYTERANGE) ? offset : 0,
            .l_len    = (mode == MODE_FCNTL_BYTERANGE) ? len : 0
        };
        while (fcntl(fd, F_SETLKW, &fl) < 0) {
            if (errno == EINTR) continue;
            die_perror("fcntl F_SETLKW acquire");
        }
    } else if (mode == MODE_FLOCK) {
        while (flock(fd, LOCK_EX) < 0) {
            if (errno == EINTR) continue;
            die_perror("flock LOCK_EX");
        }
    } else if (mode == MODE_LOCKF) {
        if (lseek(fd, 0, SEEK_SET) < 0) die_perror("lseek before lockf");
        while (lockf(fd, F_LOCK, 0) < 0) {
            if (errno == EINTR) continue;
            die_perror("lockf F_LOCK");
        }
    }
}

static void release_lock(int fd, LockMode mode, off_t offset, off_t len) {
    if (mode == MODE_UNLOCKED) return;

    if (mode == MODE_FCNTL_WHOLE || mode == MODE_FCNTL_BYTERANGE) {
        struct flock fl = {
            .l_type   = F_UNLCK,
            .l_whence = SEEK_SET,
            .l_start  = (mode == MODE_FCNTL_BYTERANGE) ? offset : 0,
            .l_len    = (mode == MODE_FCNTL_BYTERANGE) ? len : 0
        };
        if (fcntl(fd, F_SETLK, &fl) < 0) die_perror("fcntl F_UNLCK");
    } else if (mode == MODE_FLOCK) {
        if (flock(fd, LOCK_UN) < 0) die_perror("flock LOCK_UN");
    } else if (mode == MODE_LOCKF) {
        if (lseek(fd, 0, SEEK_SET) < 0) die_perror("lseek before lockf unlock");
        if (lockf(fd, F_ULOCK, 0) < 0) die_perror("lockf F_ULOCK");
    }
}

static void worker_loop(int worker_id, LockMode mode, int ops_per_proc,
                        int num_records, int pipe_write_fd, bool verbose_log) {
    /* Open inside child so each process has an independent open file description */
    int fd = open(DATA_FILE, O_RDWR);
    if (fd < 0) die_perror("child open DATA_FILE");

    pid_t pid = getpid();
    const char *mstr = mode_to_str(mode);
    WorkerResult res = {
        .pid = pid,
        .worker_id = worker_id,
        .ops_completed = 0,
        .total_wait_ms = 0.0,
        .max_wait_ms = 0.0
    };

    for (int op = 0; op < ops_per_proc; op++) {
        int rec_idx = (num_records > 1) ? ((worker_id + op) % num_records) : 0;
        off_t offset = (off_t)(rec_idx * (int)sizeof(int64_t));

        double t0 = now_ms();
        acquire_lock(fd, mode, offset, sizeof(int64_t));
        double wait_ms = now_ms() - t0;

        res.total_wait_ms += wait_ms;
        if (wait_ms > res.max_wait_ms) res.max_wait_ms = wait_ms;

        if (verbose_log && op < 5) {
            log_event(pid, mstr, "ACQUIRE", rec_idx, wait_ms);
        }

        /* Non-atomic Read-Modify-Write critical section */
        int64_t val = 0;
        if (lseek(fd, offset, SEEK_SET) < 0) die_perror("child lseek read");
        if (read(fd, &val, sizeof(int64_t)) != sizeof(int64_t)) die_perror("child read");

        val += 1;
        /* Brief yield/delay widens the race window in UNLOCKED mode */
        if (mode == MODE_UNLOCKED) {
            sched_yield();
        }

        if (lseek(fd, offset, SEEK_SET) < 0) die_perror("child lseek write");
        if (write(fd, &val, sizeof(int64_t)) != sizeof(int64_t)) die_perror("child write");

        release_lock(fd, mode, offset, sizeof(int64_t));
        if (verbose_log && op < 5) {
            log_event(pid, mstr, "RELEASE", rec_idx, 0.0);
        }
        res.ops_completed++;
    }

    close(fd);
    if (write(pipe_write_fd, &res, sizeof(res)) != sizeof(res)) {
        die_perror("child pipe write");
    }
    close(pipe_write_fd);
    _exit(EXIT_SUCCESS);
}

RunSummary run_counter_experiment(LockMode mode, int num_procs, int ops_per_proc, bool verbose_log) {
    int num_records = (mode == MODE_FCNTL_BYTERANGE) ? NUM_RECORDS : 1;
    init_data_file(DATA_FILE, num_records);

    int pipes[MAX_PROCS][2];
    pid_t pids[MAX_PROCS];
    WorkerResult results[MAX_PROCS];

    double wall_start = now_ms();

    for (int i = 0; i < num_procs; i++) {
        if (pipe(pipes[i]) < 0) die_perror("pipe");

        pid_t pid = fork();
        if (pid < 0) die_perror("fork");

        if (pid == 0) {
            close(pipes[i][0]);
            /* Close inherited read ends from earlier iterations */
            for (int j = 0; j < i; j++) close(pipes[j][0]);
            worker_loop(i, mode, ops_per_proc, num_records, pipes[i][1], verbose_log);
        } else {
            pids[i] = pid;
            close(pipes[i][1]);
        }
    }

    for (int i = 0; i < num_procs; i++) {
        int status = 0;
        if (waitpid(pids[i], &status, 0) < 0) die_perror("waitpid");
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            fprintf(stderr, "Worker PID %d exited abnormally\n", (int)pids[i]);
        }
        if (read(pipes[i][0], &results[i], sizeof(WorkerResult)) != sizeof(WorkerResult)) {
            die_perror("parent pipe read");
        }
        close(pipes[i][0]);
    }

    double wall_ms = now_ms() - wall_start;
    int64_t actual = sum_data_file(DATA_FILE, num_records);

    double min_w = results[0].total_wait_ms;
    double max_w = results[0].total_wait_ms;
    double sum_w = 0.0;

    for (int i = 0; i < num_procs; i++) {
        if (results[i].total_wait_ms < min_w) min_w = results[i].total_wait_ms;
        if (results[i].total_wait_ms > max_w) max_w = results[i].total_wait_ms;
        sum_w += results[i].total_wait_ms;
    }

    RunSummary summary = {
        .mode_name      = mode_to_str(mode),
        .num_procs      = num_procs,
        .ops_per_proc   = ops_per_proc,
        .expected_total = (int64_t)num_procs * ops_per_proc,
        .actual_total   = actual,
        .min_wait_ms    = min_w,
        .avg_wait_ms    = sum_w / num_procs,
        .max_wait_ms    = max_w,
        .wall_time_ms   = wall_ms
    };

    if (verbose_log && mode != MODE_UNLOCKED) {
        print_wait_bar_chart(results, num_procs);
    }
    return summary;
}

void run_mechanism_comparison(int num_procs, int ops_per_proc, int repeats) {
    LockMode modes[] = { MODE_FCNTL_WHOLE, MODE_FLOCK, MODE_LOCKF };
    export_csv_header(CSV_OUT_FILE);
    int run_id = 1;

    printf("\n=== Locking Mechanism Comparison (%d procs x %d ops, %d runs each) ===\n",
           num_procs, ops_per_proc, repeats);
    printf("%-16s | %-10s | %-10s | %-10s | %-10s | %-10s\n",
           "Mechanism", "Correct?", "MinWait", "AvgWait", "MaxWait", "Wall(ms)");
    printf("-----------------------------------------------------------------------------\n");

    for (int m = 0; m < 3; m++) {
        double min_all = 1e9, max_all = 0.0, sum_avg = 0.0, sum_wall = 0.0;
        bool all_ok = true;

        for (int r = 0; r < repeats; r++) {
            RunSummary s = run_counter_experiment(modes[m], num_procs, ops_per_proc, false);
            export_csv_row(CSV_OUT_FILE, run_id++, &s);
            if (s.actual_total != s.expected_total) all_ok = false;
            if (s.min_wait_ms < min_all) min_all = s.min_wait_ms;
            if (s.max_wait_ms > max_all) max_all = s.max_wait_ms;
            sum_avg += s.avg_wait_ms;
            sum_wall += s.wall_time_ms;
        }
        printf("%-16s | %-10s | %8.3f ms| %8.3f ms| %8.3f ms| %8.3f ms\n",
               mode_to_str(modes[m]), all_ok ? "YES" : "NO",
               min_all, sum_avg / repeats, max_all, sum_wall / repeats);
    }
    printf("CSV exported to %s\n", CSV_OUT_FILE);
}

void run_byterange_benchmark(int num_procs, int ops_per_proc, int repeats) {
    LockMode modes[] = { MODE_FCNTL_WHOLE, MODE_FCNTL_BYTERANGE };
    printf("\n=== Whole-File vs Byte-Range (8 Records) Benchmark (%d procs x %d ops) ===\n",
           num_procs, ops_per_proc);
    printf("%-18s | %-10s | %-10s | %-10s | %-10s\n",
           "Granularity", "Correct?", "AvgWait", "MaxWait", "Wall(ms)");
    printf("--------------------------------------------------------------------\n");

    for (int m = 0; m < 2; m++) {
        double max_all = 0.0, sum_avg = 0.0, sum_wall = 0.0;
        bool all_ok = true;

        for (int r = 0; r < repeats; r++) {
            RunSummary s = run_counter_experiment(modes[m], num_procs, ops_per_proc, false);
            if (s.actual_total != s.expected_total) all_ok = false;
            if (s.max_wait_ms > max_all) max_all = s.max_wait_ms;
            sum_avg += s.avg_wait_ms;
            sum_wall += s.wall_time_ms;
        }
        printf("%-18s | %-10s | %8.3f ms| %8.3f ms| %8.3f ms\n",
               mode_to_str(modes[m]), all_ok ? "YES" : "NO",
               sum_avg / repeats, max_all, sum_wall / repeats);
    }
}
