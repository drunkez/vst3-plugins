# Installing Dynamic AQ from GitHub Actions

Open [Native VST3 builds](https://github.com/drunkez/vst3-plugins/actions/workflows/build.yml) while signed in to GitHub. Choose a successful run on main. In Artifacts, download the build for your platform and extract the archive and the ZIP inside it.

Copy the entire Dynamic AQ.vst3 bundle to the directory for your platform.

| Platform | Directory |
| --- | --- |
| Windows x64 | `C:\\Program Files\\Common Files\\VST3\\` |
| macOS Intel or Apple Silicon | `~/Library/Audio/Plug-Ins/VST3/` |
| Linux x86-64 | `~/.vst3/` |

Rescan VST3 plugins in your DAW. Keep the original Linux version installed separately for older sessions. macOS builds are not notarized.
