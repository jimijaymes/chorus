#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
mkdir "$d/old"
cp -r Source "$d/"
cp Tests/Serial/{core.py,mock.h} Tests/Performance/{variants.py,bench.cpp,results.py} "$d/"
for f in PluginProcessor.cpp PluginProcessor.h; do
    git show e875f7bd2c6a3d9114d484b6716ef8621eb73825:Source/"$f" > "$d/old/$f"
done
cd "$d"
python3 core.py
python3 variants.py
python3 - <<'PY'
import numpy as np
from scipy.signal import butter,sosfilt
t=np.arange(61440)/48000
x=sosfilt(butter(4,[80,6000],fs=48000,btype='bandpass',output='sos'),np.random.default_rng(7476).normal(size=t.size))
x*=.14/x.std()
x[:12000]=.2*np.sin(2*np.pi*t[:12000]*220)+.055*np.sin(2*np.pi*t[:12000]*2033)
x.astype('f').tofile('input')
PY
g++ -std=c++17 -O3 bench.cpp -o bench
for f in costs costs2 costs3;do ./bench <input > "$f";done
python3 results.py
