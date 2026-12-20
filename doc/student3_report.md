## File Operations and I/O Buffering Benchmark Module

**Responsible Student:** Ümit AK

### 1. Implementation and Design

The file operations and I/O buffering benchmark module was developed in C (`-std=c11`, `_POSIX_C_SOURCE 200809L`) using Linux/POSIX interfaces without external libraries. The module is organized into `include/file_ops.h` and `src/file_ops.c` and exposes both standalone C functions and shell dispatch helpers (`is_file_ops_command()` and `run_file_ops_command()`) for integration into `shell.c`.

#### File and Link Operations

- `mylink source target`: Creates a hard link using `link()`, associating a second directory entry with the same inode.
- `mysymlink target link_name`: Creates a symbolic link using `symlink()`.
- `myreadlink link_name`: Reads and displays a symbolic link target using `readlink()`. Because `readlink()` does not null-terminate the output buffer, the implementation allocates a dynamic buffer (initialized from `lstat().st_size` with a 256-byte minimum), doubles it with `realloc()` if needed, appends `'\0'`, and frees the memory on all paths.
- `mychmod mode file`: Strictly validates octal permission strings (`0`–`7`, up to `07777`) and applies them using `chmod()`.
- `myumask mask`: Validates an octal mask (`0`–`0777`), updates the process creation mask using `umask()`, and prints the previous mask, new mask, and resulting effective permissions for newly created files (`0666 & ~mask`) and directories (`0777 & ~mask`).
- `myunlink file`: Removes a directory entry using `unlink()`.

All system-call failures are checked and reported to `stderr` together with the relevant path and `strerror(errno)`.

#### Open-After-Unlink Verification

A separate test program (`tests/test_open_unlink.c`) demonstrates POSIX inode reference-counting semantics: a file is created and opened with `open()`, written, and verified with `stat()` (`st_nlink == 1`). While the descriptor remains open, `myunlink()` removes the directory entry. The test distinguishes between the absence of the directory entry (`lstat()` fails with `ENOENT`) and continued access through the open descriptor (`fstat(fd)` succeeds with `st_nlink == 0` and identical inode/size, and `lseek()` + `read()` recover the complete payload byte-for-byte). After the final `close(fd)`, both the link count and open descriptor count drop to zero, releasing the resource (verified via `ENOENT` on reopen and `EBADF` on `read()`).

#### Four-Method I/O Buffering Benchmark (`mycat_bench`)

The copy benchmark implements four methods and writes each copy to a separate target file, removing any leftover target beforehand so outputs are always recreated cleanly. Before copying, `stat()` compares `(st_dev, st_ino)` of source and target to reject identical source/target paths.

- **Method A (Byte-level system calls):** `copy_syscall_byte()` copies one byte per `read(fd, &c, 1)` and `write(fd, &c, 1)` call with explicit error and zero-write checks.
- **Method B (Buffered system calls):** `copy_syscall_buffered()` allocates a dynamic buffer of 128 B, 1 KiB, 8 KiB, or 64 KiB and handles short reads and short writes in a write loop until all read bytes are written.
- **Method C (Character-level stdio):** `copy_stdio_char()` copies via `fgetc()` and `fputc()`. The read variable is declared as `int` so that `EOF` (`-1`) is never confused with byte `0xFF`. Before `fclose()`, `fflush()` and `ferror()` are checked explicitly for write errors.
- **Method D (Buffered stdio):** `copy_stdio_buffered()` copies via `fread()` and `fwrite()` using 128 B, 1 KiB, 8 KiB, and 64 KiB buffers, checking `ferror()` and `fflush()` before `fclose()`.

Every output file is verified against the source for exact byte size and byte-for-byte content equality (`verify_files_identical()` in C and `stat` + `cmp -s` in the benchmark script).

### 2. Experimental Method — E4

**Research Question (RQ4):** What performance difference exists between system-call-based and standard-C-library-based copying methods?

**Hypotheses:**

- **H1:** Copying with the unbuffered system-call approach (one byte per `read()`/`write()`) takes longer than copying with the buffered system-call approach.
- **H2:** Increasing the buffer size used for `read()`/`write()` initially improves performance; however, the improvement is not expected to continue at the same rate under all conditions.

**Experimental Setup and Controlled Conditions:**

- **Independent variables:** Copying method (A, B, C, D) and application buffer size (1 B, 128 B, 1 KiB, 8 KiB, 64 KiB).
- **Observed outcomes:** Real, user, and system execution time (in seconds), arithmetic mean across 3 runs, and output correctness (size and byte-for-byte match).
- **Controlled conditions:** Same source file, hardware, OS, kernel, compiler flags, and temporary file system across all 30 runs.
- **Environment:** Ubuntu 26.04.1 LTS on WSL2 (`Linux 6.18.58.1-microsoft-standard-WSL2`).
- **Hardware:** AMD Ryzen 5 5600H with Radeon Graphics (12 logical CPUs), 11 GiB RAM allocated to WSL2.
- **Test file system:** `tmpfs` (`/tmp`).
- **Compiler and flags:** `gcc (Ubuntu 15.2.0-16ubuntu1) 15.2.0` with `-Wall -Wextra -Wpedantic -std=c11`.
- **Source test file:** `20,971,520` bytes (20 MiB), deterministic binary data containing all byte values `0x00..0xFF` (SHA-256: `424ba971938d30d5471f237c0efb9a70e88c43cc5599e266ccbf3372c60702b9`).
- **Measurement command:** `/usr/bin/time -f "%e %U %S" ./file_ops_cli mycat_bench -m <method> [-b <bytes>] <src> <dst>`
- **Measurement scope:** Each timed run covers process execution, opening the source and target files, copying all 20 MiB, flushing buffers (`fflush()` in stdio methods), and closing files (`close()`/`fclose()`). Output verification (`stat` and `cmp -s`) runs after timing completes.
- **Experiment date:** 20 December 2026.

### 3. Experimental Results

All 30 benchmark runs (10 configurations × 3 repetitions) produced outputs with the exact source size (`20,971,520` bytes) and identical byte content (`PASS`).

**Table 1. Real execution time (s) across three runs, mean real time, and output verification for copying a 20 MiB file**

| Method / Buffer | Run 1 (s) | Run 2 (s) | Run 3 (s) | Mean Real (s) | Correctness |
|---|---:|---:|---:|---:|:---:|
| read/write - 1 B (A) | 39.720 | 38.250 | 37.260 | 38.410 | PASS |
| read/write - 128 B (B) | 0.380 | 0.330 | 0.350 | 0.353 | PASS |
| read/write - 1 KiB (B) | 0.050 | 0.060 | 0.060 | 0.057 | PASS |
| read/write - 8 KiB (B) | 0.030 | 0.030 | 0.080 | 0.047 | PASS |
| read/write - 64 KiB (B) | 0.030 | 0.020 | 0.020 | 0.023 | PASS |
| fgetc/fputc - 1 B (C) | 0.210 | 0.220 | 0.240 | 0.223 | PASS |
| fread/fwrite - 128 B (D) | 0.030 | 0.030 | 0.030 | 0.030 | PASS |
| fread/fwrite - 1 KiB (D) | 0.030 | 0.030 | 0.020 | 0.027 | PASS |
| fread/fwrite - 8 KiB (D) | 0.030 | 0.040 | 0.030 | 0.033 | PASS |
| fread/fwrite - 64 KiB (D) | 0.020 | 0.020 | 0.020 | 0.020 | PASS |

**Table 2. Mean real, user, and system execution times (s) for each copying method and buffer size**

| Method / Buffer | Mean Real (s) | Mean User (s) | Mean System (s) |
|---|---:|---:|---:|
| read/write - 1 B (A) | 38.410 | 3.150 | 35.250 |
| read/write - 128 B (B) | 0.353 | 0.027 | 0.317 |
| read/write - 1 KiB (B) | 0.057 | 0.000 | 0.050 |
| read/write - 8 KiB (B) | 0.047 | 0.000 | 0.040 |
| read/write - 64 KiB (B) | 0.023 | 0.000 | 0.023 |
| fgetc/fputc - 1 B (C) | 0.223 | 0.187 | 0.027 |
| fread/fwrite - 128 B (D) | 0.030 | 0.003 | 0.020 |
| fread/fwrite - 1 KiB (D) | 0.027 | 0.000 | 0.023 |
| fread/fwrite - 8 KiB (D) | 0.033 | 0.000 | 0.027 |
| fread/fwrite - 64 KiB (D) | 0.020 | 0.000 | 0.020 |

![Figure 1. Mean real execution time (s) for copying a 20 MiB binary file on WSL2 tmpfs across all methods and buffer sizes](student3_e4_chart.svg)

*Figure 1.* Comparison of mean real execution time (s) across three runs for copying a 20 MiB binary file on WSL2 `tmpfs`: (a) all ten configurations on a log10 scale and (b) buffered `read()`/`write()` versus `fread()`/`fwrite()` across 128 B, 1 KiB, 8 KiB, and 64 KiB buffers.

### 4. Discussion of Hypotheses and Findings

- **Evaluation of H1 (Supported):** Unbuffered 1-byte `read()`/`write()` required a mean real time of **38.410 s**, whereas buffered `read()`/`write()` took **0.353 s** at 128 B (108.8× faster) and **0.023 s** at 64 KiB (1,670.0× faster). In Method A, copying 20,971,520 bytes executes ~41.94 million system calls; Table 2 confirms that **35.250 s (91.8%)** was spent in kernel mode (`sys`) handling user-to-kernel transitions and VFS overhead.
- **Evaluation of H2 (Supported):** Increasing the `read()`/`write()` buffer size produced steep initial reductions—from **38.410 s** (1 B) to **0.353 s** (128 B, saving 38.057 s) and to **0.057 s** (1 KiB, saving 0.296 s)—followed by clearly diminishing gains at **8 KiB** (**0.047 s**) and **64 KiB** (**0.023 s**). Once the number of system calls drops into the low thousands, memory-copy throughput and process startup dominate, preventing further proportional speedups.
- **Comparison of System Calls vs. `stdio` (RQ4):** Even character-by-character `fgetc()`/`fputc()` (**0.223 s**) was **172.2× faster** than 1-byte `read()`/`write()` (**38.410 s**). Table 2 shows the exact mechanism: glibc `stdio` buffers I/O internally in user space, collapsing kernel time from **35.250 s** down to **0.027 s**, while shifting the remaining cost into user-space per-character calls (**0.187 s**, 83.9% of real time). Similarly, `fread()`/`fwrite()` at **128 B** (**0.030 s**) was **11.8× faster** than 128 B `read()`/`write()` (**0.353 s**) because `stdio` aggregates small 128 B calls into page-sized internal buffers before invoking kernel I/O. At **64 KiB**, both approaches converge (**0.023 s** vs. **0.020 s**) since both make only ~640 syscalls.
- **Measurement Variance and Outliers:** Minor run-to-run variation was observed, including a `0.080 s` spike on Run 3 of `read/write - 8 KiB` (compared to `0.030 s` on Runs 1 and 2) and a slight increase in `fread/fwrite - 8 KiB` mean (`0.033 s`) over `1 KiB` (`0.027 s`). These fluctuations reflect host OS/WSL2 hypervisor scheduling jitter and the `0.01 s` (10 ms) resolution of `/usr/bin/time`, which becomes noticeable once total copy time falls below 50 ms. Furthermore, because the test ran on RAM-backed `tmpfs`, measurements isolate system-call and buffering overhead rather than physical SSD/HDD latency; absolute times on persistent block storage would differ.

### 5. Software Testing

The module compiled cleanly with `-Wall -Wextra -Wpedantic -Werror -std=c11` and zero warnings (both standalone and alongside the other project modules). The automated test script (`tests/test_file_ops.sh`) executed in an isolated temporary directory without root privileges.

**Table 3. Automated test results for the file operations and benchmark module**

| Metric | Result |
|---|---:|
| Total tests | 10 |
| Passed | 10 |
| Failed | 0 |
| Success rate | 100% |

All 10 test scenarios—including hard links, symbolic links and `readlink()`, `chmod()`, `umask()` effect on newly created files, `unlink()`, the separate open-after-unlink lifecycle test, 4-method binary copy (`0x00..0xFF`), leftover target recreation, and identical source/target rejection—passed.

### 6. Limitations and Experimental Evidence

- Measurements were collected on WSL2 `tmpfs` (in-memory filesystem) using `/usr/bin/time` with `0.01 s` granularity; results should not be generalized to physical disk filesystems without re-measuring under disk I/O conditions.
- `mychmod` and `myumask` support octal modes (symbolic modes such as `u+x` are outside the core scope).

Recorded evidence files:

- `doc/student3_test_results.txt`
- `doc/student3_e4_results.txt`
- `doc/student3_e4_results.csv`
- `doc/student3_e4_chart.svg`