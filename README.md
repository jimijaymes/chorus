# Analog Chorus Collection 0.2.2

JUCE 8.0.10, C++17, VST3 and standalone. The product name, plugin code and original parameter positions are unchanged.

## Varispeed Ensemble

Three taps read the same recorded input. All three are delayed. The centre is fixed at 20 ms and the two outside taps start at 18 and 22 ms. The bank reports the centre latency to the host. Select the bank before playback so the host can refresh compensation.

- Speed +/- sets opposing playback offsets. At 0.15% the early side advances 1.5 ms per second and the late side falls back by the same amount. At zero, the taps hold their positions.
- Random Depth defaults to zero. Turn it up to vary each speed smoothly and independently by up to 65% of its offset.
- Sides blends the centre tap with the outer pair. Width controls the pair's panning. At full width and full Sides the left output is the fast tap and the right output is the slow tap.
- Continuous travel trial. Each outer tap stays on its own side of the centre. Its read speed changes smoothly between faster and slower near the two limits, passing through unison. There is no splice, extra head or signal crossfade. At 0.15% and zero random depth the taps change direction about every ten seconds. These are alternating pitch shifts, not fixed stereo detuning.

This is an original live approximation inspired by the user's Images and Words reference. Session settings are unverified. This version replaces the experimental 0.2.0 studio controls. It preserves the original 0.1.2 parameter positions.

## Collection

The eleven existing models remain available. CE-2, Deluxe Memory Man, Dimension, Tri-Chorus, MidiVerb II, SPX90, SPX990, Juno-60, BF-2, Deluxe Electric Mistress and Polychorus are topology-inspired approximations. Hardware measurements would be needed for exact calibration.

- Duplicate flanger and digital mode slots are hidden in the editor. Hosts retain the old mode indices. Quality and Tone remain reserved for old sessions.
- The Studio bank uses its own automation switch. Automating Model selects among the eleven collection entries when Studio bank is off.
- Width and sweep controls appear only where they affect processing. Rate on the collection is a model-dependent control value. Studio speed is in percent.
- Dimension uses unequal tap weights to prevent full-width stereo collapsing to identical channels. Digital jitter runs continuously across LFO wraps. These changes can affect the sound of older sessions.
- Switching delay architectures discards stale feedback and stored packets. Switch between takes to avoid cutting off the previous effect.

## DSP changes in 0.2.1

Clocked lines account for the interpolation period and use adjacent input packets for charge carryover. BBD expansion follows the returning audio. The Memory Man path avoids a second saturator at zero feedback. Tri-Chorus has individual voice bandwidths and centred mono weights. MidiVerb samples at interpolated converter edges. The symphonic banks use different delay distributions and the later bank has independent rate ratios. BF-2 sweeps stay within clock limits. BF-2 and Polychorus regeneration now follows the signed parameter, so old settings can sound different. Mistress retains positive Color and manual Filter Matrix operation.

## Build

Run the existing Windows VST3 workflow or configure with CMake 3.22+ and a C++17 toolchain. CMake fetches the pinned JUCE release.
