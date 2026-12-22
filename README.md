# Septima

**A free, open source algorithmic reverb for stereo and surround**, as VST3 and CLAP.

Septima's controls follow those of the Bricasti M7, and its presets were matched to measurements of the hardware. It is not affiliated with or endorsed by Bricasti Design.

**Status:** heading for 0.9.0. There are no installers yet, and it has only been built and tested on Linux so far.

## What it does

- **One set of rules per algorithm.** The knob values alone make the sound. The 221 presets store nothing hidden, so any setting between them is as real as the presets are.
- **Three algorithms:** V1, V2 with a tail that keeps moving, and NonLin for gated sounds. Switch between them at any time.
- **A dense, smooth tail** from 64 delay lines for every stereo pair, with a ten-octave decay filter on each line.
- **Movement without wobble.** The lines change how they mix, not how long they are, so the pitch stays put.
- **Surround up to 9.1.6**, with a separate reverb for every speaker pair.
- **Five-band EQ, ducker with sidechain, and compressor** on the reverb.
- Ten colour schemes, and A / B comparison.

## Build

You need Linux on x86-64 with AVX2, CMake 3.22 or later, and GCC 12 or Clang.

    git clone --recursive https://github.com/chmaha/septima
    cd septima
    cmake -S . -B build-plugin -DSEPTIMA_BUILD_PLUGIN=ON -DCMAKE_BUILD_TYPE=Release
    cmake --build build-plugin --parallel

The plugins are then in `build-plugin/Septima_artefacts/Release`. Copy `VST3/Septima.vst3` to `~/.vst3` and `CLAP/Septima.clap` to `~/.clap`.

If you cloned without `--recursive`, run `git submodule update --init --recursive` first. CMake applies `patches/clap-juce-extensions-surround.patch` to the CLAP library for you.

| Command | Purpose |
|---|---|
| `build-plugin/enginetest` | Tests the reverb engine and its CPU use |
| `build-plugin/SeptimaTest_artefacts/Release/SeptimaTest` | Tests the processor, presets, effects and surround |
| `build-plugin/SeptimaHostCheck_artefacts/Release/SeptimaHostCheck <file.vst3>` | Loads the VST3 as a host would |
| `build-plugin/clapcheck <file.clap>` | Loads the CLAP as a host would |

## Credits and licence

Septima is by chmaha. It is free software under the GNU General Public License, version 3 ([LICENSE](LICENSE)). Some preset values come from [Miracle7](https://github.com/pschopen/Miracle7) by Philip Schopen, also GPL-3.

It is built with [JUCE](https://juce.com) and [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions), and uses the Outfit typeface. [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) lists their licences. VST is a registered trademark of Steinberg Media Technologies GmbH. Bricasti and M7 are names belonging to Bricasti Design, used here only to describe what Septima's controls follow.

Claude generated some of this code.
