#!/usr/bin/env bash

set -u
set -o pipefail
export LC_ALL=C

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
MINISHELL="$PROJECT_DIR/minishell"

if [ ! -x "$MINISHELL" ]; then
    echo "Error: run make before testing."
    exit 1
fi

TEST_DIR=$(mktemp -d) || exit 1
trap 'rm -rf -- "$TEST_DIR"' EXIT
cd "$TEST_DIR" || exit 1

passed=0
failed=0

run_shell()
{
    printf '%s\n' "$@" | "$MINISHELL" > stdout.txt 2> stderr.txt || return 1
    sed 's/minishell> //g; /^$/d' stdout.txt > output.txt
}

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

test_myls_classification()
{
    mkdir -p ls_dir/subdir &&
    printf 'regular\n' > ls_dir/alpha.txt &&
    chmod 644 ls_dir/alpha.txt &&
    printf '#!/bin/sh\necho ok\n' > ls_dir/exec.sh &&
    chmod 755 ls_dir/exec.sh &&
    ln -s alpha.txt ls_dir/link_to_alpha &&
    run_shell 'myls -F ls_dir' &&
    grep -Fxq 'alpha.txt' output.txt &&
    grep -Fxq 'exec.sh*' output.txt &&
    grep -Fxq 'link_to_alpha@' output.txt &&
    grep -Fxq 'subdir/' output.txt &&
    [ ! -s stderr.txt ]
}

test_myls_redirected()
{
    run_shell 'myls -F ls_dir > redirected_ls.txt' &&
    grep -Fxq 'alpha.txt' redirected_ls.txt &&
    grep -Fxq 'exec.sh*' redirected_ls.txt &&
    grep -Fxq 'link_to_alpha@' redirected_ls.txt &&
    grep -Fxq 'subdir/' redirected_ls.txt &&
    [ ! -s output.txt ] &&
    [ ! -s stderr.txt ]
}

test_mydu_nested_and_hardlinks()
{
    mkdir -p du_dir/sub &&
    dd if=/dev/zero of=du_dir/f1.bin bs=1 count=100 2>/dev/null &&
    dd if=/dev/zero of=du_dir/sub/f2.bin bs=1 count=200 2>/dev/null &&
    ln du_dir/f1.bin du_dir/sub/f1_hard.bin &&
    ln -s .. du_dir/sub/loop_sym &&
    ln -s f2.bin du_dir/sub/file_sym &&
    run_shell 'mydu du_dir' &&
    grep -Fxq 'Total size: 300 bytes' output.txt &&
    grep -Fxq 'Errors: 0' output.txt &&
    [ ! -s stderr.txt ]
}

test_mydu_no_tracking()
{
    run_shell 'mydu -n du_dir' &&
    grep -Fxq 'Total size: 400 bytes' output.txt &&
    grep -Fxq 'Errors: 0' output.txt &&
    [ ! -s stderr.txt ]
}

test_dir_error_recovery()
{
    run_shell 'myls -F nonexistent_dir_xyz' 'mydu nonexistent_dir_xyz' 'echo still running' &&
    [ -s stderr.txt ] &&
    grep -Fxq 'Errors: 1' output.txt &&
    grep -Fxq 'still running' output.txt
}

test_minishell_file_ops_builtins()
{
    printf 'hello builtin\n' > fo_src.txt &&
    run_shell \
        'mylink fo_src.txt fo_hard.txt' \
        'mysymlink fo_src.txt fo_sym' \
        'myreadlink fo_sym > sym_out.txt' \
        'mychmod 0600 fo_src.txt' \
        'myumask 0077' \
        "sh -c 'touch umask_check.txt'" \
        'myunlink fo_hard.txt' &&
    [ "$(cat sym_out.txt)" = "fo_src.txt" ] &&
    [ "$(stat -c %a fo_src.txt)" = "600" ] &&
    [ "$(stat -c %a umask_check.txt)" = "600" ] &&
    [ ! -e fo_hard.txt ] &&
    [ -f fo_src.txt ] &&
    [ ! -s stderr.txt ]
}

test_minishell_mycat_bench()
{
    dd if=/dev/urandom of=bsrc.bin bs=1024 count=4 2>/dev/null &&
    run_shell 'mycat_bench -m B -b 1024 bsrc.bin bdst.bin' &&
    cmp -s bsrc.bin bdst.bin &&
    [ ! -s stderr.txt ]
}

echo "Directory Manager and Built-in Integration Tests"

run_test "myls -F file type classification" test_myls_classification
run_test "myls -F output redirection" test_myls_redirected
run_test "mydu nested dirs, hard link deduplication, and symlink safety" test_mydu_nested_and_hardlinks
run_test "mydu -n without hard link tracking" test_mydu_no_tracking
run_test "myls/mydu error handling and shell recovery" test_dir_error_recovery
run_test "minishell file_ops built-ins and myumask persistence" test_minishell_file_ops_builtins
run_test "minishell mycat_bench built-in copy verification" test_minishell_mycat_bench

echo "-------------------------------"
echo "Passed: $passed"
echo "Failed: $failed"

if [ "$failed" -ne 0 ]; then
    exit 1
fi

exit 0