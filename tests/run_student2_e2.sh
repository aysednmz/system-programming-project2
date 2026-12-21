#!/usr/bin/env bash

set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
TEMP_DIR="$(mktemp -d)"
RUNNER="$TEMP_DIR/mydu_runner"
RESULT="$PROJECT_DIR/doc/student2_e2_results.txt"

cleanup() {
    rm -rf "$TEMP_DIR"
}
trap cleanup EXIT

mkdir -p "$PROJECT_DIR/doc"

# mydu fonksiyonunu çağıran küçük test programı
cat > "$TEMP_DIR/runner.c" <<'C'
#include "dir_manager.h"

int main(int argc, char *argv[])
{
    if (argc != 2)
        return 1;

    return mydu(argv[1], 1);
}
C

gcc -Wall -Wextra -Wpedantic -std=c11 \
    -I"$PROJECT_DIR/include" \
    "$PROJECT_DIR/src/dir_manager.c" \
    "$TEMP_DIR/runner.c" \
    -o "$RUNNER"

# Farklı dosya sayıları için test klasörleri
for count in 100 1000 5000; do
    DIR="$TEMP_DIR/files_$count"
    mkdir -p "$DIR"

    for i in $(seq 1 "$count"); do
        printf "x" > "$DIR/file_$i.txt"
    done
done

# Farklı derinlikler için test klasörleri
for depth in 1 5 10; do
    DIR="$TEMP_DIR/depth_$depth"
    CURRENT="$DIR"

    mkdir -p "$CURRENT"

    for level in $(seq 1 "$depth"); do
        CURRENT="$CURRENT/level_$level"
        mkdir -p "$CURRENT"
    done

    for i in $(seq 1 100); do
        printf "x" > "$CURRENT/file_$i.txt"
    done
done

{
    echo "STUDENT 2 - EXPERIMENT E2"
    echo "Directory scanning performance"
    echo "Each scenario is repeated 5 times."
    echo
    printf "%-20s %-12s %-12s %-15s %-12s\n" \
        "Scenario" "Files" "Directories" "Average(ms)" "Errors"
    echo "----------------------------------------------------------------"

    run_case() {
        local name="$1"
        local directory="$2"
        local files
        local directories
        local total_time=0
        local total_errors=0

        files=$(find "$directory" -type f | wc -l)
        directories=$(find "$directory" -type d | wc -l)

        for repetition in 1 2 3 4 5; do
            local start
            local end
            local output
            local elapsed
            local errors

            start=$(date +%s%N)
            output=$("$RUNNER" "$directory" 2>&1)
            end=$(date +%s%N)

            elapsed=$(( (end - start) / 1000000 ))
            errors=$(printf '%s\n' "$output" |
                awk -F': ' '/^Errors:/ {print $2}' | tail -n 1)

            errors=${errors:-0}

            total_time=$((total_time + elapsed))
            total_errors=$((total_errors + errors))
        done

        local average=$((total_time / 5))

        printf "%-20s %-12s %-12s %-15s %-12s\n" \
            "$name" "$files" "$directories" "$average" "$total_errors"
    }

    for count in 100 1000 5000; do
        run_case "Files_$count" "$TEMP_DIR/files_$count"
    done

    for depth in 1 5 10; do
        run_case "Depth_$depth" "$TEMP_DIR/depth_$depth"
    done

    echo
    echo "Note: Average time is the arithmetic mean of 5 runs."
    echo "Directory count includes the root directory."
    echo "Error column is the sum of reported errors across 5 runs."
} | tee "$RESULT"

echo
echo "E2 results saved to: $RESULT"
