# OpenOTT

OpenOTT is a C++17 / JUCE 9 reconstruction of the **Xfer Records OTT (v1.37)** multiband upward/downward compressor, built from reverse-engineering `OTT.vst3` (`x86_64`) and extracting its embedded PNG sprites and font assets.

It targets **VST3** and **Standalone** on Windows using Visual Studio 2026 and JUCE 9.0.6.

---

## Architecture & DSP Features

- **20 APVTS / VST3 Parameters (`Source/OTTParameters.h`)**: Full normalized parameter layout with exact `OTT.vst3` display formatting, editable string parsing, XML state serialization, and native host bypass reporting (`getBypassParameter()`).
- **Dual-Topology 3-Band Stereo Crossover (`Source/CrossoverFilters.h`)** at `88.3 Hz` and `2500.0 Hz`:
  - **Default (`Clean XOV = OFF`)**: 16 Cytomic trapezoidal State Variable Filters (`CytomicSvf`, Butterworth $Q = 1/\sqrt{2}$).
  - **Clean XOV (`Clean XOV = ON`)**: Double-precision 4th-order Linkwitz-Riley IIR filter pairs (`LinkwitzRiley4Pair`) recomputed for the active sample rate on `prepareToPlay`.
- **Upward / Downward Multiband Dynamics (`Source/BandCompressor.h`)**:
  - `10 ms` RMS squared detector (`1e-25` floor) per band.
  - Per-band attack/release envelope coefficients scaled by `Time` (`47.8 / 22.4 / 13.5` attack multipliers; `282 / 282 / 132` release multipliers).
  - Simultaneous upward expansion (capped at `+36 dB`) and downward compression (clamped at `-40 dB` / `0.01` linear gain).
  - `2`-sample per-band stereo lookahead (`setLatencySamples(2)`).
  - One-pole smoothers (`coeff = 44100 / (sr * 300 + 44100)`) on `Depth`, `In Gain`, and `Out Gain`.
  - Pre-drive (`1 + 0.52 * depth`) and post-depth band makeup scaling (`1 + 2.273047 * depth` for Low/High, `1 + 0.927525 * depth` for Mid).

---

## UI & Controls

The UI replicates the `620x880` panel layout using extracted binary assets (`background.png`, `knob_base.png`, `knob_ring.png`, `RobotoCondensed-Bold.ttf`) and continuous scaling from `50%` (`310x440`) to `200%` (`1240x1760`).

| Control | Interaction |
|---|---|
| **Main Knobs** (`Depth`, `Time`, `In Gain`, `Out Gain`, `Upward`, `Downward`) | Vertical drag to adjust; `Ctrl+left-click` resets to default (double-click does nothing) |
| **Value Readouts** (inside dark capsules) | Click to type exact numeric values (e.g. `85`, `250`, `-6.0`, `-48`) |
| **Band Gain Knobs** (`H`, `M`, `L` screen knobs) | Vertical drag to trim per-band gain; `Ctrl+left-click` resets to `0.0 dB` (double-click does nothing) |
| **Band Meters** (`OTTVUMeter`) | Drag horizontally to shift band threshold (double-click does nothing) |
| **Band Upward / Downward Bypass** | `Ctrl+left-click` the left (warm taupe) upward zone or right (green) downward zone |
| **Magnifier Corner (`0, 0, 64, 64`)** | Left-click to open the native menu with Zoom presets (`50%`–`200%`) and `Clean XOV` toggle |
| **Bottom-Right Grip** | Drag to smoothly scale the window (renders the background with an Arial `"Scale to: XX.X% (WxH)"` overlay) |
| **Banner / Xfer Logo** | Click banner text to cycle `VERSION 1.37` / `WWW.XFERRECORDS.COM`; `Shift+Click` banner to reset zoom to `50%`; click logo to open `https://www.xferrecords.com/` |

UI zoom scale is saved to `%APPDATA%\OpenOTT\OTTPrefs.json` (`"Default Zoom"`), keeping any existing commercial Xfer `OTTPrefs.json` untouched.

---

## Parameters Reference

| Index | Parameter ID | Name | Default | Display Range / Unit |
|---:|---|---|---:|---|
| 0 | `depth` | Depth | `1.0` | `0`–`100` `%` |
| 1 | `time` | Time | `0.5` | `0`–`1000` `%` |
| 2 | `in_gain` | In Gain | `0.5` | `-48` to `19.1` `dB` |
| 3 | `out_gain` | Out Gain | `0.5` | `-48` to `19.1` `dB` |
| 4 | `clean_xov` | Clean XOV | `0.0` | `OFF` / `ON` |
| 5 | `thresh_l` | Thresh L | `0.5` | `0`–`200` `%` |
| 6 | `thresh_m` | Thresh M | `0.5` | `0`–`200` `%` |
| 7 | `thresh_h` | Thresh H | `0.5` | `0`–`200` `%` |
| 8 | `gain_l` | Gain L | `0.5` | `-inf` to `+6.0` `dB` |
| 9 | `gain_m` | Gain M | `0.5` | `-inf` to `+6.0` `dB` |
| 10 | `gain_h` | Gain H | `0.5` | `-inf` to `+6.0` `dB` |
| 11 | `byp_upwd_l` | Byp Upwd L | `0.0` | `--` / `BYPASS` |
| 12 | `byp_upwd_m` | Byp Upwd M | `0.0` | `--` / `BYPASS` |
| 13 | `byp_upwd_h` | Byp Upwd H | `0.0` | `--` / `BYPASS` |
| 14 | `byp_dnwd_l` | Byp Dnwd L | `0.0` | `--` / `BYPASS` |
| 15 | `byp_dnwd_m` | Byp Dnwd M | `0.0` | `--` / `BYPASS` |
| 16 | `byp_dnwd_h` | Byp Dnwd H | `0.0` | `--` / `BYPASS` |
| 17 | `upwd_strgth` | Upwd Strgth | `0.5` | `0`–`200` `%` |
| 18 | `dnwd_strgth` | Dnwd Strgth | `0.5` | `0`–`200` `%` |
| 19 | `bypass` | Bypass | `0.0` | `--` / `BYPASS` |

---

## Project Layout

```text
OpenOTT/
├── OpenOTT.jucer                # Projucer configuration (VST3 + Standalone, VS2026)
├── Assets/                      # Extracted PNG sprites & RobotoCondensed-Bold.ttf
├── JuceLibraryCode/             # Generated JUCE headers & BinaryData resources
├── Builds/VisualStudio2026/     # Generated Visual Studio 2026 solution & projects
└── Source/
    ├── OTTParameters.h          # 20-parameter layout, conversions, string formatting/parsing
    ├── CrossoverFilters.h       # Cytomic SVF & Linkwitz-Riley 4th-order crossovers
    ├── BandCompressor.h         # RMS detector, upward/downward dynamics, 2-sample lookahead, smoothers
    ├── OTTControls.h            # Custom knobs, editable readouts, band VU meters, resize handle
    ├── PrefsManager.h           # %APPDATA%/OpenOTT/OTTPrefs.json persistence
    ├── PluginProcessor.h/.cpp   # JUCE AudioProcessor wrapper & APVTS state
    └── PluginEditor.h/.cpp      # Scaled editor layout, timer meter updates, menus, hotspots
```

---

## Building on Windows

### Prerequisites
- **Visual Studio 2026** (MSVC v18 / `MSBuild.exe`)
- **JUCE 9.0.6** (`OpenOTT.jucer` references `../../CPP/JUCE-9.0.6/modules` relative to `Builds/VisualStudio2026`)

### 1. (Optional) Regenerate VS2026 Project Files via Projucer
If you modify `OpenOTT.jucer` or add source/asset files:

```powershell
& "C:\Users\Abhinav\Desktop\Coding\CPP\JUCE-9.0.6\Projucer.exe" --resave "OpenOTT.jucer"
```

### 2. Build Debug or Release (`x64`)

```powershell
# Release build (VST3 + Standalone)
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild.exe" "Builds\VisualStudio2026\OpenOTT.sln" /p:Configuration=Release /p:Platform=x64 /m /nologo

# Debug build (VST3 + Standalone)
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild.exe" "Builds\VisualStudio2026\OpenOTT.sln" /p:Configuration=Debug /p:Platform=x64 /m /nologo
```

### Build Outputs
- **Release VST3**: `Builds\VisualStudio2026\x64\Release\VST3\OpenOTT.vst3`
- **Release Standalone**: `Builds\VisualStudio2026\x64\Release\Standalone Plugin\OpenOTT.exe`
- **Debug VST3**: `Builds\VisualStudio2026\x64\Debug\VST3\OpenOTT.vst3`
- **Debug Standalone**: `Builds\VisualStudio2026\x64\Debug\Standalone Plugin\OpenOTT.exe`

---

## Asset & Trademark Notice

This repository is a clean-room software reconstruction built for research and educational purposes. `RobotoCondensed-Bold.ttf` is licensed under the Apache License 2.0. The extracted panel/knob image assets and OTT/Xfer branding remain the intellectual property of **Xfer Records** (`OTT.vst3` itself is excluded via `.gitignore`).
