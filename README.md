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
| **Setup** | Browse the Device Manager OSCQuery tree and check parameters to capture presets. The value editors stay read-only while the outputs are off. |
| **Compose** | Use the left rail to switch between Timelines, Rules, Variables, Graph, Sequence, Score, Presets and Activity. Use ↑ and ↓ when the rail has focus. |
| **Live** | See what’s playing, what each rule needs and what’s holding the next cue. |

## Your first cue

1. Open **Setup** and choose a discovered device, or select **Add OSCQuery server** and enter its host and HTTP port.
2. Keep **Custom** selected. Check the paths you want, even across devices. **Select filtered** adds all matching writable parameters on this device.
3. Name the preset and click **Capture preset**. Adjust your device and capture again to save another look with the same scope.
4. Select a preset and click **+ Add preset cue**. Repeat in show order. Qlock creates the first sequence for you. Choose **Open sequence** to review your cues in **Compose**.
5. In **Live**, press **GO**. Keep **Outputs on** unchecked while rehearsing: the show runs the same and nothing leaves. Check it when you’re ready to send output.

Run an entire show with presets alone, or choose **Create timeline from preset** to animate each captured parameter from its first key.

### Fading between looks

- **Setup → Edit** sets a preset’s default fade. Each parameter can have its own time, delay and curve. A time of zero cuts directly to the target.
- **Compose → Sequence → Inspect step** changes the transition for this cue only. Choose a default fade and curve, then adjust individual parameters. Clear a parameter field to inherit its timing. Choose **Apply to Step**.
- **Live** shows active fades and time remaining. **AUTO** waits for the longest delay plus fade on any parameter, then the post-wait. A new recall takes over only the parameters it contains.

If Qlock has no starting value for a parameter, it sends the target at the end of the fade.

**Full project** includes writable numeric parameters across devices, variables and timeline controls. **Empty** creates a preset without values. Use **Edit** to add targets manually.

Projects are saved as `.qlock` files and open with their outputs off.

<details>
<summary>Build from source</summary>

Requires Qt 6.5+, CMake 3.21+, and a C++20 compiler.

```sh
git submodule update --init --recursive
./build.sh
ctest --test-dir build/qlock -R '^qlock_' --output-on-failure
```

</details>
