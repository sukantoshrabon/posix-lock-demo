# POSIX File Locking and Race Condition Demonstrator
**Course:** CSE 322 – Operating Systems Lab (Batch 61 E + F)  
**Team Name:** Bayern  
**Team Members & Individual Contributions**
| Member Name | Student ID | Role & Module Contributions |
| :--- | :--- | :--- |
| **Sukanto Biswas Shrabon** | `232-115-242` | **Team Leader & Part 1:** Core multi-process engine (`fork`/`waitpid`), `fcntl`/`flock`/`lockf` locking, CLI validation, and event logger (`Makefile`, `include/lock_demo.h`, `src/main.c`, `src/core_lock.c`, `src/logger.c`) |
| *Ratul Chakraborty* | 242-115-244 | *Part 2:* High-resolution lock contention analyzer (clock_gettime), min/avg/max statistics, terminal bar charts, and CSV export (src/stats.c, results.csv, events.log) |
| **Uttsho Debnath** | `242-115-211` | **Part 3:** Readers-Writers (`F_RDLCK`/`F_WRLCK`), two-file deadlock detection & resolution, automated test suite (11 test cases), and documentation (`src/rw_deadlock.c`, `tests/run_tests.sh`, `test_report.txt`, `advanced_demos.txt`, `README.md`) |

---

## 1. Project Overview
This project demonstrates multi-process concurrency hazards—specifically **Lost Updates** during non-atomic read-modify-write file operations—and benchmarks POSIX advisory locking mechanisms (`fcntl()`, `flock()`, and `lockf()`) on Linux. It includes a lock contention analyzer using high-resolution monotonic clocks (`clock_gettime`), byte-range vs. whole-file locking benchmarks, a Readers-Writers simulation, and deadlock detection/resolution.

---

## 2. Features Implemented
### Core Features
* **Multi-Process Execution:** Uses `fork()` to spawn $N$ concurrent worker processes and `waitpid()` for parent synchronization.
* **Unlocked Mode (Race Condition Demo):** Demonstrates lost updates on a shared counter file across multiple runs.
* **Locked Mode (`fcntl`):** Protects critical sections with exclusive advisory write locks (`F_SETLKW` with `F_WRLCK`).
* **Lock Contention Analyzer:** Measures per-process and average lock acquisition wait times in milliseconds using `clock_gettime(CLOCK_MONOTONIC)`.
* **CLI Menu & Validation:** Supports interactive and flag-based execution with strict input validation and `errno`/`strerror()` error reporting.
* **Event Logger:** Records PIDs, lock acquisition/release events, and timestamps in `events.log`.

### Advanced Features
* **Locking Mechanism Comparison:** Benchmarks `fcntl()` vs. `flock()` vs. `lockf()` for correctness and contention latency.
* **Byte-Range vs. Whole-File Locking:** Demonstrates reduced contention when locking individual records instead of the entire file.
* **Readers-Writers Simulation:** Uses shared (`F_RDLCK`) and exclusive (`F_WRLCK`) locks, illustrating writer starvation and its mitigation.
* **Deadlock Demo:** Simulates two processes locking two files in opposite orders, detects deadlock via `F_SETLK`/timeout, and resolves it via consistent lock ordering.
* **Statistics & CSV Export:** Calculates min/avg/max wait times, renders terminal bar charts, and exports metrics to `results.csv`.
* **Optional Read-Only Viewer:** Thin viewer inside `viewer/` to inspect generated logs and CSV outputs.

---

## 3. Project Structure
```text
posix-lock-demo/
├── include/
│   └── lock_demo.h         # Shared structures, constants, and function prototypes
├── src/
│   ├── main.c              # CLI menu, argument parsing, and validation
│   ├── core_lock.c        # Unlocked mode, fcntl, flock, lockf, and byte-range locking
│   ├── rw_deadlock.c       # Readers-Writers (F_RDLCK/F_WRLCK) & Deadlock scenarios
│   ├── stats.c             # Contention timing, terminal bar charts, and CSV export
│   └── logger.c            # Timestamped PID event logging
├── tests/
│   └── run_tests.sh        # Automated test runner script
├── Makefile                # Build automation script
├── test_report.txt         # Documented test execution output
├── advanced_demos.txt      # Output logs for advanced locking benchmarks
├── events.log              # Sample runtime event log
└── results.csv             # Sample contention benchmark metrics
