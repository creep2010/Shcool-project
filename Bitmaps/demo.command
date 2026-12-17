#!/bin/bash
set -eu
cd "$(dirname "$0")"
mkdir -p build
c++ -std=c++23 -Wall -Wextra main.cpp Bitmap.cpp -o build/bitmap
./build/bitmap corners examples/corners.bmp
