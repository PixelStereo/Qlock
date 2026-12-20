<div align="center">

<img src="resources/qlock.svg" alt="" width="180">

# Qlock

**Run interactive audiovisual shows.**

Build timelines, respond to live inputs, and see what your show is waiting for.

[**Download Qlock**](https://github.com/PixelStereo/Qlock/releases) · [Changelog](CHANGELOG.md)

[![Latest release](https://img.shields.io/github/v/release/PixelStereo/Qlock?include_prereleases&style=flat-square&label=release&color=74e1bc)](https://github.com/PixelStereo/Qlock/releases)

</div>

![Qlock timeline editor in Compose](docs/qlock-scenario.png)

## From setup to showtime

| Workspace | What you can do |
| --- | --- |
| **Setup** | Browse OSCQuery devices, choose a scope and capture presets. |
| **Compose** | Animate tracks, map OSC, MIDI or DMX to variables, build rules and arrange cues. |
| **Live** | See what’s playing, what each rule needs and what’s holding the next cue. |

## Your first cue

1. Open **Setup** and choose a discovered device, or select **Add OSCQuery server** and enter its host and HTTP port.
2. Keep **Custom** selected. Check the paths you want, even across devices. **Select filtered** adds all matching writable parameters on this device.
3. Name the preset and click **Capture preset**. Adjust your device and capture again to save another look with the same scope.
4. Select a preset and click **+ Add preset cue**. Repeat in show order. Qlock creates the first sequence for you. Choose **Open sequence** to review your cues in **Compose**.
5. In **Live**, press **GO**. Keep **Simulation** on while rehearsing. Turn it off when you’re ready to send output.

Each **GO** recalls one preset instantly. You can run an entire show this way without a timeline. For animation, choose **Create timeline from preset** to start with a key at zero for each captured parameter.

**Full project** includes writable numeric parameters across devices, variables and timeline controls. **Empty** creates a preset without values. Use **Edit** to add targets manually.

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
