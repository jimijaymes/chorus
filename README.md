# Analog Chorus Collection 0.2.3

JUCE 8.0.10, C++17, VST3 and standalone. The product name, plugin code and original parameter positions are unchanged.

## Varispeed Ensemble

Three taps start at 6 ms. The centre is fixed. One random control signal moves both outside taps by the same amount in opposite directions. For displacement D ≥ 0 the delays are 6 − D, 6 and 6 + D ms. No undelayed signal or pitch shifter is mixed in. The host receives the centre delay rounded to the nearest sample. Select the bank before playback so the host can refresh compensation.

| Control | Default | Behaviour |
| --- | ---: | --- |
| Varispeed | 0% | Manual motor slowdown creates a steady spread. Moving it bends pitch while the delay changes. |
| Random Rate | 0.25 Hz | Nominal rate for smoothly interpolated random speed targets. |
| Depth | 0.35 ms | Random excursion at neutral manual speed. The left range is 5.65–6 ms and the right range is 6–6.35 ms. |
| Width | 80% | Pans the pair. Use 100% for isolated left and right taps. |
| Mix | 50% | Blends the delayed centre with the outside taps. |
| Output | 0 dB | Final gain. |

A virtual tape transport integrates distance between record and playback heads with a 72 ms motor time constant. Its changing transit time drives the late tap. The early tap mirrors it around the centre. Manual speed adds spread to the random movement. When motion stops pitch returns to normal. No periodic splice or delay reset is needed.

An original studio doubling effect inspired by the user's Images and Words reference. No album session settings are claimed. Studio controls replace earlier experimental controls. Original 0.1.2 parameter positions are preserved.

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
