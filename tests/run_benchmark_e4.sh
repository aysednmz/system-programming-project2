#!/usr/bin/env bash

set -euo pipefail
export LC_ALL=C

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
DOC_DIR="$PROJECT_DIR/doc"
CSV_OUT="$DOC_DIR/student3_e4_results.csv"
TXT_OUT="$DOC_DIR/student3_e4_results.txt"

WORK_DIR=$(mktemp -d) || exit 1
trap 'rm -rf -- "$WORK_DIR"' EXIT

CLI="$WORK_DIR/file_ops_cli"
SRC_FILE="$WORK_DIR/source_20MiB.bin"
TIME_FILE="$WORK_DIR/time.out"

mkdir -p "$DOC_DIR"

echo "Compiling benchmark binary with Makefile flags..."
gcc -Wall -Wextra -Wpedantic -std=c11 -I"$PROJECT_DIR/include" \
    "$PROJECT_DIR/src/file_ops.c" "$PROJECT_DIR/tests/file_ops_test.c" \
    -o "$CLI"

echo "Generating 20 MiB deterministic binary source file (all byte values 0x00..0xFF)..."
python3 - "$SRC_FILE" <<'PY'
import sys
path = sys.argv[1]
chunk = bytes((i * 37 + 13) & 0xFF for i in range(65536))
with open(path, "wb") as f:
    for _ in range(320):
        f.write(chunk)
PY

SRC_SIZE=$(stat -c %s "$SRC_FILE")
SRC_SHA256=$(sha256sum "$SRC_FILE" | awk '{print $1}')

if [ "$SRC_SIZE" -ne 20971520 ]; then
    echo "Error: expected 20971520 bytes, got $SRC_SIZE" >&2
    exit 1
fi

OS_NAME=$(grep '^PRETTY_NAME=' /etc/os-release | cut -d= -f2- | tr -d '"' || echo "Linux")
KERNEL=$(uname -sr)
CPU_MODEL=$(lscpu | awk -F: '/Model name/ {gsub(/^[ \t]+/, "", $2); print $2; exit}')
CPU_CORES=$(nproc)
MEM_TOTAL=$(free -h | awk '/^Mem:/ {print $2}')
FS_TYPE=$(df -T "$WORK_DIR" | awk 'NR==2 {print $2}')
GCC_VER=$(gcc --version | head -n 1)
RUN_DATE=$(date "+%Y-%m-%d %H:%M:%S %Z")

echo "label,method,buf_bytes,run,real_s,user_s,sys_s,verified" > "$CSV_OUT"

# 10 konfigurasyon: Yontem A (1B), Yontem B (128B..64KiB), Yontem C (fgetc/fputc), Yontem D (128B..64KiB)
CONFIGS=(
    "read/write - 1 B|A|1|A_1B"
    "read/write - 128 B|B|128|B_128B"
    "read/write - 1 KiB|B|1024|B_1KiB"
    "read/write - 8 KiB|B|8192|B_8KiB"
    "read/write - 64 KiB|B|65536|B_64KiB"
    "fgetc/fputc - 1 B|C|1|C_char"
    "fread/fwrite - 128 B|D|128|D_128B"
    "fread/fwrite - 1 KiB|D|1024|D_1KiB"
    "fread/fwrite - 8 KiB|D|8192|D_8KiB"
    "fread/fwrite - 64 KiB|D|65536|D_64KiB"
)

echo "Running E4 benchmark (10 configurations x 3 runs on 20 MiB file)..."
echo "(Method A takes ~30-90 seconds total across 3 runs; please wait.)"

for entry in "${CONFIGS[@]}"; do
    IFS='|' read -r label method buf_bytes tag <<< "$entry"

    for run in 1 2 3; do
        target="$WORK_DIR/target_${tag}_run${run}.bin"
        rm -f "$target"

        if [ "$method" = "A" ] || [ "$method" = "C" ]; then
            /usr/bin/time -f "%e %U %S" -o "$TIME_FILE" \
                "$CLI" mycat_bench -m "$method" "$SRC_FILE" "$target"
        else
            /usr/bin/time -f "%e %U %S" -o "$TIME_FILE" \
                "$CLI" mycat_bench -m "$method" -b "$buf_bytes" "$SRC_FILE" "$target"
        fi

        read -r real_s user_s sys_s < "$TIME_FILE"

        dst_size=$(stat -c %s "$target")
        if [ "$dst_size" -eq "$SRC_SIZE" ] && cmp -s "$SRC_FILE" "$target"; then
            verified="PASS"
        else
            verified="FAIL"
            echo "ERROR: Verification failed for $label (Run $run)" >&2
            exit 1
        fi

        rm -f "$target"
        printf '  %-22s Run %d: real=%ss  user=%ss  sys=%ss  [%s]\n' \
            "$label" "$run" "$real_s" "$user_s" "$sys_s" "$verified"
        printf '%s,%s,%s,%d,%s,%s,%s,%s\n' \
            "$label" "$method" "$buf_bytes" "$run" "$real_s" "$user_s" "$sys_s" "$verified" >> "$CSV_OUT"
    done
done

python3 - "$CSV_OUT" "$TXT_OUT" "$RUN_DATE" "$OS_NAME" "$KERNEL" "$CPU_MODEL" "$CPU_CORES" "$MEM_TOTAL" "$FS_TYPE" "$GCC_VER" "$SRC_SIZE" "$SRC_SHA256" <<'PY'
import csv
import sys
from collections import OrderedDict

(csv_path, txt_path, run_date, os_name, kernel, cpu_model,
 cpu_cores, mem_total, fs_type, gcc_ver, src_size, src_sha) = sys.argv[1:]

rows = OrderedDict()
with open(csv_path, newline="", encoding="utf-8") as f:
    for r in csv.DictReader(f):
        lbl = r["label"]
        rows.setdefault(lbl, []).append(r)

lines = [
    "E4 - I/O Buffering Copy Benchmark Results",
    f"Date: {run_date}",
    f"OS: {os_name}",
    f"Kernel: {kernel}",
    f"CPU: {cpu_model} ({cpu_cores} logical CPUs)",
    f"Memory: {mem_total}",
    f"Test file system: {fs_type} (/tmp)",
    f"Compiler: {gcc_ver}",
    "Compiler flags: -Wall -Wextra -Wpedantic -std=c11",
    f"Source file size: {src_size} bytes (20 MiB)",
    f"Source SHA-256: {src_sha}",
    "Measurement command: /usr/bin/time -f \"%e %U %S\" ./file_ops_cli mycat_bench -m <method> [-b <bytes>] <src> <dst>",
    "Measurement scope: Covers file open, full 20 MiB copy, stdio buffer flush (fflush), and file close (close/fclose); excludes post-run verification (stat + cmp -s).",
    "",
    "Table 1: Real Time (s) per Run and Mean",
    f"{'Method / Buffer':<24} {'Run 1':>8} {'Run 2':>8} {'Run 3':>8} {'Mean':>8} {'Verify':>8}",
    "-" * 70,
]

for lbl, items in rows.items():
    reals = [float(x["real_s"]) for x in items]
    mean_r = sum(reals) / len(reals)
    ver = "PASS" if all(x["verified"] == "PASS" for x in items) else "FAIL"
    lines.append(
        f"{lbl:<24} {reals[0]:8.3f} {reals[1]:8.3f} {reals[2]:8.3f} {mean_r:8.3f} {ver:>8}"
    )

lines += [
    "",
    "Table 2: Mean Real, User, and System Time (s)",
    f"{'Method / Buffer':<24} {'Mean Real':>10} {'Mean User':>10} {'Mean Sys':>10}",
    "-" * 58,
]

for lbl, items in rows.items():
    mean_r = sum(float(x["real_s"]) for x in items) / len(items)
    mean_u = sum(float(x["user_s"]) for x in items) / len(items)
    mean_s = sum(float(x["sys_s"]) for x in items) / len(items)
    lines.append(f"{lbl:<24} {mean_r:10.3f} {mean_u:10.3f} {mean_s:10.3f}")

with open(txt_path, "w", encoding="utf-8", newline="\n") as out:
    out.write("\n".join(lines) + "\n")

print("\nSaved summary to:", txt_path)
print("Saved raw CSV to:", csv_path)
PY