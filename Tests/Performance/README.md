# Isolated 0.3.1 CPU and timing trial

Run `bash Tests/Performance/run.sh` from the repo with GCC, NumPy, SciPy and git history. This uses the serial test adapter. All transformations are confined to temporary benchmark sources. No change to the shipping processor.

Each costs file records a row per model (0–10 in parameter order, 11 Varispeed, 12 full DMM, 13 short DMM at 5 ms with 4 ms separation). Each pair of columns gives median thread nanoseconds per stereo frame and the RMS residual in dB relative to baseline, floored at -300 dB. Columns are cumulative.

1. Current processor
2. Filter coefficients calculated per chunk
3. Conditional delay buffer wrap instead of modulo
4. Shared input conversion and delay writes across identical SPX taps, with independent read positions
5. Double precision subtraction of fractional delay from the write index

The first three optimisations together saved a median 27% over rows 0–11 using the median timing of three runs. Every measured output sample matched for these changes. At 48 kHz the timing correction changed the digital and Varispeed outputs at -76.48 to -98.43 dB. With a 21 ms delay swept by 4 ms at 0.39 Hz over the 48 kHz ring, float index subtraction lost up to 0.001953125 samples. Double subtraction preserves the supplied float delay in that test. This is a numerical comparison and does not establish a better hardware match.

Single stereo stage, 128-frame blocks, 48 kHz, two-tone followed by seeded 80 Hz–6 kHz filtered noise. Each variant sees identical samples in rotating order. Instrumented Linux timings exclude the GUI, host and JUCE. Before adoption test automation, model switching, stereo differences, Dual operation, other sample rates and native Windows builds.
