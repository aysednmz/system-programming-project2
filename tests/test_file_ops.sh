#!/usr/bin/env bash

set -u
set -o pipefail
export LC_ALL=C

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
TEST_DIR=$(mktemp -d) || exit 1
trap 'rm -rf -- "$TEST_DIR"' EXIT

CLI="$TEST_DIR/file_ops_cli"
OPEN_UNLINK_BIN="$TEST_DIR/test_open_unlink"

passed=0
failed=0

run_test()
{
    local name="$1"
    shift

    if "$@"; then
        echo "[PASS] $name"
        passed=$((passed + 1))
    else
        echo "[FAIL] $name"
        failed=$((failed + 1))
    fi
}

test_strict_compile()
{
    gcc -Wall -Wextra -Wpedantic -Werror -std=c11 -I"$PROJECT_DIR/include" \
        "$PROJECT_DIR/src/file_ops.c" "$PROJECT_DIR/tests/file_ops_test.c" \
        -o "$CLI" &&
    gcc -Wall -Wextra -Wpedantic -Werror -std=c11 -I"$PROJECT_DIR/include" \
        "$PROJECT_DIR/src/file_ops.c" "$PROJECT_DIR/tests/test_open_unlink.c" \
        -o "$OPEN_UNLINK_BIN"
}

test_mylink()
{
    printf 'hardlink content\n' > "$TEST_DIR/orig.txt" &&
    "$CLI" mylink "$TEST_DIR/orig.txt" "$TEST_DIR/hard.txt" &&
    [ "$(stat -c %i "$TEST_DIR/orig.txt")" = "$(stat -c %i "$TEST_DIR/hard.txt")" ] &&
    [ "$(stat -c %h "$TEST_DIR/orig.txt")" = "2" ] &&
    rm -f "$TEST_DIR/orig.txt" &&
    [ "$(cat "$TEST_DIR/hard.txt")" = "hardlink content" ] &&
    [ "$(stat -c %h "$TEST_DIR/hard.txt")" = "1" ]
}

test_symlink_readlink()
{
    printf 'symlink target data\n' > "$TEST_DIR/sym_target.txt" &&
    "$CLI" mysymlink "$TEST_DIR/sym_target.txt" "$TEST_DIR/sym_link" &&
    [ -L "$TEST_DIR/sym_link" ] &&
    [ "$("$CLI" myreadlink "$TEST_DIR/sym_link")" = "$TEST_DIR/sym_target.txt" ] &&
    ! "$CLI" myreadlink "$TEST_DIR/sym_target.txt" 2>/dev/null &&
    ! "$CLI" myreadlink "$TEST_DIR/missing_link" 2>/dev/null
}

test_mychmod()
{
    printf 'perm file\n' > "$TEST_DIR/perm.txt" &&
    "$CLI" mychmod 0644 "$TEST_DIR/perm.txt" &&
    [ "$(stat -c %a "$TEST_DIR/perm.txt")" = "644" ] &&
    "$CLI" mychmod 0755 "$TEST_DIR/perm.txt" &&
    [ "$(stat -c %a "$TEST_DIR/perm.txt")" = "755" ] &&
    "$CLI" mychmod 600 "$TEST_DIR/perm.txt" &&
    [ "$(stat -c %a "$TEST_DIR/perm.txt")" = "600" ] &&
    ! "$CLI" mychmod 999 "$TEST_DIR/perm.txt" 2>/dev/null &&
    ! "$CLI" mychmod abc "$TEST_DIR/perm.txt" 2>/dev/null
}

test_myumask()
{
    "$CLI" umask_demo 0022 "$TEST_DIR/u_022.txt" >/dev/null &&
    [ "$(stat -c %a "$TEST_DIR/u_022.txt")" = "644" ] &&
    "$CLI" umask_demo 0077 "$TEST_DIR/u_077.txt" >/dev/null &&
    [ "$(stat -c %a "$TEST_DIR/u_077.txt")" = "600" ] &&
    "$CLI" umask_demo 0027 "$TEST_DIR/u_027.txt" >/dev/null &&
    [ "$(stat -c %a "$TEST_DIR/u_027.txt")" = "640" ] &&
    ! "$CLI" myumask 0888 2>/dev/null
}

test_myunlink()
{
    printf 'delete me\n' > "$TEST_DIR/to_delete.txt" &&
    "$CLI" myunlink "$TEST_DIR/to_delete.txt" &&
    [ ! -e "$TEST_DIR/to_delete.txt" ] &&
    ! "$CLI" myunlink "$TEST_DIR/to_delete.txt" 2>/dev/null
}

test_open_after_unlink()
{
    "$OPEN_UNLINK_BIN" "$TEST_DIR/open_unlink_file.txt" > "$TEST_DIR/open_unlink.log" &&
    grep -Fq "lstat -> ENOENT" "$TEST_DIR/open_unlink.log" &&
    grep -Fq "nlink=0" "$TEST_DIR/open_unlink.log" &&
    grep -Fq "read intact via open fd" "$TEST_DIR/open_unlink.log" &&
    grep -Fq "resource released" "$TEST_DIR/open_unlink.log"
}

test_mycat_bench_binary()
{
    python3 -c 'import sys; sys.stdout.buffer.write(bytes(range(256)) * 256)' \
        > "$TEST_DIR/bin_src.dat" &&
    "$CLI" mycat_bench "$TEST_DIR/bin_src.dat" "$TEST_DIR/copy" >/dev/null 2>/dev/null &&
    for suffix in _A_1B _B_128B _B_1KiB _B_8KiB _B_64KiB _C_char _D_128B _D_1KiB _D_8KiB _D_64KiB; do
        [ -f "$TEST_DIR/copy${suffix}" ] || return 1
        [ "$(stat -c %s "$TEST_DIR/copy${suffix}")" = "65536" ] || return 1
        cmp -s "$TEST_DIR/bin_src.dat" "$TEST_DIR/copy${suffix}" || return 1
    done
}

test_target_recreation()
{
    printf 'stale leftover data\n' > "$TEST_DIR/recreate_B_1KiB" &&
    "$CLI" mycat_bench -m B -b 1024 "$TEST_DIR/bin_src.dat" "$TEST_DIR/recreate_B_1KiB" &&
    cmp -s "$TEST_DIR/bin_src.dat" "$TEST_DIR/recreate_B_1KiB"
}

test_same_file_rejected()
{
    "$CLI" mylink "$TEST_DIR/bin_src.dat" "$TEST_DIR/bin_src_hardlink.dat" &&
    ! "$CLI" mycat_bench -m B -b 1024 "$TEST_DIR/bin_src.dat" "$TEST_DIR/bin_src.dat" 2>/dev/null &&
    ! "$CLI" mycat_bench -m D -b 1024 "$TEST_DIR/bin_src.dat" "$TEST_DIR/bin_src_hardlink.dat" 2>/dev/null &&
    [ "$(stat -c %s "$TEST_DIR/bin_src.dat")" = "65536" ]
}

echo "File Operations and Benchmark Tests"

run_test "Strict warning-free build (-Wall -Wextra -Wpedantic -Werror)" test_strict_compile
run_test "Hard link creation and persistence (mylink)" test_mylink
run_test "Symbolic link creation and readlink (mysymlink/myreadlink)" test_symlink_readlink
run_test "Permission changes and invalid mode handling (mychmod)" test_mychmod
run_test "Umask effect on newly created files (myumask)" test_myumask
run_test "Directory entry removal and error handling (myunlink)" test_myunlink
run_test "Open file remains readable after unlink until close" test_open_after_unlink
run_test "Four-method binary copy (0x00..0xFF) and verification (mycat_bench)" test_mycat_bench_binary
run_test "Leftover target file recreation" test_target_recreation
run_test "Reject identical source and target files" test_same_file_rejected

echo "-------------------------------"
echo "Passed: $passed"
echo "Failed: $failed"

if [ "$failed" -ne 0 ]; then
    exit 1
fi

exit 0