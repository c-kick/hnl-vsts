#!/usr/bin/env bash
# Works out dsp/ConcertTrim.hpp of HNL Piano from the recordings of its Concert Grand.
set -euo pipefail
cd "$(dirname "$0")/../../plugins/hnl-piano"
OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
g++ -std=gnu++17 -O3 -ffast-math -Wall -Wextra -Wno-unused-function -o "$OUT/fit" ../../tools/concert-fit/fit.cpp ConcertData.cpp -lpthread
"$OUT/fit" > "$OUT/ConcertTrim.hpp"
cp "$OUT/ConcertTrim.hpp" dsp/ConcertTrim.hpp
