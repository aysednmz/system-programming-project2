
## Mini-Shell and Redirection Module

**Responsible Student:** Ayşe Dönmez

### 1. Implementation and Design

The mini-shell module was developed in C using Linux/POSIX interfaces. It reads commands interactively, separates arguments from redirection operators, and supports single-quoted and double-quoted arguments.

External commands are executed using `fork()`, `execvp()`, and `waitpid()`. The parent process waits until the child process completes its execution before accepting the next command.

Redirections are applied inside the child process before command execution using `open()`, `dup2()`, and `close()`. This approach prevents permanent modification of the parent shell's standard file descriptors.

The module supports all six required redirection operators:

- `>`: Standard output redirection.
- `>>`: Append output redirection.
- `<`: Standard input redirection.
- `2>`: Standard error redirection.
- `2>&1`: Standard error duplication to the current standard output destination.
- `N>`: Output redirection for a specified file descriptor.

Redirection operators are applied from left to right. Invalid commands, missing filenames, permission errors, and invalid redirection operations are handled with error messages without terminating the mini-shell.

### 2. Experimental Method — E1

**Research Question (RQ1):** How does redirection order affect the destinations of standard output and standard error?

**Hypothesis (H4):** Applying redirection operators from left to right produces different output destinations when their order changes.

- Independent variable: Order of redirection operators.
- Observed outcomes: Standard output and standard error destinations, terminal output, and file contents.
- Controlled conditions: The same command, execution environment, and file system.
- Environment: Ubuntu on WSL2.
- Linux kernel: 6.18.58.1-microsoft-standard-WSL2.
- Test file system: tmpfs.
- Experiment date: 17 December 2026.

The same command was executed with two different redirection orders:

Scenario 1:

```bash
sh -c 'echo OUT; echo ERR >&2' > both.txt 2>&1
```

Scenario 2:

```bash
sh -c 'echo OUT; echo ERR >&2' 2>&1 > onlyout.txt
```

### 3. Experimental Results

**Table 1. Effect of redirection order on output destinations**

| Redirection order | stdout target | stderr target | Terminal output | File contents |
|---|---|---|---|---|
| `> both.txt 2>&1` | both.txt | both.txt | None | OUT, ERR |
| `2>&1 > onlyout.txt` | onlyout.txt | Original stdout | ERR | OUT |

The shell prompts are excluded from the command-output comparison.

In the first scenario, standard output is redirected to `both.txt`. Standard error is then connected to the same destination. As a result, both OUT and ERR are written to the file.

In the second scenario, standard error is first connected to the original standard output destination. Standard output is subsequently redirected to `onlyout.txt`. Therefore, ERR appears in the terminal-output capture, while OUT is written to the file.

The experimental results support hypothesis H4 and demonstrate that redirection order directly affects output destinations.

### 4. Software Testing

The module was compiled using the `-Wall`, `-Wextra`, and `-Wpedantic` compiler options without warnings during the tested build.

The automated test suite evaluated:

- External command execution and process waiting.
- Single-quoted and double-quoted arguments.
- Blank input and invalid commands.
- Permission errors.
- Output and append redirection.
- Input redirection.
- Standard error redirection.
- Redirection order.
- File descriptor redirection.
- Invalid redirections and error recovery.
- Quoted filenames and adjacent operators.

**Table 2. Automated test results**

| Metric | Result |
|---|---:|
| Total tests | 12 |
| Passed | 12 |
| Failed | 0 |
| Success rate | 100% |

All 12 automated tests passed successfully.

### 5. Limitations

The mini-shell is limited to the required command execution and redirection functionality. Full POSIX shell compatibility, pipes, background execution, job control, and variable expansion are outside the implemented scope.

### 6. Experimental and Test Evidence

The experimental outputs and automated test results are recorded in the following files:

- `doc/student1_e1_results.txt`
- `doc/student1_test_results.txt`
