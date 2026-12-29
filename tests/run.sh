#!/usr/bin/env bash
# Build, then run every test group in parallel private audio servers. Args: ctest -R filter.
cd "$(dirname "$0")/.." || exit 1
ninja -C build 2>&1 | grep -E 'error|warning:|FAILED|undefined' | sort -u | head -30
[[ ${PIPESTATUS[0]} -eq 0 ]] || exit 1
ctest --test-dir build -j16 --output-on-failure ${1:+-R "$1"} 2>&1 | grep -E '^FAIL|^     log|^   Loc|engine died|Error|tests passed|\*\*\*|QFATAL' | sort -u
exit "${PIPESTATUS[0]}"
