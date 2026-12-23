#!/bin/sh
set -eu
cd "$(dirname "$0")"
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
${CXX:-c++} -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror test.cpp -o "$build/test"
${CXX:-c++} -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror main.cpp -o "$build/sensor-stream"
"$build/test"
"$build/sensor-stream" --demo > "$build/output"
diff -u expected-demo.txt "$build/output"
"$build/sensor-stream" --drop-oldest --demo > "$build/oldest-output"
diff -u expected-demo-drop-oldest.txt "$build/oldest-output"
printf '0,18000,4\n1,19000,5\n2,20000,6\n' | "$build/sensor-stream" 1 2 > "$build/input-output"
grep -q '^2,20000,6$' "$build/input-output"
grep -q '^records=3 malformed=0 stale=0 missing=0 overflow=1 emitted=2$' "$build/input-output"
printf '0,18000,4\n1,19000,5\n2,20000,6\n' | "$build/sensor-stream" --drop-oldest 1 2 > "$build/oldest-input-output"
grep -q '^1,19000,5$' "$build/oldest-input-output"
if grep -q '^0,18000,4$' "$build/oldest-input-output"; then exit 1; fi
grep -q '^records=3 malformed=0 stale=0 missing=0 overflow=1 emitted=2$' "$build/oldest-input-output"
result=0
"$build/sensor-stream" 0 2 >/dev/null 2>&1 || result=$?
test "$result" -eq 2
python3 test_fault_matrix.py "$build/sensor-stream"
echo "Parser, ring, sequence and CLI checks passed."
