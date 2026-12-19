#!/usr/bin/env bash

# Test dosyalarinin bulundugu dizini belirliyorum.
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

# Mini-shell modulunun otomatik testlerini calistiriyorum.
bash "$SCRIPT_DIR/test_shell.sh"