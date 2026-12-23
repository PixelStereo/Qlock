# Conduct Krumb with Qlock

**100 cues · 5 sections · 20 groups · 50 rules**

Choose **File → Open Krumb example** and enter Krumb’s OSCQuery endpoint, such as `127.0.0.1:49152`. Leave **Outputs on** unchecked for the first pass. To rehearse without Krumb, use `127.0.0.1:1` and keep the outputs off.

## Try the first transition

1. Open **Live**. Press **GO** three times to prepare a quiet texture, loop the position drift and play the octave accent.
2. Cue 004 waits for **Grip** and **Mix**. Open **Simulate input…**, set Mix to 0.5 and Grip to 1. Press **GO**. The spread curve now runs at half its original amplitude.
3. Set **Pulse** to 0, then 1. Scene P01 plays the accent. Release Grip by setting it to 0. The spread timeline stops. Returning Grip to 1 does not restart it. Select cue 004, choose **Load next**, then **GO** to play it again.
4. Click the strip to inspect cue 051. Both the Suspension section and its Lift group require a hold. Set **Enable** and **Grip** to 1. **Load next** changes the next GO without sending a cue.
5. Cue 100 stops all six timelines and recalls **Mute**. Global rules remain available while the project is open.

## Follow a signal

Choose **Live → Show score → Cause & effect** or **Compose → Score → Cause & effect**. Switch between the current cue, the next cue and a selection pinned by clicking the strip. Each row connects an input to its condition and output. A threshold crossing shows when the signal must return below or above the threshold to trigger again.

## Rehearse a release

Set Mix and Grip to 1. Select one of these cues in the strip, choose **Load next**, press **GO**, then set Grip to 0 while the timeline is playing. Restore Grip before trying the next cue.

| Cue | On hold loss | What to look for |
| --- | --- | --- |
| 004 | Stop | Open field stops at the last value. |
| 009 | Pause | Restore Grip, select Open field in the activity table and press **Play selected** to resume. |
| 014 | Fade to zero | Spread falls to zero over 0.8 seconds and the timeline stops. |
| 019 | Stop + recall preset | Open field stops and Mute sets gain and continuous playback to zero. |

To change the response, open **Compose → Score → Properties**. Choose the cue range, then set **On hold loss**. The response applies to any hold lost by a timeline in those cues. A fade uses the last numeric device values after weighting. It leaves events alone and yields any output taken over by another writer. Use a preset when zero is not the appropriate end value.

## Read the score

**Compose → Score** offers three levels of detail. Use **Overview** for the five sections, **Groups** for the twenty passages and **All** for individual cues. Amber marks indicate unmet conditions. Search for a variable, cue number or scene with **⌘K** on macOS or **Ctrl+K** elsewhere. **Follow** tracks the next cue. Turn it off to inspect another passage.

Use **Properties** on a cue or heading to edit a range. A section or group hold applies to its contiguous cues. These assignments travel with each cue when moved. Use **Edit sequence** to change actions or timing. **Check show** flags missing references, shared targets within parallel cues and possible completion cycles.

Scenes P01–P48 each cover two consecutive cues from 004 through 099. They alternate octave accents and position changes. A rising Pulse crosses a threshold between 0.25 and 0.75. Return Pulse to zero between gestures. The two global rules respond to Energy and Accent. **Compose → Rules** lists every rule. **Live** shows only the rules armed for the current passage and global rules.

## Connect live

Load audio or choose Pink Noise in Krumb. Check its OSCQuery port and verify its parameter tree in **Device Manager**. Check **Outputs on** and send the following OSC values to Qlock on local UDP port **9010**. Switching the outputs stops nothing and keeps the inputs as they are.

| Address | Input | Effect |
| --- | --- | --- |
| `/qlock/energy` | 0–127 | Density from 0 to 12 with 140 ms smoothing |
| `/qlock/accent` | 0–127 | Octave accent on a rising crossing of 0.65 after mapping |
| `/qlock/hold` | 0 or 1 | Grip for individual cues and each Lift group |
| `/qlock/enable` | 0 or 1 | Enables Suspension, cues 041–060 |
| `/qlock/mix` | 0–1 | Scales numeric timeline output at the cue’s depth |
| `/qlock/pulse` | 0–1 | Triggers the armed scene’s response |

Send hold values repeatedly, with the outputs on or off, for example every 100 ms. A reading below 0.5 or a gap longer than 750 ms triggers the configured release response. A value set by hand with **Simulate input…** lasts until the next one. Use a continuously refreshed source for live holds. Stopping a timeline leaves its last parameter values in place. These controls are for show playback only.

At 100% depth, Mix 0.5 halves the curve. At 50% depth, the same input produces 75% of the curve. A weighted cue waits for its first Mix value. Save the project as a `.qlock` file to keep your changes.
