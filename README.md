# OCARINA GALAXIES by Hazel Bandz

Our own Ocarina Instrument — VST3 + Standalone (JUCE C++), infinitely beyond a
single-sound 2013 DLL. Original synthesis only: no samples, no multisampling,
no SFZ, no copied presets/themes/branding. Anime / adventure / JRPG sounds are
original style-inspired recipes.

## What's inside

- `Source/PluginProcessor.h/.cpp` — physical-model-style engine:
  - Ocarina (Helmholtz vessel flute): pure sine + filtered triangle fundamental,
    octave-up oscillator 5–10%, gentle saturation for clay/wood body,
    pink-noise breath layer through a bandpass near the note frequency with a
    faster chiff attack, breath-driven pitch drift (dip at attack, settle into
    tune), delayed vibrato 5–6 Hz / 10–20 cents with volume swell, monophonic
    legato portamento 30–60 ms, EQ cut below 200 Hz + bell cut 2.5–4 kHz,
    hall reverb 2.5–4 s with pre-delay and lowpassed tail, chorus, ping-pong delay.
  - Saxophones: reed model — sawtooth + resonant lowpass + breath noise +
    growl/subtone (soprano/alto/tenor/baritone, breathy/jazz/smooth R&B/gospel/anime).
  - Layered ocarina: piccolo / strings / choir / pad / harp-bells / sax underneath.
  - Pitch bend, mod wheel (vibrato), sustain pedal, state save/recall.
- `Source/PluginEditor.h/.cpp` — galaxy chrome/blue-red UI, Nexus 2 browser
  (categories with counts left, presets with hearts right, search, prev/next,
  Random, Endless # Go), 13 controls (Breath, Vibrato, Scoop, Flutter, Tone,
  Air, Glide, Reverb, Chorus, Delay, Octave, Saturation, Volume), playable
  keyboard with push animations, star toggle + Options (5 animation styles:
  Starfield Flow, Water Ripple, Nebula Drift, Galaxy Spiral, Aurora Waves;
  synth/animation quality Low–Ultra). Animations OFF and quality LOW by default.
- `Source/OcarinaPresets.h` — 840 hand presets (720 ocarina + 120 saxophones),
  10 categories, all names unique, plus endless seeded generator:
  32 × 24 × 16 × 12 × 10 × 16 × 8 × 12 × 6 = 13,589,544,960 sounds.
  Same number always = same sound.
- `CMakeLists.txt` + `.github/workflows/build.yml` — push to GitHub, Windows
  VST3 + Standalone build automatically as artifacts.

## Preset counts (exact)

Traditional 120, Flutter 160, Anime 40, Adventure 40, JRPG Fantasy 40,
Cinematic 80, Motherland R&B 80, Beyond 80, Layered 80 = 720 ocarina.
Saxophones 120. Total 840 hand presets + 13,589,544,960 generated.

## Update your GitHub build

1. Unzip. Copy `Source/` into your repo (add/replace), `CMakeLists.txt` at repo
   root, `.github/workflows/build.yml` in place.
2. Push. GitHub Actions builds Windows Release x64.
3. Download the `OCARINA-GALAXIES-Windows` artifact:
   `OCARINA GALAXIES.vst3` + standalone `.exe`.
4. Install the `.vst3` to `C:\Program Files\Common Files\VST3\`, rescan in
   FL Studio. Nothing plays until you play keys.

## Honest limits

Preset header compile-tested (840/840 unique, generator deterministic).
Full JUCE compile runs on GitHub Actions — if it throws an error, send the log
and that exact line gets fixed. Sound/beauty is verified by your ear in the DAW.

## Windows 7 & 8 compatibility

This build targets Windows 7 and 8 (and runs on 10/11):

- **JUCE 7.0.12 pinned** in `CMakeLists.txt` — JUCE 8 dropped Windows 7
  support, so do not bump the JUCE version if Win7/8 must keep working.
- **Windows 7 API level**: `_WIN32_WINNT=0x0601`, `WINVER=0x0601`,
  `NTDDI_VERSION=0x06010000` defined for every target.
- **Static MSVC runtime (`/MT`)**: no VC++ Redistributable install needed
  on the Windows 7/8 machine.
- **x64 and Win32 builds**: GitHub Actions builds both; download the
  artifact matching your FL Studio (64-bit FL = `OCARINA-GALAXIES-Windows-x64`,
  32-bit FL = `OCARINA-GALAXIES-Windows-Win32`).
- **Toolset note**: GitHub's runners no longer provide the `v141_xp`
  toolset (VS 2017 / windows-2019 are retired), so the workflow uses
  windows-2022 + the target settings above. For a true `v141_xp` build,
  build locally with Visual Studio 2017 with the v141_xp toolset:
  `cmake -B build -G "Visual Studio 15 2017" -A x64 -T v141_xp`

### Install on Windows 7/8 + FL Studio 11

1. Download the artifact for your FL Studio bitness and unzip it.
2. Copy `OCARINA GALAXIES.vst3` to `C:\Program Files\Common Files\VST3\`
   (64-bit) or `C:\Program Files (x86)\Common Files\VST3\` (32-bit).
   If the `VST3` folder does not exist, create it.
3. In FL Studio 11: Options > File settings (or Manage plugins in newer
   builds), make sure the VST3 folder above is in the search paths, then
   rescan / refresh the plugin list and add OCARINA GALAXIES to a channel.
4. No extra runtime install is needed (static /MT). Nothing plays until
   you play keys.

### Honest limit

GitHub runners cannot test on actual Windows 7/8 anymore — compatibility
is by target settings (JUCE 7 + Win7 API level + static runtime), not by
a real Win7 test run. The final proof is loading it on your Windows 7/8
machine in FL Studio 11; if it fails to load, send the exact error and
that gets fixed.
