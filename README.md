# AQ VST3 Suite

Five independent effects for Windows x64, Linux x86-64 and universal macOS. Download only the effects you need.

AQ FET and AQ Bus now include [interactive compression curves](effects/README.md#reading-the-compressor-graph). Drag the graph to adjust threshold or Shift-drag to set knee width.

| Plugin | Windows | Linux | macOS |
| --- | --- | --- | --- |
| **AQ Echo** · Tempo delay | [x64](https://github.com/drunkez/vst3-plugins/releases/latest/download/AQ-Echo-windows-x64.zip) | [x86-64](https://github.com/drunkez/vst3-plugins/releases/latest/download/AQ-Echo-linux-x86_64.zip) | [Universal](https://github.com/drunkez/vst3-plugins/releases/latest/download/AQ-Echo-macos-universal.zip) |
| **AQ FET** · Fast compressor / limiter | [x64](https://github.com/drunkez/vst3-plugins/releases/latest/download/AQ-FET-windows-x64.zip) | [x86-64](https://github.com/drunkez/vst3-plugins/releases/latest/download/AQ-FET-linux-x86_64.zip) | [Universal](https://github.com/drunkez/vst3-plugins/releases/latest/download/AQ-FET-macos-universal.zip) |
| **AQ Bus** · Mix bus compressor | [x64](https://github.com/drunkez/vst3-plugins/releases/latest/download/AQ-Bus-windows-x64.zip) | [x86-64](https://github.com/drunkez/vst3-plugins/releases/latest/download/AQ-Bus-linux-x86_64.zip) | [Universal](https://github.com/drunkez/vst3-plugins/releases/latest/download/AQ-Bus-macos-universal.zip) |
| **AQ Space** · Hybrid reverb | [x64](https://github.com/drunkez/vst3-plugins/releases/latest/download/AQ-Space-windows-x64.zip) | [x86-64](https://github.com/drunkez/vst3-plugins/releases/latest/download/AQ-Space-linux-x86_64.zip) | [Universal](https://github.com/drunkez/vst3-plugins/releases/latest/download/AQ-Space-macos-universal.zip) |
| **Dynamic AQ** · Six-band dynamic EQ | [x64](https://github.com/drunkez/vst3-plugins/releases/latest/download/Dynamic-AQ-windows-x64.zip) | [x86-64](https://github.com/drunkez/vst3-plugins/releases/latest/download/Dynamic-AQ-linux-x86_64.zip) | [Universal](https://github.com/drunkez/vst3-plugins/releases/latest/download/Dynamic-AQ-macos-universal.zip) |

[Installation](INSTALL.md) · [Effects guide](effects/README.md) · [All releases](https://github.com/drunkez/vst3-plugins/releases) · [SHA-256 checksums](https://github.com/drunkez/vst3-plugins/releases/latest/download/SHA256SUMS.txt)

Mac bundles support Intel and Apple Silicon and are not notarized. The plugins use original designs. They do not import Waves presets.

## Build from source

Use CMake 3.22+, Git and a native C++20 toolchain. Configuration fetches [JUCE 8.0.12](https://github.com/juce-framework/JUCE/releases/tag/8.0.12). For an offline build add `-DJUCE_SOURCE_DIR=/absolute/path/to/JUCE` to the configure command. Check JUCE's license before distributing a build.

Choose one configure command for your platform.

**Windows** with Visual Studio 2022 and Desktop development with C++

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
```

**macOS** with Xcode command line tools

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
```

**Linux** on Ubuntu 24.04

```sh
sudo apt install build-essential cmake git pkg-config libasound2-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

Build and run the engine tests on any platform.

```sh
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
```

The [GitHub Actions workflow](.github/workflows/build.yml) automates Windows, Linux and universal Mac builds (macOS 26 runner) and packages the bundles. It runs on pushes, pull requests and manual dispatch. To publish a release, update the project version in CMakeLists.txt and push the matching tag, such as `v2.1.2`. After all 15 builds pass, the workflow publishes the ZIPs and checksums and verifies the public downloads. The workflow does not provide developer signing or notarization.

## Install

Copy each complete .vst3 bundle from `build/<target>_artefacts/Release/VST3/` to a VST3 directory, then rescan in the DAW.

| Platform | Location |
| --- | --- |
| Windows | `C:\Program Files\Common Files\VST3\` |
| macOS | `~/Library/Audio/Plug-Ins/VST3/` |
| Linux | `~/.vst3/` |

**Version 1 sessions** use a different VST3 class ID and automation IDs. Keep the original bundle if older sessions depend on it. On Linux, place version 2 in a subdirectory such as `~/.vst3/AQ2/` to avoid overwriting the original. The root Makefile builds only the original adapter with X11 and Cairo. Run `make check` for its tests.

## Dynamic AQ guide

The default signal path is flat. To reduce a harsh resonance, drag a node to its frequency and leave Gain at 0 dB. Set Range to −6 dB, press Listen to hear the detector, then turn Listen off and lower Threshold until the movement meter responds. Shorten Attack to catch faster peaks. Lengthen Release for a smoother recovery.

- Drag nodes horizontally for frequency and vertically for gain. Scroll over a node to adjust Q. Right-click a node to enable or disable it. The numbered tabs select overlapping nodes.
- Drag controls vertically or use the wheel. Right-click a control to reset it. Click switches to cycle choices.
- Gain sets the static EQ. Range limits additional attenuation or boost. The detector smooths power with separate attack and release times. Each dB above threshold adds up to one dB of movement in the direction of Range.
- Split uses a band-pass detector centered at the band's frequency and Q, including for shelves. Wide uses the full key signal. Internal uses the unprocessed input. External uses the DAW's auxiliary sidechain input and is silent without routing.
- Stereo links the detector across both channels. Mid affects the sum and Side affects the difference. Use Stereo on mono tracks. Listen replaces the mix with the selected detector. Click the same band's Listen button again to exit.
- HP and LP provide 6, 12, 18 and 24 dB/octave slopes. Mix blends dry and processed audio before output trim. Bypass returns the input unchanged.
- The white line sums the active filter responses before Mix and trim. With mixed channel modes it is an overview of the bands. The RTA shows a 2048-point FFT of the output mono sum. The lower meter shows the selected band's dynamic gain.

## Verification

The shared engine tests cover mono and stereo in-place processing, absent and active sidechain, boost, cut, dry mix and bypass at 44.1, 48 and 96 kHz. To configure only these tests, add `-DAQ_BUILD_PLUGIN=OFF` to the CMake configure command. The engine uses 32-bit floating-point audio with double-precision filter state.

The original Linux adapter passed the Ardour scanner and offscreen editor tests. The preview uses its Cairo renderer. The JUCE builds passed the automated engine tests on all three platforms. Live DAW behavior remains unverified. For a host check, insert the plugin, automate a band, route an external key, test Listen and bypass, then save and reopen the project to confirm recall.
