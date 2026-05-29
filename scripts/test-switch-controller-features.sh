#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
out="${TMPDIR:-/tmp}/moonlight-switch-controller-features-test"
g++ -std=c++20 \
  -Iapp/src \
  -Iextern/moonlight-common-c/src \
  -Iextern/borealis/library/include \
  tests/switch_controller_features_test.cpp \
  -o "$out"
"$out"
