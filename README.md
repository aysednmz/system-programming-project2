# System Programming Term Project 2 — Custom Mini-Shell and File System Analysis Tool

Modular Linux/POSIX C application (`-std=c11`, zero compiler warnings with `-Wall -Wextra -Wpedantic`) combining an interactive mini-shell with redirections, recursive directory/inode analysis, file/link operations, and a four-method I/O buffering benchmark.

## Team & Task Allocation

| Member | Student No | Module & Responsibilities | Experiments / RQs |
|---|---|---|---|
| **Ayşe Dönmez** (Student 1) | B251202351 | Mini-shell core, command/quote parsing, `fork`/`execvp`/`waitpid`, `dup2` redirections (`>`, `>>`, `<`, `2>`, `2>&1`, `N>`) | RQ1, H4, E1 |
| **Nurgül Dinçer** (Student 2) | B231202067 | Directory & inode analysis (`myls -F`, `mydu`, `mydu -n`), `opendir`/`readdir`/`closedir`, `lstat`, `(st_dev, st_ino)` tracking | RQ2, RQ3, H3, E2, E3 |
| **Ümit AK** (Student 3) | B241202351 | File/link commands (`mylink`, `mysymlink`, `myreadlink`, `mychmod`, `myumask`, `myunlink`), open-after-unlink test, 4-method `mycat_bench` | RQ4, H1, H2, E4 |

## Build and Run

Compile the integrated `minishell` executable (warning-free under `-Wall -Wextra -Wpedantic -std=c11`):

```bash
make
```

Run the interactive shell:

```bash
./minishell
```

Press `Ctrl+D` to exit. Remove compiled object files and the binary:

```bash
make clean
```

## Supported Commands

### 1. External Commands & Redirections

Supports whitespace splitting, single/double-quoted arguments, and left-to-right redirection processing (for both external and built-in commands):

| Operator | Behaviour |
|---|---|
| `>` | Redirect `stdout` to a file (create/truncate) |
| `>>` | Append `stdout` to a file |
| `<` | Redirect `stdin` from a file |
| `2>` | Redirect `stderr` to a file |
| `2>&1` | Duplicate `stderr` to current `stdout` target |
| `N>` | Redirect file descriptor `N` (e.g., `3>` or `9>`) to a file |

Examples:

```bash
echo "Hello World" > out.txt
echo more >> out.txt
cat < out.txt
ls missing.txt 2> errors.txt
sh -c 'echo OUT; echo ERR >&2' > both.txt 2>&1
sh -c 'echo OUT; echo ERR >&2' 2>&1 > onlyout.txt
sh -c 'echo FD3 >&3' 3> fd3.txt
```

### 2. Directory & Inode Analysis Built-ins

| Command | Description |
|---|---|
| `myls -F [directory]` | Sorted directory listing using `lstat()` with type suffixes: `/` (directory), `@` (symlink), `*` (executable regular file) |
| `mydu [directory]` | Recursive logical size (`st_size` in bytes, KiB, MiB) with `(st_dev, st_ino)` hard-link deduplication and bounded open `DIR*` streams |
| `mydu -n [directory]` | Same recursive traversal with hard-link tracking disabled (for E3 comparison) |

### 3. File, Link & I/O Benchmark Built-ins

| Command | Description |
|---|---|
| `mylink <source> <target>` | Create a hard link (`link()`) |
| `mysymlink <target> <link_name>` | Create a symbolic link (`symlink()`) |
| `myreadlink <link_name>` | Read and print symbolic link target (`readlink()`) |
| `mychmod <octal_mode> <file>` | Change permission bits (`chmod()`) |
| `myumask [octal_mask]` | Display or update process creation mask (`umask()`) and effective modes |
| `myunlink <file>` | Remove directory entry (`unlink()`) |
| `mycat_bench <source> <target_prefix>` | Copy `<source>` using all 4 methods (A: 1 B `read/write`, B: 128 B–64 KiB `read/write`, C: `fgetc/fputc`, D: 128 B–64 KiB `fread/fwrite`) to separate recreated targets and verify exact size & byte content |
| `mycat_bench -m <A\|B\|C\|D> [-b <bytes>] <source> <target>` | Run a single benchmark method/buffer configuration for isolated `/usr/bin/time` measurement |

## Automated Tests & Experiments

Run the unified automated test suite (runs in isolated temporary directories via `mktemp -d`, requires no root privileges, outputs automatic `PASS`/`FAIL`):

```bash
make
./tests/test_suite.sh
```

Suite summary (**29/29 PASS**):
- `tests/test_shell.sh` — 12 tests (external execution, quotes, redirections, left-to-right order, FD 3/9, error recovery)
- `tests/test_dir_manager.sh` — 7 tests (`myls -F`, redirected built-ins, `mydu` / `mydu -n` hard-link & symlink safety, integrated `file_ops` built-ins & `myumask` persistence)
- `tests/test_file_ops.sh` — 10 tests (strict `-Werror` build, `mylink`/`mysymlink`/`myreadlink`/`mychmod`/`myumask`/`myunlink`, separate `tests/test_open_unlink.c` lifecycle proof, 4-method binary copy verification, target recreation, same-file rejection)

Reproduce individual experiments:

```bash
bash tests/run_student2_e2.sh     # E2: Directory traversal scaling
bash tests/run_student2_e3.sh     # E3: Hard-link inode tracking effect
./tests/run_benchmark_e4.sh       # E4: 20 MiB x 3 runs I/O buffering benchmark
python3 tests/generate_e4_chart.py
```

## Documentation & Evidence

- [Final Technical Report (PDF)](doc/Project_Report.pdf)
- [Student 1 Report (Mini-Shell & E1)](doc/student1_report.md) — [E1 results](doc/student1_e1_results.txt), [Test log](doc/student1_test_results.txt)
- [Student 2 Report (Directory/Inode & E2/E3)](doc/student2_report.md) — [E2 results](doc/student2_e2_results.txt), [E3 results](doc/student2_e3_results.txt)
- [Student 3 Report (File Ops & E4)](doc/student3_report.md) — [E4 results](doc/student3_e4_results.txt), [E4 CSV](doc/student3_e4_results.csv), [E4 chart](doc/student3_e4_chart.svg), [Test log](doc/student3_test_results.txt)

## Known Limitations

- Maximum command line length: 1023 bytes; maximum arguments: 128; maximum redirections per command: 64.
- Pipes (`|`), background execution (`&`), job control, variable expansion, and full POSIX shell scripting are outside the mandatory project scope.
- `mychmod` and `myumask` accept octal modes only (symbolic modes such as `u+x` are out of scope).
- E4 timings were measured on WSL2 `tmpfs` with `/usr/bin/time` (`0.01 s` granularity) and isolate syscall/buffering overhead rather than physical block-device latency.