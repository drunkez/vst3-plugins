# AQ effects guide

All four effects accept mono or stereo input. Double-click a dial to restore its default. Drag vertically for larger changes or type into the value field. Use the host parameter list to automate controls. The output meter displays peak dBFS and changes colour above 0 dBFS. Leave headroom for makeup gain and feedback. These are original designs with independent DSP and graphics. They do not load Waves presets or model specific hardware units.

## AQ Echo

For a dotted eighth delay, select **1/8 D**, set Feedback around 35%, and leave Routing on Ping Pong. For a send, turn Mix to 100%. T means triplet and D means dotted. Clock follows the host tempo with a 120 BPM fallback. The free time and synced delay are capped at four seconds. Tap twice to switch to free time. Moving the time control changes pitch as the delay line catches up.

Stereo keeps independent repeats on each channel. Ping Pong sums the input to mono and alternates repeats between channels. Reverse R flips the right wet channel's polarity. It can cancel in mono. The filters, colour and drive are inside the feedback loop. Lo-Fi reduces time and amplitude resolution. Feedback above 100% can sustain repeats, so turn down the output before experimenting.

## Reading the compressor graph

AQ FET and AQ Bus show the **compression stage**. X is detector input in dBFS after input trim and key filtering. Y is the corresponding level after gain reduction, before makeup, saturation, mix and output trim. The dashed diagonal represents unity. The coloured curve shows steady-state compression, the vertical line marks the threshold and the shaded area spans the knee. The white dot uses peak-held detector and gain reduction readings, so it can move away from the curve during attack and release.

Drag horizontally on the graph to move the threshold. Shift-drag right or up to soften the knee, or drag the Knee readout directly. Zero width gives a hard knee. FET defaults to 3 dB. All mode adds 9 dB of knee and lowers the effective threshold by 6 dB, preserving the original 12 dB knee. The graph displays these effective values.

## AQ FET

Start at 4:1 with Attack 3, Release 5, and raise Input until GR peaks at 3–6 dB. Higher timing values make the circuit faster. Attack spans approximately 800 to 20 microseconds and Release spans 1.1 seconds to 50 milliseconds. Match the bypassed level with Output. All selects a stronger curve with extra saturation. Blue adds asymmetry and more drive than Black. Comp Off leaves input, output and colour active. Bypass skips the entire effect.

## AQ Bus

Try 2:1, 30 ms Attack and Auto Release on a stereo mix. Lower Threshold until the loudest sections show 1–2 dB of reduction. Increase Key HP if the kick triggers too much compression. This filter changes only the internal detector. Auto blends a fast release with a slower envelope for sustained passages. Fade Out and In ramp the mixed output over the selected time. Both compressors use a variable stereo link, with 100% applying the stronger detector signal to both channels.

## AQ Space

For a vocal send, try Decay 2.4 s, Pre-delay 40 ms, Duck 6 dB and Mix 100%. Early / Tail crossfades short reflection taps into an eight-line modulated feedback network. Size changes path length, Diffusion changes scattering, and Damping uses a low-pass filter in each feedback path. Duck attenuates the wet signal while the source plays. Width above 100% emphasizes the stereo difference. Large changes in Size or Pre-delay can bend pitch.

## Verification

The standalone DSP tests use impulses, sustained inputs and automation stress at 44.1, 48 and 96 kHz. They cover clock timing, alternating repeats, compressor link and release, fade, pre-delay, stereo decay and finite output. Live host recall, GUI interaction and listening comparisons with commercial plugins require separate evaluation.
