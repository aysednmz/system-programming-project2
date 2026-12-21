#!/usr/bin/env bash

set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
TEMP_DIR="$(mktemp -d)"
RUNNER="$TEMP_DIR/mydu_runner"
RESULT="$PROJECT_DIR/doc/student2_e3_results.txt"

cleanup() {
    rm -rf "$TEMP_DIR"
}
trap cleanup EXIT

mkdir -p "$PROJECT_DIR/doc"

cat > "$TEMP_DIR/runner.c" <<'C'
#include "dir_manager.h"
#include <stdlib.h>

int main(int argc, char *argv[])
{
    if (argc != 3)
        return 1;

    return mydu(argv[1], atoi(argv[2]));
}
C

gcc -Wall -Wextra -Wpedantic -std=c11 \
    -I"$PROJECT_DIR/include" \
    "$PROJECT_DIR/src/dir_manager.c" \
    "$TEMP_DIR/runner.c" \
    -o "$RUNNER"

TEST_DIR="$TEMP_DIR/hardlink_test"
mkdir -p "$TEST_DIR"

printf "x" > "$TEST_DIR/original.txt"

for i in $(seq 1 100); do
    ln "$TEST_DIR/original.txt" "$TEST_DIR/link_$i.txt"
done

FILES=$(find "$TEST_DIR" -type f | wc -l)

{
    echo "STUDENT 2 - EXPERIMENT E3"
    echo "Hard link inode tracking comparison"
    echo "Original file size: 1 byte"
    echo "Number of hard links: 100"
    echo "Total directory entries: $FILES"
    echo "Each configuration is repeated 5 times."
    echo

    for mode in 1 0; do
        if [ "$mode" -eq 1 ]; then
            LABEL="Tracking ON"
        else
            LABEL="Tracking OFF"
        fi

        TOTAL=0
        ERRORS=0

        echo "$LABEL"

        for repetition in 1 2 3 4 5; do
            OUTPUT=$("$RUNNER" "$TEST_DIR" "$mode" 2>&1)

            SIZE=$(printf '%s\n' "$OUTPUT" |
                awk '/^Total size:/ && /bytes$/ {print $3; exit}')

            ERROR=$(printf '%s\n' "$OUTPUT" |
                awk -F': ' '/^Errors:/ {print $2; exit}')

            SIZE=${SIZE:-0}
            ERROR=${ERROR:-0}

            TOTAL=$((TOTAL + SIZE))
            ERRORS=$((ERRORS + ERROR))

            echo "Run $repetition: $SIZE bytes, Errors: $ERROR"
        done

        AVERAGE=$((TOTAL / 5))

        echo "Average size: $AVERAGE bytes"
        echo "Total errors across 5 runs: $ERRORS"
        echo
    done

    echo "Expected result:"
    echo "Tracking ON: 1 byte"
    echo "Tracking OFF: 101 bytes"
    echo
    echo "H3 evaluation: Inode tracking prevents hard link double counting."
} | tee "$RESULT"

echo "E3 results saved to: $RESULT"
