
# System Programming Project 2

Custom Mini-Shell and File System Analysis Tool developed in C using Linux/POSIX system calls.

## Current Implementation

The mini-shell and redirection module includes:

- Interactive command input.
- Command and argument parsing.
- Single-quoted and double-quoted arguments.
- External command execution using fork(), execvp(), and waitpid().
- Input, output, append, and standard error redirection.
- File descriptor redirection.
- Left-to-right redirection processing.
- Error handling and recovery.

## Build and Run

Compile the project:

```bash
make
```

Start the mini-shell:

```bash
./minishell
```

Press Ctrl+D to exit the mini-shell.

Remove compiled files:

```bash
make clean
```

## Command Examples

```bash
ls -l
pwd
echo "Hello World"
```

## Supported Redirections

| Operator | Description |
|---|---|
| `>` | Redirect standard output |
| `>>` | Append standard output |
| `<` | Redirect standard input |
| `2>` | Redirect standard error |
| `2>&1` | Duplicate standard output destination |
| `N>` | Redirect a specified file descriptor |

### Redirection Examples

```bash
echo hello > out.txt
echo more >> out.txt
cat < out.txt
ls missing.txt 2> errors.txt
```

### Redirection Order Examples

```bash
sh -c 'echo OUT; echo ERR >&2' > both.txt 2>&1
sh -c 'echo OUT; echo ERR >&2' 2>&1 > onlyout.txt
```

### File Descriptor Example

```bash
sh -c 'echo FD3 >&3' 3> fd3.txt
```

## Automated Testing

Run the test suite:

```bash
make
./tests/test_suite.sh
```

Current mini-shell and redirection test results:

- Total tests: 12
- Passed: 12
- Failed: 0

## Documentation

- [Mini-Shell Module Report](doc/student1_report.md)
- [E1 Experimental Results](doc/student1_e1_results.txt)
- [Automated Test Results](doc/student1_test_results.txt)

## Limitations

- Maximum command input length: 1023 bytes.
- Maximum argument count: 128, including the command.
- Maximum redirection count: 64 per command.
- Pipes, background execution, job control, and variable expansion are not implemented.

## Project Status

The mini-shell and redirection module has been implemented and tested. Other project modules and final integration are pending.
