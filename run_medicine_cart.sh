#!/bin/bash
# Builds medicine_cart.cpp (only when it changed) and runs it on a JSON input file.
# Usage: ./run_medicine_cart.sh [input.json]    (default: medicine_cart_input.json next to this script)
# The report is shown here and also saved in medicine_cart_output.txt, replaced on every run.

DIR="$(cd "$(dirname "$0")" && pwd)"
SRC="$DIR/medicine_cart.cpp"
INPUT="${1:-$DIR/medicine_cart_input.json}"
OUTPUT="$DIR/medicine_cart_output.txt"
BIN="${TMPDIR:-/tmp}/medicine_cart_run"

set -o pipefail
{
	if [ "$SRC" -nt "$BIN" ]; then
		g++ -std=c++17 -O2 -o "$BIN" "$SRC" || exit 1
	fi
	"$BIN" "$INPUT"
} 2>&1 | tee "$OUTPUT"
status=${PIPESTATUS[0]}
echo "Saved in $OUTPUT"
exit "$status"
