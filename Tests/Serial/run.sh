#!/usr/bin/env bash
# Standalone DSP regression against the final single-stage implementation.
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
mkdir "$d/old"
cp -r Source "$d/"
cp Tests/Serial/{core.py,tests.cpp,mock.h} "$d/"
for file in PluginProcessor.cpp PluginProcessor.h; do
    git show e875f7bd2c6a3d9114d484b6716ef8621eb73825:Source/"$file" > "$d/old/$file"
done
cd "$d"
python3 core.py
"${CXX:-c++}" -std=c++17 -O2 tests.cpp -o serial_test
./serial_test
