#!/usr/bin/env bash
set -e

BIN="./lock_demo"

echo "=== Test 1-3: Unlocked Mode Repeated Runs (5 procs x 1000 ops, Expected: 5000) ==="
for run in 1 2 3; do
    echo "--- Unlocked Run #$run ---"
    $BIN 1 5 1000
done

echo "=== Test 4: fcntl() Whole-File Lock Correctness (5 procs x 1000 ops) ==="
$BIN 2 5 1000

echo "=== Test 5: flock() BSD Whole-File Lock Correctness (5 procs x 1000 ops) ==="
$BIN 3 5 1000

echo "=== Test 6: lockf() POSIX Lock Correctness (5 procs x 1000 ops) ==="
$BIN 4 5 1000

echo "=== Test 7: fcntl() Byte-Range Lock Correctness (8 procs x 1000 ops) ==="
$BIN 5 8 1000

echo "=== Test 8: High-Contention Stress Test (16 procs x 2000 ops = 32000) ==="
$BIN 2 16 2000

echo "=== Test 9: Invalid CLI Argument Handling ==="
if $BIN 99 5 100 2>/dev/null; then
    echo "FAIL: Accepted invalid mode"
    exit 1
else
    echo "PASS: Rejected invalid mode cleanly"
fi

echo "=== Test 10: Verify Event Log Generation ==="
test -s events.log && head -n 6 events.log && echo "PASS: events.log populated"