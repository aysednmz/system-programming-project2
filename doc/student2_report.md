# Student 2 Report — Directory Listing and Inode Analysis

## 1. Introduction

This part of the project focuses on directory listing, directory size calculation and inode analysis.

The main objectives are:
- Implementing the `myls -F` command.
- Implementing the `mydu` command.
- Preventing hard links from being counted more than once.
- Evaluating directory scanning performance and inode tracking through experiments.

## 2. Implementation

### 2.1. Directory Listing — myls -F

The `myls -F [directory]` command lists the contents of a directory.

The implementation uses:
- `opendir()` to open the directory.
- `readdir()` to read directory entries.
- `closedir()` to close the directory.
- `lstat()` to obtain file information without following symbolic links.
- `qsort()` to sort entry names alphabetically.

The command adds a suffix to each entry:
- `/` for directories.
- `@` for symbolic links.
- `*` for executable regular files.

The allocated memory is released after listing the directory.

### 2.2. Directory Size Calculation — mydu

The `mydu [directory]` command calculates the total logical size of files in a directory and its subdirectories.

The implementation uses `lstat()` and the `st_size` field to calculate file sizes.

Important features:
- Directories are scanned recursively.
- The `.` and `..` entries are skipped.
- Symbolic link targets are not followed.
- Errors are reported, and scanning continues when possible.
- The total size is displayed in bytes, KiB and MiB.

To avoid keeping too many directory streams open, child directory paths are stored and processed after the current directory stream is closed.

### 2.3. Hard Link Tracking

Hard links can refer to the same file through different directory entries. Counting every entry separately can cause the same file to be counted multiple times.

The implementation identifies files using the pair `(st_dev, st_ino)`:
- `st_dev` identifies the filesystem.
- `st_ino` identifies the inode.

When inode tracking is enabled, an inode is counted only once.

The command supports two modes:

- `mydu [directory]`: hard link tracking enabled.
- `mydu -n [directory]`: hard link tracking disabled.

## 3. Experiment E2 — Directory Scanning Performance

### 3.1. Objective

The objective of E2 is to observe how the number of files and directory depth affect directory scanning performance.

### 3.2. Method

The experiment was performed using automatically generated directory structures.

The flat directory scenarios contained 100, 1,000 and 5,000 files.

The depth scenarios contained 100 files in the deepest directory, with directory depths of 1, 5 and 10.

Each scenario was repeated five times. The average execution time was calculated from these runs.

### 3.3. Results

| Scenario | Files | Directories | Average time (ms) | Total errors |
|---|---:|---:|---:|---:|
| Files_100 | 100 | 1 | 1 | 0 |
| Files_1000 | 1,000 | 1 | 3 | 0 |
| Files_5000 | 5,000 | 1 | 20 | 0 |
| Depth_1 | 100 | 2 | 1 | 0 |
| Depth_5 | 100 | 6 | 1 | 0 |
| Depth_10 | 100 | 11 | 3 | 0 |

### 3.4. Evaluation

The results show that scanning time increases as the number of files increases.

The 5,000-file scenario required 20 ms on average, while the 100-file scenario required 1 ms.

In the depth experiments, the number of files was kept constant at 100. The measured average times were 1 ms for Depth_1, 1 ms for Depth_5 and 3 ms for Depth_10.

No errors were reported in any of the experiments.

These results indicate that the number of directory entries has a more visible effect on execution time in the tested scenarios than directory depth.

Execution times are rounded to whole milliseconds and include process startup overhead. Therefore, very short measurements should be interpreted as approximate results.

## 4. Experiment E3 — Hard Link Inode Tracking

### 4.1. Objective

The objective of E3 is to evaluate whether inode tracking prevents the same file from being counted multiple times through hard links.

### 4.2. Method

A test directory was created with one original file of 1 byte and 100 hard links to that file.

The experiment was performed in two configurations:
- Tracking ON: inode tracking enabled.
- Tracking OFF: inode tracking disabled.

Each configuration was repeated five times.

### 4.3. Results

**Tracking ON**

| Run | Total size (bytes) | Errors |
|---|---:|---:|
| 1 | 1 | 0 |
| 2 | 1 | 0 |
| 3 | 1 | 0 |
| 4 | 1 | 0 |
| 5 | 1 | 0 |
| Average | 1 | 0 |

**Tracking OFF**

| Run | Total size (bytes) | Errors |
|---|---:|---:|
| 1 | 101 | 0 |
| 2 | 101 | 0 |
| 3 | 101 | 0 |
| 4 | 101 | 0 |
| 5 | 101 | 0 |
| Average | 101 | 0 |

The test directory contained 101 directory entries referring to the same underlying file.

### 4.4. Evaluation

With inode tracking enabled, the total size was 1 byte because the same inode was counted only once.

With inode tracking disabled, the total size was 101 bytes because all 101 directory entries were counted separately.

The expected results were obtained in all five runs, and no errors were reported.

Therefore, the experiment supports hypothesis H3: inode tracking prevents hard link double counting.

## 5. Conclusion

The Student 2 implementation provides directory listing and directory size calculation functionality.

The `myls -F` command lists directory entries in alphabetical order and identifies directories, symbolic links and executable files.

The `mydu` command calculates logical file sizes, supports recursive directory scanning and provides an option to disable hard link tracking.

The E2 experiment showed that the number of directory entries had a more visible effect on execution time than directory depth in the tested scenarios.

The E3 experiment demonstrated that inode tracking correctly prevents hard links from being counted multiple times.

Overall, the implementation and experiments demonstrate the importance of directory handling and inode-based file identification in filesystem operations.
