#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# MONO measured: the lows mono, the highs open, no click, 0.3's projects (tests/mono_test.c), under UBSan.
#   tests/run_mono_test.sh
set -e
cd "$(dirname "$0")/.."
mkdir -p build/mono
cc -O1 -g -Wall -Wno-unused-function -Wno-unused-parameter -DDINGHY_HOST -DAPP_VER="\"${APP_VER:-dev}\"" \
   -fsanitize=signed-integer-overflow,shift-exponent,bounds -fno-sanitize-recover=all \
   -Ifirmware/src -Ifirmware/gen -o build/mono/mono_test tests/mono_test.c -lm
build/mono/mono_test
