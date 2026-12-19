<div align="center">

<img src="resources/qlock.svg" alt="" width="180">

# Qlock

**Run interactive audiovisual shows.**

Build timelines, respond to live inputs, and see what your show is waiting for.

[**Download Qlock**](https://github.com/PixelStereo/Qlock/releases) · [Changelog](CHANGELOG.md)

[![Latest release](https://img.shields.io/github/v/release/PixelStereo/Qlock?include_prereleases&style=flat-square&label=release&color=74e1bc)](https://github.com/PixelStereo/Qlock/releases)

</div>

![Qlock scenario workspace with connected rules and timelines](docs/qlock-scenario.png)

## From setup to showtime

| Workspace | What you can do |
| --- | --- |
| **Timelines** | Animate device parameters, schedule events, and loop sections. |
| **Scenario** | Map OSC, MIDI, or DMX inputs to variables. Use rules to start timelines together, replace them, or wait for them to finish. |
| **Cue list** | Group cues into sections, check holds and weights, and follow timecode. |
| **Run show** | See what’s playing, check what each rule is waiting for, and press **GO** to fire the next cue. |

## Get started

1. Download the build for your platform from [GitHub Releases](https://github.com/PixelStereo/Qlock/releases).
2. Open **Device Manager → OSCQuery** and select a device. You can also add one by entering its host and OSCQuery port.
3. In **Timelines**, add a track and choose a device parameter. Save a preset from **Library → Presets** to recall a set of values later.
4. Rehearse in **Simulation** to preview your show locally. Turn off **Simulation** when you're ready to send live output.

Projects are saved as `.qlock` files and open in Simulation.

<details>
<summary>Build from source</summary>

Requires Qt 6.5+, CMake 3.21+, and a C++20 compiler.

```sh
git submodule update --init --recursive
./build.sh
ctest --test-dir build/qlock -R '^qlock_' --output-on-failure
```

</details>
