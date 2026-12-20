#!/bin/sh
# Builds the desktop test program and prints only errors. Goes to build/desktop, or to AX8_BUILD if tools/local.sh sets it.
cd "$(dirname "$0")/.." || exit 1
[ -f tools/local.sh ] && . tools/local.sh
B=${AX8_BUILD:-build/desktop}/host; mkdir -p "$B"
cmake -S host -B "$B" -DCMAKE_BUILD_TYPE=Release > "$B.cfg.log" 2>&1 || { tail -20 "$B.cfg.log"; exit 1; }
cmake --build "$B" --config Release > "$B.log" 2>&1; R=$?
grep -E "error" "$B.log" | sed 's/ \[[^]]*\]$//' | sort -u | head -${1:-40}; exit $R
