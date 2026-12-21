#!/usr/bin/env bash

set -u
set -o pipefail

# Test dosyalarinin bulundugu dizini belirliyorum.
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

overall_status=0

# Mini-shell modulunun otomatik testlerini calistiriyorum.
echo "========================================"
bash "$SCRIPT_DIR/test_shell.sh" || overall_status=1
echo "========================================"
bash "$SCRIPT_DIR/test_dir_manager.sh" || overall_status=1
echo "========================================"
bash "$SCRIPT_DIR/test_file_ops.sh" || overall_status=1
echo "========================================"

if [ "$overall_status" -ne 0 ]; then
    echo "OVERALL TEST SUITE: FAIL"
    exit 1
fi

echo "OVERALL TEST SUITE: PASS"
exit 0
