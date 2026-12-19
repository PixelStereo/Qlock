# Control Krumb from Qlock

1. Open Krumb and load a sound, or select Pink Noise as its source. Note the **OSCQuery** port in Krumb's status bar.
2. In Qlock, choose **File → Open Krumb example** and enter `127.0.0.1:<OSCQuery port>` for Krumb on the same machine. On another machine, use its host or IP address.
3. In **Device Manager → OSCQuery**, wait for the Krumb endpoint to show the `grain`, `pitch`, `play`, and `output` parameters. Then turn off **Simulation** for live output.
4. In **Cue list**, press **GO** to recall **Quiet texture**, then again to start **Position drift**. The next GO plays the octave accent. The final GO stops both timelines and recalls **Mute**.

Send either OSC message to Qlock on UDP port **9010** while the texture plays.

| OSC address | Value | Effect |
| --- | --- | --- |
| `/qlock/energy` | 0–127 | Maps to Krumb density 0–12 with 140 ms smoothing. |
| `/qlock/accent` | 0–127 | An upward crossing of 0.65 after normalization starts the octave accent. Send 0 before sending 127 again. |

You can also select **Accent crosses 0.65** under **Scenario → Rules** and use **Simulate input** with 0 and then 1 to test the mapped variable locally. **Scenario → Live** shows the running timelines and the rules waiting for input. Save the example as a `.qlock` project if you want to keep your edits.
