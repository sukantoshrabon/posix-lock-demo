/*
 * Module: Readers-Writers (F_RDLCK / F_WRLCK) & Two-File Deadlock Resolution
 * Author: Uttsho Debnath (ID: 242-115-211)
 */
#include "lock_demo.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <errno.h>
#include <string.h>

static int lock_region(int fd, short type, off_t start, off_t len, bool blocking) {
    struct flock fl = {
        .l_type   = type,
        .l_whence = SEEK_SET,
        .l_start  = start,
        .l_len    = len
    };
    int cmd = blocking ? F_SETLKW : F_SETLK;
    while (fcntl(fd, cmd, &fl) < 0) {
        if (errno == EINTR) continue;
        return -1;
    }
    return 0;
}

/*
 * Readers-Writers Demo:
 * Byte 0 = Gatekeeper lock (used only when apply_fair_fix == true to block new readers)
 * Byte 1 = Data lock (F_RDLCK for readers, F_WRLCK for writer)
 */
void demo_readers_writers(bool apply_fair_fix) {
    int fd = open(DATA_FILE, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) die_perror("open rw demo");
    if (write(fd, "00", 2) != 2) die_perror("write rw init");
    close(fd);

    printf("\n=== Readers-Writers Demo (%s) ===\n",
           apply_fair_fix ? "WITH Writer-Priority Gate Fix" : "WITHOUT Fix (Writer Starvation)");

    /* Spawn 3 overlapping readers that hold F_RDLCK in staggered waves */
    for (int r = 0; r < 3; r++) {
        pid_t pid = fflush(stdout); fork();
        if (pid < 0) die_perror("fork reader");
        if (pid == 0) {
            int rfd = open(DATA_FILE, O_RDWR);
            if (rfd < 0) die_perror("reader open");

            usleep((useconds_t)(r * 60000)); /* Stagger reader starts */
            for (int iter = 0; iter < 3; iter++) {
                if (apply_fair_fix) {
                    /* Pass through gatekeeper briefly so pending writer can close gate */
                    lock_region(rfd, F_RDLCK, 0, 1, true);
                    lock_region(rfd, F_RDLCK, 1, 1, true);
                    lock_region(rfd, F_UNLCK, 0, 1, true);
                } else {
                    lock_region(rfd, F_RDLCK, 1, 1, true);
                }
                printf("[Reader %d | PID %d] Acquired F_RDLCK (iter %d)\n", r, (int)getpid(), iter);
                usleep(120000); /* Hold shared read lock */
                lock_region(rfd, F_UNLCK, 1, 1, true);
                usleep(20000);
            }
            close(rfd);
            fflush(stdout); _exit(0);
        }
    }

    /* Spawn 1 writer after readers start */
    pid_t wpid = fflush(stdout); fork();
    if (wpid < 0) die_perror("fork writer");
    if (wpid == 0) {
        int wfd = open(DATA_FILE, O_RDWR);
        if (wfd < 0) die_perror("writer open");
        usleep(40000);

        double t0 = now_ms();
        printf("[Writer   | PID %d] Requesting F_WRLCK...\n", (int)getpid());
        if (apply_fair_fix) {
            /* Close the gate (Byte 0) so no new readers enter while draining active readers */
            lock_region(wfd, F_WRLCK, 0, 1, true);
        }
        lock_region(wfd, F_WRLCK, 1, 1, true);
        double waited = now_ms() - t0;
        printf("[Writer   | PID %d] Acquired F_WRLCK after %.2f ms!\n", (int)getpid(), waited);
        usleep(50000);

        lock_region(wfd, F_UNLCK, 1, 1, true);
        if (apply_fair_fix) {
            lock_region(wfd, F_UNLCK, 0, 1, true);
        }
        close(wfd);
        fflush(stdout); _exit(0);
    }

    for (int i = 0; i < 4; i++) wait(NULL);
}

/*
 * Two-File Deadlock Demo:
 * Process 1 locks A -> B.
 * Process 2 locks B -> A (deadlock), or A -> B (lock-ordering fix).
 */
void demo_deadlock(bool apply_ordering_fix) {
    int fa = open(FILE_A, O_RDWR | O_CREAT | O_TRUNC, 0644);
    int fb = open(FILE_B, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fa < 0 || fb < 0) die_perror("open deadlock files");
    if (write(fa, "A", 1) != 1 || write(fb, "B", 1) != 1) die_perror("write deadlock files");
    close(fa);
    close(fb);

    printf("\n=== Two-File Deadlock Demo (%s) ===\n",
           apply_ordering_fix ? "FIXED via Lock Ordering (A -> B)" : "DEADLOCK Scenario (A->B vs B->A)");

    for (int p = 0; p < 2; p++) {
        pid_t pid = fflush(stdout); fork();
        if (pid < 0) die_perror("fork deadlock");
        if (pid == 0) {
            int f1 = open((p == 0 || apply_ordering_fix) ? FILE_A : FILE_B, O_RDWR);
            int f2 = open((p == 0 || apply_ordering_fix) ? FILE_B : FILE_A, O_RDWR);
            const char *n1 = (p == 0 || apply_ordering_fix) ? "FILE_A" : "FILE_B";
            const char *n2 = (p == 0 || apply_ordering_fix) ? "FILE_B" : "FILE_A";

            if (f1 < 0 || f2 < 0) die_perror("child open deadlock files");

            lock_region(f1, F_WRLCK, 0, 0, true);
            printf("[Proc %d | PID %d] Locked %s\n", p + 1, (int)getpid(), n1);
            usleep(100000); /* Ensure both processes hold their first lock */

            printf("[Proc %d | PID %d] Attempting lock on %s...\n", p + 1, (int)getpid(), n2);
            if (!apply_ordering_fix) {
                /* Use non-blocking F_SETLK + F_GETLK inspection to detect deadlock cleanly */
                if (lock_region(f2, F_WRLCK, 0, 0, false) < 0 &&
                    (errno == EACCES || errno == EAGAIN)) {
                    struct flock probe = { .l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = 0, .l_len = 0 };
                    fcntl(f2, F_GETLK, &probe);
                    printf("[Proc %d | PID %d] DEADLOCK DETECTED! %s held by PID %d (errno=%s). Releasing %s to recover.\n",
                           p + 1, (int)getpid(), n2, (int)probe.l_pid, strerror(errno), n1);
                    lock_region(f1, F_UNLCK, 0, 0, true);
                    close(f1);
                    close(f2);
                    fflush(stdout); _exit(1);
                }
            } else {
                lock_region(f2, F_WRLCK, 0, 0, true);
            }

            printf("[Proc %d | PID %d] Acquired BOTH %s and %s! Work complete.\n",
                   p + 1, (int)getpid(), n1, n2);
            lock_region(f2, F_UNLCK, 0, 0, true);
            lock_region(f1, F_UNLCK, 0, 0, true);
            close(f1);
            close(f2);
            fflush(stdout); _exit(0);
        }
    }

    for (int i = 0; i < 2; i++) wait(NULL);
}
