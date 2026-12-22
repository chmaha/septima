# Septima

**A free, open source algorithmic reverb for stereo and surround, where the knobs are the whole sound.**

[Website](https://chmaha.github.io/septima/) · [Manual (PDF)](https://chmaha.github.io/septima/Septima-Manual.pdf) · [Releases](https://github.com/chmaha/septima/releases) · [Report a problem](https://github.com/chmaha/septima/issues)

[![The Septima window: a large Reverb time dial with four knobs on each side](docs/img/midnight.webp)](https://chmaha.github.io/septima/)

Septima's controls follow those of the Bricasti M7, and its 221 presets were matched to measurements of the hardware. It is not affiliated with or endorsed by Bricasti Design.

**[Download the latest release](https://github.com/chmaha/septima/releases/latest)** for Linux, Windows or macOS, or [build it yourself](#build).

## What it does

- **Nothing hidden in the presets.** Each one is a set of knob positions. One set of rules per algorithm makes the sound, so any setting between two presets is as real as the presets are.
- **Three algorithms:** V1 with a steady tail, V2 with a tail that keeps moving, and NonLin for gated sounds.
- **A dense, smooth tail** from 64 delay lines for every stereo pair, with a ten-octave decay filter on each line.
- **Movement without wobble.** The lines change how they mix, not how long they are, so held notes stay in tune.
- **Surround up to 9.1.6**, with a separate reverb for every speaker pair.
- **Ducker with sidechain, compressor and EQ**, in that order, on the reverb. The dry sound is left alone.
- **Ten colour schemes**, a resizable window and A / B comparison.

## Systems

| System | Formats | Needs |
|---|---|---|
| Linux | VST3, CLAP | x86-64 processor with AVX2 |
| Windows | VST3, CLAP | 64-bit Windows, processor with AVX2 |
| macOS | VST3, CLAP, Audio Unit | Apple silicon or Intel, macOS 10.15 or later |

## Build

You need CMake 3.22 or later and a C++20 compiler: GCC 12 or Clang on Linux, Visual Studio 2022 with its Clang tools on Windows, or Apple's Command Line Tools on macOS (`xcode-select --install`). The full Xcode app should not be needed, though our own Mac builds use it.

    git clone --recursive https://github.com/chmaha/septima
    cd septima
    cmake -S . -B build-plugin -DSEPTIMA_BUILD_PLUGIN=ON -DCMAKE_BUILD_TYPE=Release
    cmake --build build-plugin --config Release --parallel

On Windows, add `-T ClangCL` to the first `cmake` command. If you cloned without `--recursive`, run `git submodule update --init --recursive` first.

The plugins are then in `build-plugin/Septima_artefacts/Release`. On Linux, copy `VST3/Septima.vst3` to `~/.vst3` and `CLAP/Septima.clap` to `~/.clap`. On macOS, copy them to `VST3` and `CLAP` in `~/Library/Audio/Plug-Ins`, and `AU/Septima.component` to `Components` there. The [build workflow](.github/workflows/release.yml) lists the Linux packages you need and the exact settings used on each system.

<details>
<summary>Tests and documentation</summary>

| Command, on Linux | Purpose |
|---|---|
| `build-plugin/enginetest` | Tests the reverb engine and its processor use |
| `build-plugin/SeptimaTest_artefacts/Release/SeptimaTest` | Tests the processor, presets, effects and surround |
| `build-plugin/SeptimaHostCheck_artefacts/Release/SeptimaHostCheck <file.vst3>` | Loads the VST3 as a host would |
| `build-plugin/clapcheck <file.clap>` | Loads the CLAP as a host would |
| `build-plugin/SeptimaPictures_artefacts/Release/SeptimaPictures <folder>` | Draws the window for the website and manual |
| `tools/manual.sh` | Builds the PDF manual with WeasyPrint |

</details>

## Credits and licence

Septima is by chmaha. It is free software under the GNU General Public License, version 3 ([LICENSE](LICENSE)). Some preset values come from [Miracle7](https://github.com/pschopen/Miracle7) by Philip Schopen, also GPL-3.

The reverb rests on published research, listed in [docs/SOURCES.md](docs/SOURCES.md).

It is built with [JUCE](https://juce.com) and [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions), and uses the Outfit typeface. [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) lists their licences. VST is a registered trademark of Steinberg Media Technologies GmbH. Bricasti and M7 are names belonging to Bricasti Design, used here only to describe what Septima's controls follow.

Claude generated some of this code.
