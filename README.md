# Analog Chorus Collection 0.2.0

JUCE 8.0.10, C++17, VST3 and standalone. The product name, plugin code and original parameter positions are unchanged.

## Varispeed Ensemble

Select Varispeed Ensemble at the top of the model menu. The starting point is a wide, double-tracked clean guitar inspired by the user's Images and Words reference. These are original settings. No session settings or isolated guitar tracks were available for matching.

| Control | Starting value | Action |
| --- | ---: | --- |
| Split | 4.5 cents | Runs the two virtual takes at opposite speed offsets, giving 9 cents total separation. |
| Drift | 1.2 cents | Adds slow independent movement. Set to zero for steady detuning. |
| Drift rate | 0.19 Hz | Sets the first transport rate. The second runs at 81.7% of that speed. |
| Tri blend | 0% | Crossfades the two takes into three shorter, phase-offset voices. Try 25–35% for a more modulated clean sound. Split only affects the takes. |
| Width | 80% | Pans the wet voices. The mono path uses the centre weights. |
| Mix | 50% | Blends with the undelayed guitar. Try 30–40% for a clearer attack. |
| Output | 0 dB | Output trim after the blend. |

For a steady double, start with Drift and Tri blend at zero. For moving arpeggios raise Drift to 1–2 cents. For a rack-like chorus try Tri blend at 100% with Drift at 4 cents and Rate at 0.35 Hz.

The stereo pair uses two overlapping fractional read heads per side with complementary raised-cosine gains. This keeps delays bounded for live use. It can colour sustained notes when the heads crossfade. Both sides use the input performance, so playing differences between separate takes are absent. The dry signal has no added latency.

## Collection

The eleven existing models remain available. CE-2, Deluxe Memory Man, Dimension, Tri-Chorus, MidiVerb II, SPX90, SPX990, Juno-60, BF-2, Deluxe Electric Mistress and Polychorus are topology-inspired approximations. Hardware measurements would be needed for exact calibration.

- Duplicate flanger and digital mode slots are hidden in the editor. Hosts retain the old mode indices. Quality and Tone remain reserved for old sessions.
- The Studio bank uses its own automation switch. Automating Model selects among the eleven collection entries when Studio bank is off.
- Width and sweep controls appear only where they affect processing. Rate on the collection is a model-dependent control value. The Studio rate is in Hz.
- Dimension uses unequal tap weights to prevent full-width stereo collapsing to identical channels. Digital jitter runs continuously across LFO wraps. These changes can affect the sound of older sessions.
- Switching delay architectures discards stale feedback and stored packets. Switch between takes to avoid cutting off the previous effect.

## Build

Run the existing Windows VST3 workflow or configure with CMake 3.22+ and a C++17 toolchain. CMake fetches the pinned JUCE release.
