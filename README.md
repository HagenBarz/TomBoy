# TomBoy

![TomBoy User Interface](docs/screenshot.png)

---

Hybrid Tom-Tom Synthesizer audio plugin (`VST3`, `LV2`, `AU`, `Standalone`) featuring a 4-tom kit architecture (`High`, `Mid`, `Low`, `Floor`) with 5 stereo outputs, expressive drumhead pitch-tension & stick-strike dynamics, per-hit humanization, switchable polyphonic chromatic playback, and an external XML preset browser.

## Features

- **4-Tom Hybrid Synthesis Engine (`High`, `Mid`, `Low`, `Floor`)**:
  - Velocity-sensitive pitch-swept analog body oscillator (`TUNE`, `SWEEP`, `DECAY`) with non-linear drumhead tension pitch-drop (`vel²`) and organic membrane settle
  - Circular-membrane Bessel overtones & attack FM shell resonance (`SHELL`)
  - Dual-layer stick/mallet strike transient (`SNAP`) combining a woody stick-on-head knock and bright mylar slap, plus a filtered Simmons/909-style air/noise burst (`NOISE`)
  - Wide ~36 dB acoustic percussion dynamic range across velocity
  - Individual equal-power stereo panning (`PAN`) and output level (`LEVEL`) per tom
  - 8-voice polyphonic voice pool for clean, click-free rolls and fills
- **Multi-Output Stereo Routing (5 Stereo Buses / 10 Channels)**:
  - Per-tom output selector (`Main`, `Out 1`, `Out 2`, `Out 3`, `Out 4`) right inside each tom header
  - `Main` routes through the Master FX bus; direct stereo outputs `Out 1–4` preserve stereo panning with dedicated DC blocking & safety limiting and bypass Master FX for individual DAW channel processing
  - Output routing persists with your DAW session and stays intact when switching presets
- **Kit & Chromatic Modes**:
  - **Kit Mode** with General MIDI 6-tom compatibility mapped onto 4 voices (`High`: `D2 / 50`, `Mid`: `B1 / 47` + higher pitched `C2 / 48`, `Low`: `A1 / 45`, `Floor`: `F1 / 41` + higher pitched `G1 / 43`)
  - **Chromatic Mode** to play the selected tom voice polyphonically across the entire MIDI keyboard at concert pitch
- **Master Processing Bus & Humanize**:
  - Dual-envelope transient shaper (`PUNCH`), asymmetric analog saturation (`DRIVE`), per-hit organic variation (`HUMANIZE` across micro-pitch, stick tone, shell ring, decay, and level), master `OUTPUT` gain, transparent soft limiter, and stereo peak meter
- **Minimalist Scalable UI & External XML Presets**:
  - Proportionally scalable vector UI (`75%–200%`, locked aspect ratio)
  - Clickable velocity-sensitive audition pads with subtle per-tom MIDI indicator LEDs
  - On-demand parameter value readouts on hover/drag (with double-click reset) and styled hover tooltips
  - 12 categorized factory XML presets (`Analog & Vintage`, `Acoustic & Tribal`, `Electronic & Heavy`) plus user preset saving under the platform application data folder (`Haba the Jut/TomBoy/Presets/`)

## Formats

- VST3 (Linux, macOS, Windows)
- LV2 (Linux, macOS, Windows)
- AU (macOS)
- Standalone (Linux, macOS, Windows)

## Downloads & Installation

Prebuilt binaries for **Linux (`x86_64`)**, **macOS (Universal `arm64` + `x86_64`, macOS 11+)**, and **Windows (`x86_64`)** are available on the [Releases](https://github.com/HagenBarz/TomBoy/releases) page as `.zip` archives with matching `.sha256` checksum files.

### Linux (`x86_64`)

```bash
unzip TomBoy-v0.9.0-linux-x86_64.zip
cd TomBoy-v0.9.0-linux-x86_64
./install.sh
```

Supports `--vst3-only`, `--lv2-only`, `--uninstall`, and `sudo ./install.sh --system`.

Manual plugin folders:
- **VST3:** `~/.vst3/Haba the Jut/`
- **LV2:** `~/.lv2/`
- **Standalone:** `~/.local/bin/TomBoy`

### macOS (Universal `arm64` + `x86_64`)

```bash
unzip TomBoy-v0.9.0-macos-universal.zip
cd TomBoy-v0.9.0-macos-universal
./install.sh
```

Release builds are ad-hoc signed (not Apple-notarized); `./install.sh` automatically clears `com.apple.quarantine`. Use `./install.sh --uninstall` to remove.

Manual plugin folders:
- **VST3:** `~/Library/Audio/Plug-Ins/VST3/Haba the Jut/`
- **AU:** `~/Library/Audio/Plug-Ins/Components/`
- **LV2:** `~/Library/Audio/Plug-Ins/LV2/`
- **Standalone:** `/Applications/TomBoy.app`

### Windows (`x86_64`)

Extract `TomBoy-v0.9.0-windows-x86_64.zip` and right-click `install.bat` → **Run as administrator** (use `uninstall.bat` to remove).

Manual plugin folders:
- **VST3:** `C:\Program Files\Common Files\VST3\Haba the Jut\`
- **LV2:** `C:\Program Files\Common Files\LV2\`
- **Standalone:** `Standalone\TomBoy.exe`

### Verifying Checksums

```bash
# Linux
sha256sum -c TomBoy-v0.9.0-linux-x86_64.sha256

# macOS
shasum -a 256 -c TomBoy-v0.9.0-macos-universal.sha256
```

```powershell
# Windows (PowerShell)
Get-FileHash .\TomBoy-v0.9.0-windows-x86_64.zip -Algorithm SHA256
Get-Content .\TomBoy-v0.9.0-windows-x86_64.sha256
```

## Building from Source

### CMake (Recommended, Cross-Platform)

Requirements:

- CMake 3.22+
- A C++17 compiler (GCC/Clang on Linux, Xcode/Clang on macOS, MSVC on Windows)
- JUCE 9 (fetched automatically via CMake `FetchContent`, or pass a local checkout via `-DJUCE_DIR=/path/to/JUCE`)

Configure and build (Release):

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

The built plugins are written to `build/TomBoy_artefacts/Release/`. To automatically copy plugins to your plugin directories after building (including VST3 into `.../VST3/Haba the Jut/`), add `-DPLUGIN_COPY_AFTER_BUILD=ON`.

---

## Credits & Third-Party Libraries

- **[JUCE Framework](https://juce.com/) ([GitHub](https://github.com/juce-framework/JUCE))**  
  Cross-platform C++ audio plugin and GUI framework by Raw Material Software Limited.  
  *License: GNU General Public License v3.0 (GPL-3.0) / JUCE Commercial License.*

- **[Steinberg VST3 Interface](https://www.steinberg.net/)**  
  VST is a registered trademark of Steinberg Media Technologies GmbH.

---

## License

Because this project uses the open-source edition of the **JUCE** framework, it is distributed under the **[GNU General Public License v3.0 (GPL-3.0)](LICENSE)**.

---

## Author

**Hagen Barz** – [hagenbarz.de](https://hagenbarz.de)
