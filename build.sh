#!/bin/sh
# Runs the tests, then builds GpsTools.asi. Needs g++ and zig (pip install ziglang; set ZIG="python -m ziglang").
set -e
cd "$(dirname "$0")"; mkdir -p build
g++ -std=c++17 -O2 -o build/test_router test/test_router.cpp && ./build/test_router
python3 test/test_trip_report.py
${ZIG:-zig} c++ -target x86_64-windows-gnu -std=c++17 -O2 -Wall -fno-exceptions -fno-rtti -shared -s -o build/GpsTools.asi src/plugin.cpp -luser32 -lgdi32
