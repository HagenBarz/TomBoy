# TomBoy

![TomBoy User Interface](docs/screenshot.png)

---

Hybrid Tom-Tom Synthesizer audio plugin (`VST3`, `LV2`, `AU`, `Standalone`) featuring a 4-tom kit architecture (`High`, `Mid`, `Low`, `Floor`) with 5 stereo outputs, physically inspired drumhead pitch-tension & stick-strike dynamics, per-hit humanization, switchable polyphonic chromatic playback, and an external XML preset browser.

## Sound Engine

Each of the four tom voices (`High`, `Mid`, `Low`, `Floor`) runs an 8-voice polyphonic hybrid drum synthesizer designed to cover everything from classic analog drum machines (`808`, `909`, `Simmons SDS-V`) to expressive, acoustic-style tom kits:

- **Membrane Body & Velocity-Coupled Pitch Tension (`TUNE`, `SWEEP`, `DECAY`)**
  - A phase-locked fundamental oscillator with subtle second-harmonic warmth delivers consistent low-end punch.
  - **Non-linear drumhead physics (`vel²`)**: Just like a real stretched drumhead, impact pitch behavior scales dynamically with strike force. Soft ghost notes start close to the resting fundamental with a tight drop, while hard hits raise the starting pitch significantly, slightly lengthen pitch relaxation, and introduce a slower secondary membrane tension glide as the head settles back to pitch.
- **Circular-Membrane & Shell Overtones (`SHELL`)**
  - Synthesizes inharmonic circular-membrane Bessel mode ratios (`1.594×` and `2.136×`) combined with velocity-responsive attack FM — smoothly transitioning from clean analog sine toms to resonant wooden drum shells and metallic industrial tones.
- **Dual-Layer Stick / Mallet Strike & Head Air (`SNAP`, `NOISE`)**
  - Models the stick impact in two layers: a damped low-mid **woody knock** (`360–1350 Hz`) for physical mallet weight and a dual-bandpass **mylar skin slap / stick-tip crack** (`850 Hz – 7.2 kHz`) that opens up dramatically on hard hits.
  - Micro-attack separation (~`0.9 ms` body bloom behind the immediate stick impact) lets the attack transient sit cleanly in front of the fundamental.
  - A separate filtered noise burst (`NOISE`) adds Simmons-style air rush and 909 membrane snap.
- **True Percussion Dynamic Range (~36 dB)**
  - Amplitude follows a wide `vel^2.15` percussion curve without an artificial loudness floor, paired with velocity-linked filter brightness, overtone excitation, stick crack, pitch tension, and subtle decay scaling — from delicate ghost taps to full-force accents.
- **Per-Hit Humanization (`HUMANIZE`)**
  - Independently varies each hit across micro-pitch (up to ±16 cents, staying strictly in tune even in Chromatic Mode), stick impact tone and filter cutoffs, shell overtone balance, decay/sweep, overtone phases (while keeping fundamental phase locked), and micro-level (±0.5 dB) to prevent machine-gunning on fast rolls and fills.

## Routing, MIDI & Master Bus

- **5 Stereo Outputs (10 Channels)**:
  - Each tom header provides a dedicated output selector (`Main`, `Out 1`, `Out 2`, `Out 3`, `Out 4`).
  - `Main` sums through the stereo **Master Bus** (`PUNCH` dual-envelope transient shaper, `DRIVE` asymmetric analog saturation with auto-gain compensation, 20 Hz DC blocker, `OUTPUT` gain, soft limiter, and stereo peak meter).
  - Direct stereo outputs (`Out 1–4`) preserve each tom's stereo `PAN` with dedicated DC blocking and safety limiting while bypassing Master FX for individual DAW channel processing. Output routing is saved with your DAW project and remains intact when switching presets.
- **Kit & Chromatic Modes**:
  - **Kit Mode** supports General MIDI 6-tom playback mapped cleanly onto 4 columns: `High` (`D2 / 50`), `Mid` (`B1 / 47` + automatically higher-pitched `C2 / 48` Hi-Mid variant), `Low` (`A1 / 45`), and `Floor` (`F1 / 41` + automatically higher-pitched `G1 / 43` High-Floor variant) with matching panning and output routing.
  - **Chromatic Mode** plays the selected tom voice polyphonically across the entire MIDI keyboard at concert pitch.
- **UI & External XML Presets**:
  - Proportionally scalable vector UI (`75%–200%`, locked aspect ratio) with clickable velocity-sensitive audition pads, subtle per-tom MIDI indicator LEDs, on-demand hover/drag value readouts (double-click to reset), and dark studio hover tooltips.
  - 12 categorized factory XML presets (`Analog & Vintage`, `Acoustic & Tribal`, `Electronic & Heavy`) plus user preset saving under the platform application data folder (`Haba the Jut/TomBoy/Presets/`).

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
