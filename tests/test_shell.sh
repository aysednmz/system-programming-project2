#!/usr/bin/env bash

set -u
set -o pipefail
export LC_ALL=C

# Projenin ve minishell dosyasinin konumunu belirliyorum.
PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
MINISHELL="$PROJECT_DIR/minishell"

if [ ! -x "$MINISHELL" ]; then
    echo "Error: run make before testing."
    exit 1
fi

# Test dosyalarini gecici bir dizinde olusturuyorum.
TEST_DIR=$(mktemp -d) || exit 1
trap 'rm -rf -- "$TEST_DIR"' EXIT
cd "$TEST_DIR" || exit 1

passed=0
failed=0

# Komutlari minishell'e gonderip stdout ve stderr ciktilarini ayri tutuyorum.
run_shell()
{
    printf '%s\n' "$@" | "$MINISHELL" > stdout.txt 2> stderr.txt || return 1
    sed 's/minishell> //g; /^$/d' stdout.txt > output.txt
}

# Bekledigim cikti ile gercek ciktiyi karsilastiriyorum.
expect_output()
{
    printf '%s' "$1" > expected.txt
    cmp -s expected.txt output.txt
}

test_external_wait()
{
    run_shell "sh -c 'sleep 1; echo FIRST'" "echo SECOND" &&
    expect_output $'FIRST\nSECOND\n' &&
    [ ! -s stderr.txt ]
}

test_quotes()
{
    run_shell "printf '[%s]\\n' \"\" \"hello world\" 'hello world'" &&
    expect_output $'[]\n[hello world]\n[hello world]\n' &&
    [ ! -s stderr.txt ]
}

test_command_errors()
{
    run_shell "" "   " 'echo "hello' 'unknown_command_xyz123' 'echo still working' &&
    grep -Fq 'Error: unclosed quote' stderr.txt &&
    grep -Fq 'unknown_command_xyz123:' stderr.txt &&
    expect_output $'still working\n'
}

test_permission()
{
    printf '#!/bin/sh\necho unexpected\n' > no_exec.sh &&
    chmod 600 no_exec.sh &&
    run_shell './no_exec.sh' 'echo still working' &&
    grep -Fq 'Permission denied' stderr.txt &&
    expect_output $'still working\n'
}

test_output_append()
{
    run_shell 'echo old > out.txt' 'echo test > out.txt' 'echo more >> out.txt' &&
    printf 'test\nmore\n' > expected.txt &&
    cmp -s expected.txt out.txt &&
    [ ! -s output.txt ] &&
    [ ! -s stderr.txt ]
}

test_input()
{
    printf 'input line\n' > input.txt &&
    run_shell 'cat < input.txt' &&
    cmp -s input.txt output.txt &&
    [ ! -s stderr.txt ]
}

test_stderr()
{
    run_shell 'ls nonexistent_file_xyz123 2> errors.txt' &&
    grep -Fq 'nonexistent_file_xyz123' errors.txt &&
    [ ! -s output.txt ] &&
    [ ! -s stderr.txt ]
}

test_order_first()
{
    run_shell "sh -c 'echo OUT; echo ERR >&2' > both.txt 2>&1" &&
    printf 'OUT\nERR\n' > expected.txt &&
    cmp -s expected.txt both.txt &&
    [ ! -s output.txt ] &&
    [ ! -s stderr.txt ]
}

test_order_second()
{
    run_shell "sh -c 'echo OUT; echo ERR >&2' 2>&1 > onlyout.txt" &&
    printf 'OUT\n' > expected.txt &&
    cmp -s expected.txt onlyout.txt &&
    expect_output $'ERR\n' &&
    [ ! -s stderr.txt ]
}

test_descriptors()
{
    run_shell "sh -c 'echo FD3 >&3' 3> fd3.txt" "sh -c 'echo FD9 >&9' 9> fd9.txt" &&
    printf 'FD3\n' > expected3.txt &&
    printf 'FD9\n' > expected9.txt &&
    cmp -s expected3.txt fd3.txt &&
    cmp -s expected9.txt fd9.txt &&
    [ ! -s output.txt ] &&
    [ ! -s stderr.txt ]
}

test_redirection_errors()
{
    run_shell 'echo >' 'cat < nonexistent_input_xyz123' 'echo test 2>&11' 'echo still working' &&
    grep -Fq 'Error: missing redirection filename' stderr.txt &&
    grep -Fq 'nonexistent_input_xyz123' stderr.txt &&
    grep -Fq 'Error: invalid descriptor duplication' stderr.txt &&
    expect_output $'still working\n'
}

test_quoted_filename()
{
    run_shell 'echo "hello world">"with space.txt"' 'cat <"with space.txt"' &&
    expect_output $'hello world\n' &&
    cmp -s expected.txt 'with space.txt' &&
    [ ! -s stderr.txt ]
}

# Her test icin otomatik PASS veya FAIL sonucu yazdiriyorum.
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

echo "Mini-shell and Redirection Tests"

run_test "External command and waitpid" test_external_wait
run_test "Single and double quotes" test_quotes
run_test "Blank input and command errors" test_command_errors
run_test "Permission denied" test_permission
run_test "Output and append redirection" test_output_append
run_test "Input redirection" test_input
run_test "Stderr redirection" test_stderr
run_test "Redirection order: stdout first" test_order_first
run_test "Redirection order: stderr first" test_order_second
run_test "File descriptor 3 and 9" test_descriptors
run_test "Invalid redirections and recovery" test_redirection_errors
run_test "Quoted filenames and adjacent operators" test_quoted_filename

echo "-------------------------------"
echo "Passed: $passed"
echo "Failed: $failed"

# Bir test bile basarisiz olursa hata kodu donduruyorum.
if [ "$failed" -ne 0 ]; then
    exit 1
fi

exit 0