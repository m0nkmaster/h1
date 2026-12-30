# h1 and the Synthstrom Deluge

Reviewed 26 December 2026 against h1 commit `85e038a` and the
[open upstream PRs](https://github.com/jakehandy/h1/pulls). These are ideas for later review.
No implementation order has been agreed.

## First, explore more instruments

[BLAB #53](https://github.com/jakehandy/h1/pull/53) proposes a seventeenth instrument that
sings typed words, one syllable per note or chord. Its author proposes simulator review first.
[LAVA #108](https://github.com/jakehandy/h1/pull/108) explores a smaller change to an existing
sound, using LEAN to control when ACID's filter sweep closes.

The [instrument definitions and saved state](../core/internal.h) currently have
`NINST == NSLOT == 16`. A seventeenth instrument exceeds the saved settings capacity.
Before adding one, check the capacity assertion and loading of existing saves in
[core/h1.c](../core/h1.c), including whether old loops still select the right sounds.
Check flash size and rendering time with layered voices on the device.
See [instrument architecture](ARCHITECTURE.md#an-instrument) and [sample preparation](SAMPLES.md).

## What changes when making a track?

| Task | h1 today | Deluge reference |
|---|---|---|
| Design a sound | 16 instruments, eight algorithms each except LAVA's nine, four macros, ENV and LFO | Programmable subtractive, wavetable and FM synthesis, modulation matrix and MPE |
| Layer parts | 16 layers share eight voices | Up to 64 synth voices, depending on CPU load |
| Write notes | Up to 32 steps, eight notes per step across layers | Zoomable piano roll, note lengths, nudging, repeats and Euclidean rhythms |
| Record a performance | 1–128 bars, 1,024 notes shared across layers, recorded velocity | RAM-limited sequencing, expressive MIDI recording and multilevel undo/redo |
| Vary a phrase | Short takes repeat across the longer loop | Independent cycles, probability, iteration conditions and fills |
| Arrange a song | SONG stores up to 16 sets of audible layers, advancing once per pass | Launch independent clips or place them on a timeline |
| Record knob movements | Each layer saves the final knob, ENV and LFO settings | Record and edit parameter changes over time |
| Mix | Layer levels, mute and solo, shared effects chain | Instrument, clip and song processing |
| Control other gear | One global USB MIDI output channel, no clock sync | Separate sequences and CCs on 16 channels, clock leader or follower, CV/gate |
| Save and revisit | One autosaved working state, loop export to MIDI via SysEx | Multiple songs and presets on SD card |
| Work with audio | Built-in samples, note looping, USB stereo mix plus four dry stereo stems | User sampling, slicing, resampling, time-stretching and audio clip looping |

The arrangement distinction matters for a verse and chorus. h1 can record two bass layers
and alternate which one is audible while the drums continue. Independent clips would let
the player switch bass patterns on one track and reuse them in different sections.

## Open PRs that overlap

| Proposal | What it covers | What remains |
|---|---|---|
| [#29 Bluetooth MIDI and clock out](https://github.com/jakehandy/h1/pull/29) | Sends 24 clocks per quarter note, optionally Start and Stop. Adds Bluetooth MIDI and output controls. | To let the Deluge lead, h1 still needs incoming clock and transport. The proposal targets 0.2.2 and reports simulator testing only. Reconcile with today's MIDI page. |
| [#106 MIDI sound selection](https://github.com/jakehandy/h1/pull/106) | Sends and receives Program Change for instrument and CC 24 for algorithm. | Still one global channel. Check instrument numbering if expanding beyond 16. |
| [#89 Step note duration](https://github.com/jakehandy/h1/pull/89) | Hold a key and turn knob 1 for lengths of 1, 2, 3, 4, 6, 8, 12 or 16 steps. | Independent pattern lengths and retriggers are separate features. Check its use of spare bits before extending step storage. |
| [#60 Velocity and pressure](https://github.com/jakehandy/h1/pull/60) | Draft for expressive playing on the built-in keys, untested on hardware per the author. | Recording continuous expression and knob movements remains separate. |

The remaining four PRs concerned [panel lights](https://github.com/jakehandy/h1/pull/107),
[page indicators](https://github.com/jakehandy/h1/pull/105),
[drum keys bypassing scales](https://github.com/jakehandy/h1/pull/104) and
[macOS builds](https://github.com/jakehandy/h1/pull/45).

## Ideas to revisit after instruments

For playing alongside a Deluge, start by testing whether h1 can follow its tempo and
start on the same downbeat. Then consider routing layers separately and recording knob
movements. For standalone use, motion recording and project recall are the strongest candidates.

| Original rank | Idea | First useful behaviour | Rough effort |
|---|---|---|---|
| 1 | MIDI clock and transport | Follow Start, Stop, Continue and tempo changes. Sync the sequencer, arp and timed effects. Arm recording for the next bar. Review #29 for transmission. | Low–medium |
| 2 | Motion recording | Replay four knob movements per layer, such as a changing FM depth or filter sweep. | Medium |
| 3 | Projects and presets | Save, load and duplicate projects, back up and restore complete state over SysEx, recall individual sounds. | Medium |
| 4 | Conditional notes | Give a hi-hat a 70% chance of playing, trigger a snare every fourth pass or hold a button for fills. | Low–medium |
| 5 | Undo | Recover the last take or edit. Assess redo and deeper history separately. | Low–medium |
| 6 | MIDI channels per layer | Route bass and drums separately. Distinguish sending separate sequences from receiving on multiple instruments at once. | Medium |
| 7 | Independent cycles | Run a 15-step melody against 16-step drums without expanding both to a common loop. | Medium |
| 8 | Clips | Duplicate patterns, launch variations and arrange sections with the 16 white keys. | Medium–high |
| 9 | Euclidean rhythms | Distribute a chosen number of hits across a pattern and rotate it. | Low–medium |
| 10 | Mixing | Pan layers and vary their sends to shared effects. | Medium |

Other step ideas include ratchets, microtiming, pattern rotation, reverse, ping-pong
and random playback. Keep the existing USB mix and stem workflow in mind when changing routing.

Defer large sample libraries, multitrack audio capture, real-time stretching, extensive
multisampling and major polyphony increases until CPU, RAM and flash budgets are measured.
CV/gate connectivity would need suitable hardware. Effort estimates are provisional.

## Evidence and limits

- [h1 controls and limits](../README.md#hotkeys), [USB audio and MIDI](../README.md#usb-audio-and-midi),
  [MIDI handling](../core/ui.c) and [hardware notes](RESEARCH.md).
- [Synthstrom specifications](https://synthstrom.com/product/deluge/) for the main comparison.
  The community guides describe [automation editing](https://delugecommunity.com/features/automation_view/)
  and [probability, iteration and fills](https://delugecommunity.com/guidebook/04-sequencing/07-note-creativity-probability-iteration-dependance/).
  Some controls depend on the installed firmware.
- The PR review covered descriptions of the ten open proposals. Recheck status, diffs,
  closed PRs and issues before starting work. No hardware benchmarks were run for this review.
