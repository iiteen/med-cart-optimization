#!/bin/bash
# Builds the program and runs it on a JSON input file.
# Usage: bash scripts/run_medicine_cart.sh [input.json] (default: examples/medicine_cart_input.json)
# The report is shown here and also saved in medicine_cart_output.txt, replaced on every run.

DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$DIR/.." && pwd)"
SRC="$ROOT/src/medicine_cart.cpp"
OUTPUT="$ROOT/medicine_cart_output.txt"
BIN="$ROOT/build/medicine_cart"

set -o pipefail
mkdir -p "$ROOT/build" || exit $?
if [ "$#" -gt 0 ]; then
	case "$1" in
		/*) INPUT="$1" ;;
		*) INPUT="$ROOT/$1" ;;
	esac
else
	INPUT="$ROOT/examples/medicine_cart_input.json"
fi

{
	if [ ! -x "$BIN" ] || [ "$SRC" -nt "$BIN" ]; then
		g++ -std=c++17 -O2 -o "$BIN" "$SRC" || exit 1
	fi
	"$BIN" "$INPUT"
} 2>&1 | tee "$OUTPUT"
status=${PIPESTATUS[0]}
echo "Saved in $OUTPUT"
exit "$status"
