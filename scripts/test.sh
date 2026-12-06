#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

for tool in python3 node "${CC:-cc}" "${CXX:-c++}"; do
  command -v "$tool" >/dev/null 2>&1 || { echo "Missing required tool: $tool" >&2; exit 1; }
done

work="$(mktemp -d "${TMPDIR:-/tmp}/sloop-test.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
python3 scripts/check_firmware.py
node tests/ui_test.js "$work"
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -c source/sloop3/app/edproto.c -o "$work/edproto.o"
"${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra tests/protocol_test.cpp "$work/edproto.o" -o "$work/protocol_test"

"$work/protocol_test"
"$work/protocol_test" "$work/sample-test.fsmp"
"$work/protocol_test" "$work/kit-test.fsmp"
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra tests/bt_reliability_test.c -o "$work/bt_reliability"
"$work/bt_reliability"
"${CC:-cc}" -std=c11 -O2 tests/bt_remembered_test.c -o "$work/bt_remembered"
"$work/bt_remembered"
echo "PASS: all firmware integrity and host-side smoke tests"
