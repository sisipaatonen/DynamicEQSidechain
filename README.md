# Dynamic EQ Sidechain

A **dynamic EQ with a sidechain input** for macOS — builds as an Audio Unit, VST3, and
Standalone app (JUCE).

The original idea: drop it on your **vocal track** and feed the **instrumental into its
sidechain**. It then dynamically EQs against the sidechain signal so the vocal sits better
in the mix — adjust the bands to taste. (It works fine as a general sidechain-driven
dynamic EQ on anything else, too.)

Under the hood it's a multi-band dynamic EQ with an FFT sidechain analyzer, per-band
envelope followers, and a real-time spectrum display.

---

## ⚠️ Shared as-is — bring your own coding assistant

I built this on my own Mac and have had trouble getting it to build and run on *other*
machines. The full source is here. The easiest path: clone the repo and point your own
coding assistant (Claude Code, Cursor, Copilot, etc.) at it — ask it to get the plugin
building on your setup. It can read the CMake config and adapt whatever your environment
needs. The steps below are a **starting point**.

> Note: the CMake project currently names the plugin **"Sofa"**, so that's how it shows up
> in your DAW's plugin list. Rename it in `CMakeLists.txt` if you like.

---

## Build (starting point)

Prerequisites: Xcode Command Line Tools, CMake. JUCE (8.0.12) is fetched automatically.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

This builds AU + VST3 + Standalone and copies them into your user plugin folders
(`~/Library/Audio/Plug-Ins/...`).

## How to use

1. Put the plugin on your **vocal track**.
2. Route the **instrumental into the plugin's sidechain** input (the routing steps depend
   on your DAW).
3. Adjust the bands, thresholds, and ranges to taste until the vocal sits where you want it.

## Project layout

```
Source/
  PluginProcessor.*   — audio engine / parameter state
  PluginEditor.*      — GUI
  DSP/
    DynamicEQBand.*      — a single dynamic EQ band
    SidechainAnalyzer.*  — FFT analysis + peak detection
    EnvelopeFollower.*   — amplitude envelope tracking
  GUI/
    SpectrumAnalyzerComponent.* — real-time spectrum display
```

## Credit / license

Built with [JUCE](https://juce.com) — see JUCE's licensing for distribution terms.
Shared with friends for personal and educational use.
