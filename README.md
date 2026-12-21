# Ultimate Chorus Collection 0.4.0

The rack editor replaces the earlier Analog Chorus Collection interface. Browse models with the arrows or model display. In Dual mode select A or B to edit the corresponding stage. Its first delay tap appears at the right with current left and right times in milliseconds. The teal solid trace is left, dashed amber is right. The display covers about 1.28 seconds on a shared automatic scale. It shows delay targets from the modulation engine, including the simulated BBD clock limits. Varispeed shows the width-weighted moving heads. The display waits for the audio callback and holds when processing stops.

The DSP calculates fixed filter coefficients once per processing chunk, wraps delay indices with comparisons and shares the SPX input converter and delay history between taps within each channel. Each tap retains its own read position and output filters. In a standalone Linux DSP harness, the median reduction in thread time across 12 models was 25% compared with 0.3.1 (48 kHz stereo, 128 frames, three runs, two tones and filtered noise). The CPU comparison includes collecting the display samples but excludes drawing and the DAW. Outputs matched sample for sample in these renders. Single/Dual and model switching were also compared at 44.1, 48 and 96 kHz.

## DMM Stereo Separation

Separation sets the offset per side from 0 to 4 ms in 0.01 ms steps. At a 22 ms delay with separation set to 4 ms, the left base is 18 ms and the right base is 26 ms. The normal modulation then runs around each base. Both DMM engines support it in either slot. Mono retains the centre time. Zero is the default, including for older sessions.

At very short settings the advanced side can run its simulated BBD faster to reach the requested time. This can increase CPU use. The minimum short-line base is 1 ms.

## Single and Dual

Single runs A alone and is the default for previous sessions. Dual feeds A's complete stereo output into B. Use the two model buttons to select the stage you want to edit. Each stage has its own controls, mix, level, feedback and audio history. Returning to Single keeps B's settings and clears its old delay audio before the next use.

**Modulation Sync** defaults to Off. Each stage then uses its original rate, including fixed-rate programs. With sync On, A sets the modulation tempo. B still generates its own waveform with its own depth, stereo routing, delay parameters and audio clock. B's rate setting is retained and resumes when sync is switched off. This is internal sync between stages, independent of DAW tempo.

B Phase Offset advances the second modulation cycle by 0–360 degrees. Try 90 degrees for a quarter-cycle lead or 180 for half a cycle. The offset is independent of stereo phase. Matching ensembles follow corresponding voices. Different models follow A's first modulation voice and retain B's tap spacing and phase pattern. Static filter modes remain static.

**LFO Swap** inverts B's modulation after phase offset and stereo routing. For opposing sweeps, select the same model and settings in both slots, enable sync, set the phase offset to 0° and select Invert B. Swap works with sync off as well. It preserves the audio polarity and left/right routing. Unlike a 180° phase shift it also inverts even harmonics of complex LFO shapes. Switching polarity takes approximately 10 ms. Static filters have no sweep to invert.

Varispeed Ensemble uses nonperiodic random motion and runs independently in either slot. Sync controls are hidden for these pairs. Each active Varispeed stage contributes its own 6 ms centre delay to host compensation. Choose the routing before starting playback.

Run `bash Tests/Serial/run.sh` in a checkout with 0.2.4 history, Python 3 and a C++17 compiler. The harness extracts the processor DSP into a small buffer and parameter adapter. It tests Single against 0.2.4, all independent serial pairs, periodic sync and rate restoration, channel isolation, LFO Swap, offset and block boundaries. The editor, host automation and preset loading require a separate JUCE build.


JUCE 8.0.10, C++17, VST3 and standalone. The plugin code, bundle ID and original parameter positions are unchanged. The VST3 name has changed. Avoid installing two versions with the same plugin ID together.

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

## 0.2.4 listening trial

- Continuous controls on all eleven collection models ramp to their targets over 10 ms. Discrete mode changes remain immediate. Varispeed is unchanged.
- Electric Mistress applies treble emphasis to the incoming guitar before adding the feedback return, so Color no longer boosts treble on every pass.
- MidiVerb interpolates successive converter samples with a one-tick timing correction. Dimension weights its two voices equally on a mono bus.
- Polychorus Invert Right remains a polarity effect. With identical input channels the wet component cancels in mono. Use In Phase for mono compatibility.

Compared with 0.2.3 in a standalone DSP harness at 44.1, 48 and 96 kHz. The test used 11 models and four control combinations per rate, including repeats of models with fewer modes. The median absolute sample step at abrupt mix changes fell from 0.1563 to 0.0280. With maximum Mistress Color, the worst RMS level during the final 250 ms of a two-second test fell from −4.6 to −114 dBFS after a 250 ms two-tone burst. At 48 kHz, a 5 kHz MidiVerb input produced 11.3 dB less energy relative to the main tone in the 18–19 kHz image band. These are synthetic tests. Hardware matching and DAW listening remain unverified.

## DSP changes in 0.2.1

Clocked lines account for the interpolation period and use adjacent input packets for charge carryover. BBD expansion follows the returning audio. The Memory Man path avoids a second saturator at zero feedback. Tri-Chorus has individual voice bandwidths and centred mono weights. MidiVerb samples at interpolated converter edges. The symphonic banks use different delay distributions and the later bank has independent rate ratios. BF-2 sweeps stay within clock limits. BF-2 and Polychorus regeneration now follows the signed parameter, so old settings can sound different. Mistress retains positive Color and manual Filter Matrix operation.

## Build

Run the existing Windows VST3 workflow or configure with CMake 3.22+ and a C++17 toolchain. CMake fetches the pinned JUCE release.
