#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

for tool in python3 node "${CC:-cc}" "${CXX:-c++}"; do
  command -v "$tool" >/dev/null 2>&1 || { echo "Missing required tool: $tool" >&2; exit 1; }
done

work="$(mktemp -d "${TMPDIR:-/tmp}/sloop-test.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
python3 scripts/check_firmware.py
for path in msc phone; do
  "${CC:-cc}" -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all \
    "source/sloop3/tests/${path}_test.c" -o "$work/$path"
  ASAN_OPTIONS=detect_leaks=0 "$work/$path"
done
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
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror tests/usb_bt_coexist_test.c -o "$work/usb_bt_coexist"
"$work/usb_bt_coexist"
# R3 shares the fm1-base USB host driver. Exercise its real code against
# the SIE model, including the USB-audio device configuration and restoration.
bsp="source/fm1-base/bsp"
for mode in host host-audio host-name host-s3-session device loader; do
  flags=()
  case "$mode" in
    host-audio) flags=(-DTEST_UAC=1) ;;
    host-name) flags=(-DFELUCCA_USB_HOST_NAME=1) ;;
    host-s3-session) flags=(-DS3_TEST_SESSION=1) ;;
    device) flags=(-DTEST_HOST=0) ;;
    loader) flags=(-DFELUCCA_LOADER=1) ;;
  esac
  echo "USB SIE model: $mode"
  "${CC:-cc}" -std=c11 -O1 -Wall -Wextra -Werror \
    -Wno-unused-function -Wno-unused-variable -Wno-missing-field-initializers \
    -I"$bsp/chip" -I"$bsp/tests/stub" "${flags[@]}" \
    "$bsp/tests/usb_host_test.c" -o "$work/usb-$mode"
  "$work/usb-$mode"
done
echo "PASS: all firmware integrity and host-side smoke tests (including USB SIE model)"
