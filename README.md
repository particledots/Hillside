# Envra ASDR

Called **Hillside** until version 0.2.0. The new name is what Logic and the panel show; the repo, the file name
(`Hillside.component`), the codes and the code inside keep the first name, so saved projects keep loading and the
installer replaces the old copy. Further down, "Hillside" means this plugin.

An original AU MIDI effect for Logic Pro: notes in, an ADSR envelope out as smooth 14-bit MIDI CC, which a Scripter
mapper moves onto any knob on the same track. Inspired by version 1 of the Instruō cèis ADSR envelope generator. It
is not a copy, contains no Instruō code or artwork, and is not affiliated with Instruō. The cèis is an analog module
with no published firmware; its version 1 manual was used only to understand what the controls do. The envelope maths
is our own.

Status: **version 0.4.0 (retrigger and Hold mode): tested by Bryn in Logic on the Intel Mac on 2026-12-24 and
working.**

0.4.0 test result (reply to the six-step test list for the Intel Mac: install, an old project, retrigger, Hold with the
mod wheel, Stop, back to normal with save and reopen): "everything works". CI (run 51663263124): engine test 720
checks, retrigger and Hold test 542 checks, comparison with 0.3.0 no differences, mapper test 111 checks, plugin-layer
check 353 checks, auval succeeded (aumi), pluginval level 5 passed (AU and VST3).

Before that: **version 0.3.0 (new name and panel look, nothing else changed): tested by Bryn in Logic on the Intel Mac on
2026-12-03 and working.**

0.3.0 test result (reply to the five-step test list for the Intel Mac: install, an old Hillside project, playing with
the saved mapper, every control, resizing and reopening): "works - no issues that i could detect". CI (run
47222010894): engine test 720 checks, mapper test 111 checks, plugin-layer check 301 checks, auval succeeded (aumi),
pluginval level 5 passed (AU and VST3).

Before that: **version 0.2.0, milestone 2 of 2 finished: tested by Bryn in Logic on the Intel Mac on 2026-11-22 and
working. Hillside is complete.** Milestone 1 (0.1.0) finished: tested in Logic on both Macs on 2026-11-22 and working.

Milestone 2 test result (Bryn, Intel Mac with macOS 12.7.8 and Logic 10.7.8): every step worked as described, no
issues: an old project opened with its settings and the gate block live, version 0.2.0 shown; the Gate A, D, S, R
lights came on in turn and Trig flashed at each stage; Send as Note played the gate notes (E1 to G♯1) with the stages
and everything went quiet after the release; with Gate S on, Stop, changing Send as, changing the MIDI out channel,
switching Gate S off and bypass each left no note hanging; the mapper's Gate S lane moved a filter cutoff up during the
sustain and back at the release; removing Hillside from its slot while a gate note was on left no note hanging.
CI (run 45045194505): engine test 720 checks, mapper test 111 checks, plugin-layer check 275 checks, auval succeeded
(aumi), pluginval level 5 passed (AU and VST3).

Milestone 1 test result (Bryn, M4 Mac mini with macOS Tahoe and Logic 11.2.2, and Intel Mac with macOS 12.7.8 and
Logic 10.7.8): every step worked as described, no issues: install, loads in a MIDI FX slot with the window as drawn;
a held note runs A, D, S and R with the moving point and lights, notes sound normally; Trig mode completes a 2 s attack
on a tapped key, Gate mode releases at once; the Hillside Mapper moves a synth's filter cutoff with the envelope; the
Gate button plays the envelope without notes; Stop while a key is held leaves nothing stuck; settings survive save and
reopen; the window resizes in proportion. Logic's CPU meter on the Intel Mac: about 10% while playing with the mapper.
CI (run 45041504730): engine test 493 checks, mapper test 76 checks, plugin-layer check 158 checks, auval succeeded
(aumi), pluginval level 5 passed (AU and VST3).

## Retrigger and Hold (0.4.0)

Two features modelled on the cèis [2], whose manual was used only to understand the behaviour. Both are off until
switched on; with them off, the plugin sends exactly what 0.3.0 sent.

**Retrigger** restarts the attack from where the envelope is (no drop to zero); Gate A and Trig fire again. It works
only while a note or the Gate button is held.

- **Press** (the round button, can be automated): each press retriggers once.
- **On New Note**: a new key while another is held retriggers.

**Hold** turns the envelope into a slew limiter for an incoming MIDI controller (CC 0 to 119 on any channel, chosen by
**Input**; CC 1, the mod wheel, by default). The controller still reaches the instrument unchanged.

- The smoothed value goes out on the same Envelope and Linear CCs, so the mapper needs no change.
- **Attack** is the rise time and **Decay** the fall time, both for a full 0 to 100% move (a smaller move takes less).
  **Sustain** is added on top as an upward offset, stopping at 100%. **Shape** bends the Envelope output's rise and fall;
  Linear stays straight.
- **Gate A** = rising, **Gate D** = falling, **Gate S** = steady (they follow the Envelope output), with a Trig at each
  change. A rise or fall ends once the input has been still for 50 ms and the output has caught up.
- Notes, the Gate button, Retrigger, Gate | Trig and Release do nothing to the envelope.
- Gates wait for the first controller move after Hold is switched on or the input is changed. Switching Hold off lets
  the output fall to 0 over the Release time, with no gate.
- Stop, reset and bypass send 0 and end the gates; Hold resumes at the next controller message.
- The input has MIDI's 128 steps, so a very fast slew sounds stepped.

On the panel, a bottom strip holds both (the window is now 780 x 616 at 100%; 624 x 493 to 1560 x 1232). In Hold the
display shows an example input and what the current settings make of it, the faders read Rise, Fall and Offset, and the
parts Hold does not use are dimmed.

## The panel (0.3.0)

The "gold sections" look of the Anamnesis plugin: black with gold hairlines, in framed sections: **Envelope** (the
curve, the moving point, the gate bar, the A D S R lamps), **Stages** (the four faders), **Shape**, **Gate** (the Gate
button, Gate | Trig, the gate-in lamp), **Envelope Out** and **Stage Gates**. Blue lamps are the only colour and mean
"on" or "chosen". Gold flow lines show how the plugin works: the gate runs the envelope, the stages and Shape draw the
curve, the envelope feeds the Envelope output (solid) and the Linear output (dotted, as the dashed linear curve), and
its stages drive the stage gates. The window was 780 x 540 at 100% in 0.3.0 (780 x 616 from 0.4.0); drag the corner for 80% to
200%. The fixed artwork is drawn once into a stored picture, and so is the curve until a setting changes; only the live
areas are redrawn 30 times a second (checked to be much lighter than drawing the whole panel). Fonts: Space Grotesk and
Marcellus (built in, licences in `plugin/Fonts`).

## What it does

Put Hillside in a **MIDI FX slot** above any instrument and play. Your notes sound as normal; while a key is held the
envelope runs, the panel shows it moving, and it goes out as MIDI CC. Defaults: Attack 5 ms, Decay 300 ms, Sustain 50%,
Release 400 ms, Shape 100%, Gate mode, MIDI out channel 16, both outputs on.

- **Attack** (3 ms to 10 s), **Decay** (3 ms to 12 s), **Release** (3 ms to 12 s): the faders move the time on a
  logarithmic scale (centre: Attack 173 ms, Decay and Release 190 ms). **Sustain** (0 to 100%) is a level.
- **Shape**: anticlockwise straight lines; clockwise a log-shaped attack (fast rise, slowing near the top) with
  exponential decay and release (quick drop, long tail), as on classic East Coast envelopes. Morphs smoothly in between.
  Shape never changes a stage's length.
- **Gate | Trig**:
  - *Gate*: the stages run while a key is held; letting go starts the release at once, even during the attack or
    decay.
  - *Trig*: the attack always completes, even for a very short note; if the key is already up by then, the release
    follows straight away. A key let go during the decay or sustain starts the release at once, as in Gate mode.
- **The Gate button** (the round button): plays the envelope while you hold it, with or without notes. It glows with
  the envelope, like the module's button. It can be automated; a project never opens with it held.
- **Sustain at the ends**: at 0% the envelope is AD (attack, decay to 0, no sustain and no release afterwards); at 100%
  it is ASR (the decay is skipped and the top is held).
- **Two outputs**: *Envelope* follows the Shape knob (the module's one CV output); *Linear* is always straight,
  whatever Shape is set to. Each has its own on/off switch: switched off it sends 0 once, then nothing.
- **The panel** shows, live: the curve for the current settings (Linear dashed), a moving point on the envelope, the
  gate bar, the four stage lights A D S R, the gate-in light and a level bar for each output.
- **Resizing**: drag the bottom-right corner; 80% to 200% (624 x 493 to 1560 x 1232), proportions locked, size saved
  with the project.
- **Stage gates and Trig** (0.2.0): *Gate A*, *Gate D*, *Gate S* and *Gate R* are each high for the whole time their
  stage runs; *Trig* is a 20 ms pulse at the start of every stage that actually runs (a skipped stage, like the decay
  at Sustain 100%, sends none). A gate shorter than 20 ms is stretched to 20 ms; triggers closer together than 20 ms
  merge into one longer pulse (as in Ogdoad). Each has its own switch (all on by default). **Send as**: *CC* (127
  while high, then 0; for the mapper), *Note* (velocity 100, released when the gate falls; plays the instrument
  directly, for example drum pads) or *Both*, on the MIDI out channel. The numbers beside each switch follow Send as,
  and each output's light shows when it is on.

## Notes and the gate

- The gate is high while **any** key is held (any channel), or while the Gate button is held.
- **Overlapping notes**: a new key while another is held does not restart the envelope (on the module a held gate has
  no new edge), unless **On New Note** is on (see Retrigger). Letting go of an earlier key while a later
  one is held does nothing; the release starts when the last key is up.
- **Back-to-back notes**: a note that starts at the exact sample the previous one ends restarts the envelope there,
  whichever message comes first, also for the same key played again.
- **A new note during the release** starts the attack from where the envelope is (no drop to zero, no click), at the
  same speed: from part way up it takes proportionally less time.
- A key pressed twice without a release counts once; its first release lets it go (a missing note-off can never hold
  the gate). Velocity 0 is a release. All Notes Off / All Sound Off release that channel's keys.
- A zero-length note (on and off at the same sample) is a one-sample gate: in Trig mode a full attack, in Gate mode
  next to nothing (as a trigger on the module "jumps to the release").
- **Rest**: transport stop, Logic resetting the plugin, bypass, and a pause of more than a second in Logic's calls send
  the envelope straight to 0 (0 is sent on every output, every gate ends), release every key and forget the Gate button
  until it is let go. A key's later release then does nothing.
- **Changes while a note is held**: a new time changes the running stage's speed from that moment, with no jump;
  Shape and Sustain move the level at once; switching an output off sends its 0; changing the MIDI out channel sends 0
  on the old channel, then carries on on the new one.
- **Gates and controls**: changing Send as or the channel, or switching a gate or Trig off, ends whatever it had on at
  once (CC 0 and/or note-off, on the channel it was sent on). The gate then stays off until its stage next starts:
  changing or automating a control never starts a gate or a note (only the envelope's own stages do, for example when a
  new time ends a stage sooner).
- **No stuck gate notes**: rest (stop, reset, bypass, a pause in Logic's calls, a new sample rate) ends every gate and
  gate note at once. One limit: a plugin cannot send MIDI while it is being removed from its slot.
- Zero latency: every incoming message (notes, controllers, pitch bend, aftertouch, program changes, sysex) passes on
  unchanged, at its own sample, in order.

## How the envelope reaches a knob in Logic

Logic has no CV. The Envelope and Linear outputs go out as standard 14-bit CC pairs (16,384 steps instead of 128),
the gates and Trig as a CC (127 / 0), a note, or both, all on channel 16:

| Output | Envelope | Linear | Gate A | Gate D | Gate S | Gate R | Trig |
|---|---|---|---|---|---|---|---|
| coarse CC | 3 | 9 | 85 | 86 | 87 | 88 | 89 |
| fine CC | 35 | 41 | | | | | |
| note (Note / Both) | | | 40 (E1) | 41 (F1) | 42 (F♯1) | 43 (G1) | 44 (G♯1) |
| from | 0.1.0 | 0.1.0 | 0.2.0 | 0.2.0 | 0.2.0 | 0.2.0 | 0.2.0 |

CC 3, 9 and 85-90 have no standard job in MIDI and are not used by Ogdoad (channel 16: CC 12-31, 44-63, 102-105,
notes 36-39) or Strange Drift (channel 15: CC 106-119); 35 and 41 are the standard fine partners of 3 and 9
(coarse + 32). Notes 40-44 follow Ogdoad's 36-39. So all three plugins can share a track.

The **Envra ASDR Mapper** ("Hillside Mapper" until 0.2.0; a Scripter script, in the download as `Envra ASDR Mapper (paste into Scripter).txt`, source in
`tools/mapper/Hillside-Mapper.js`) sits in a MIDI FX slot below Hillside. It has 8 lanes; each lane has a Source
(Off, Envelope, Linear, Gate A, Gate D, Gate S, Gate R, Trig), a Target (Logic's *Learn plug-in parameter*), and
Min % / Max %. It moves the learnt knob on any plugin below it on the same channel strip and stops Hillside's CC from
reaching the instrument; everything else passes through, Ogdoad's and Strange Drift's CC included. The Gate and Trig
sources jump the knob from Min to Max while the gate is high (Send as CC or Both). The mapper has not changed since
0.1.0, so a saved Hillside Mapper preset keeps working. `INSTALL.txt` in the download has the steps.

**With Ogdoad and Strange Drift on the same track:** MIDI FX slots in the order Hillside, Ogdoad, Strange Drift, Ogdoad
Mapper, Strange Drift Mapper, Hillside Mapper. Hillside goes first so Ogdoad's trigger notes cannot open its gate.

**Smoothness and CPU.** An output is sent once it has moved at least 0.2% (32 of 16,384 steps) and 6 ms have passed,
or after 100 ms for smaller moves, and at most once per audio block; nothing while it stands still (sustain, rest).
Corners are exact: when a stage reaches its target (the top of the attack, the sustain level, the final 0) that exact
value is sent at that exact sample, so a 3 ms attack still reaches the very top. (If two corners fall in one audio
block, the later one is sent: one value per block is all Logic applies anyway.) At Logic's usual 256-sample buffer,
stages of about **50 ms or longer** move a knob smoothly; 20-50 ms move in a few steps; under about 20 ms the knob
jumps (but lands on the right values). With a 1024-sample buffer the smooth limit is about 200 ms. Playing a 1 s note every
1.5 s sends about 275 MIDI messages a second for all seven outputs together (measured in the engine test; the gates and
Trig add only a few messages per note); switch off an output you do not use to cut that. The engine uses about 0.1%
of one core.

## The manual, and how it was read

1. **"Two envelope reset modes"**: the feature list names them, but the manual never describes a separate control.
   The only two-way switch on the version 1 panel is Gate / Trig, and its section is about exactly how the envelope
   cuts short or completes. Hillside reads them as that switch.
2. **One CV output**: the "LIN ADSR OUT" and "LOG/EXPO ADSR OUT" drawings show the one output at the two ends of the
   Shape knob. Hillside sends that output (Envelope) plus an always-straight one (Linear).
3. **Trig mode, key let go during the decay**: the manual only says a trigger completes the attack and then releases.
   Hillside: the attack is the only stage that always completes; the decay and sustain end when the key is let go.
4. **Sustain at the ends**: 0% = AD (no sustain stage; no release afterwards, the envelope is already at 0);
   100% = ASR (no decay).
5. **Stage times**: Decay always takes its time to reach the sustain level, and Release its time to reach 0, from
   wherever they start. An attack from part way up is not described; Hillside keeps its speed.
6. **The curve and the trigger length** are not published. The Shape curve is our own (see `engine/include/hillside/Curve.h`);
   the trigger is 20 ms, as Ogdoad's.
7. The times "~3 ms - ~10 s / ~12 s" are approximate on the module; Hillside uses exactly 3 ms to 10 s (Attack) and
   3 ms to 12 s (Decay, Release).
8. **Stage gates and the combined trigger**: the manual says each gate is high for the duration of its stage and that
   there is one trigger output for all stages, without timings. Hillside: a gate is high from the first sample of its
   stage to the first sample of the next (at least 20 ms, so a receiver always sees it); the trigger fires at the
   start of every stage that runs, the sustain included.

## Left out

- The four CV inputs: use Logic's automation instead. (The mappers cannot move Hillside's own knobs: they only move
  plugins below them.)
- Times below 3 ms (on the module only reachable with negative CV).
- The 3 V gate threshold: notes are the gate.
- The rest of what exists only on the cèis [2] (logic extraction).
- In Hold mode: pitch bend, aftertouch and note pitch as inputs, negative values, and a finer input than 128 steps.
- A separate MIDI trigger for Retrigger (automate the Press button instead), and Hold as a third Gate | Trig position.
- Pitch Snap and the 28-scale quantizer (they do not apply to an envelope).

## Later (not planned; only built if asked)

- Velocity scaling the envelope's height.
- Pitch bend and aftertouch as Hold inputs.
- Sustain pedal holding the gate.
- A "notes from channel" filter for the gate.
- An inverted output.

## Folders

| Folder | What it is |
|---|---|
| `engine/` | The engine. Plain C++, no plugin code: the envelope (`Envelope`, `Curve`), the gate from notes (`Keys`), the CC stream (`CcStream`), the stage gates and Trig (`Pulses`), Hold mode (`Slew`), the MIDI numbers (`Outputs.h`) and the per-sample engine (`Engine`). Reused by the next plugin (cnōc). |
| `plugin/` | The plugin wrapper: what Logic sees (an AU MIDI effect), the list of controls (`Parameters`), and the panel (`PluginEditor`, `Style`). |
| `check/` | `HillsideCheck`: a console program that tests the plugin layer without a host; `golden/` holds the control list and a saved state of each version. |
| `tools/mapper/` | The Scripter mapper script. |
| `tools/install/` | `Install-Unofficial-Plugin.command`, the same installer as the other particledots plugins (Audio Unit only). |
| `.github/workflows/` | The automatic build. |

## Checks run on every push

- **Engine self-test** (Linux): the Shape curve; every stage starting and ending within one sample of the ideal moment
  at 44.1, 48 and 96 kHz, with blocks of 32 to 1024 samples and random sizes, the envelope identical sample for sample
  at every block size and the same curve at every sample rate; Gate and Trig with notes ending in every stage and
  zero-length notes; Sustain at 0% and 100%; Shape bending the right way; a new note during the release; overlapping,
  back-to-back (every order), repeated and stray notes, All Notes Off, events in 0-sample blocks; the Gate button alone,
  with notes and through a stop; rest (stop, reset, bypass); changes while held (times, mode, sustain, channel,
  switches, and random changes of everything); the CC rules over hours of random playing (one value per block, 6 ms,
  coarse before fine, every value equal to the envelope at that sample, corners exact, nothing at rest); a stuck-gate
  fuzz of about 250,000 random events; CPU and MIDI rate. The gates and Trig: each gate high exactly for its stage at
  44.1, 48 and 96 kHz with blocks of 32 to 1024 and random sizes; 20 ms stretching and merging; no trigger for skipped
  stages; back-to-back restarts; CC, Note and Both; Send as, channel and switch changes, stop, bypass and a new sample
  rate ending everything at once and never starting a note; random sessions checked against the stated rules; a
  stuck-note fuzz of about 180,000 random events with everything changing.
- **Retrigger and Hold** (engine): retrigger in every stage; slew times within one sample at three sample rates and
  every block size; offset, Shape, gates, switching, stop and wake; random sessions ending with nothing left on.
- **Unchanged**: with Hold and Retrigger off, the engine and the whole plugin give message for message the same output
  as a frozen copy of the 0.3.0 engine (`engine/tests/frozen030`).
- **Mapper test**: the real mapper script in a stand-in for Scripter, fed by the engine's real MIDI stream: each lane
  follows its output value for value, Min / Max, upside-down lanes, 14-bit detail, Gate and Trig sources following the
  engine's real gate stream (and gate notes passing to the instrument in Note and Both), Off lanes,
  the channel setting, notes and everyone else's CC passing, and the three mappers (Hillside, Ogdoad, Strange Drift)
  chained in all six orders.
- **Plugin-layer check** (`HillsideCheck`): golden control list and saved states of every version; MIDI-effect flags,
  no audio buses, no latency; the MIDI path (everything passes unchanged and in order, channel 16, rest at the start,
  the top exactly at its sample, velocity 0, 0- and 1-sample blocks, another out channel); automation of every control
  with and without a held note (never more than one value per output per block, no gate bursts, a control change
  never starts a gate or note); the gates as CC, Note and Both; transport stop, reset, releaseResources,
  prepareToPlay, All Notes Off, bypass and a pause in Logic's calls while held, with gates as CC and as notes; two
  stuck-gate and stuck-note fuzzes through the real plugin (one with bypass); the panel (design size, every control
  live and moving only its own parameter, the Gate button plays, the gate lights, resizing limits, saved size). The run uploads pictures of the window
  (artifact **Envra-ASDR-window-pictures**).
- **macOS build**: universal binary (Apple Silicon + Intel), ad-hoc signing, Apple's `auval -v aumi Hlsd Pdot`,
  pluginval at strictness 5 (AU and VST3; either validator failing fails the run), and the package (installer identical to the shared one, INSTALL.txt with
  the mapper steps, the mapper).

## Getting the plugin

1. Open the **Actions** tab of this repo and click the latest **Build Envra ASDR** run.
2. At the bottom, under **Artifacts**, download **Envra-ASDR-macOS** and unzip it (twice: the download is a zip
   containing `Envra-ASDR-macOS.zip`).
3. Inside the `Envra-ASDR-macOS` folder are `Hillside.component`, `Hillside.vst3`, `INSTALL.txt`, `auval.log`, the
   pluginval logs, `Envra ASDR Mapper (paste into Scripter).txt` and `Install-Unofficial-Plugin.command`.
4. In Terminal, once, clear the download block: `xattr -dr com.apple.quarantine ~/Downloads/Envra-ASDR-macOS/*`
   (adjust the path if you unzipped elsewhere).
5. **Easy install (Logic, Audio Unit):** double-click `Install-Unofficial-Plugin.command`. It asks for your Mac
   password once, installs the AU for all users and restarts the AU registrar.
6. In Logic it is a MIDI effect: MIDI FX slot of a Software Instrument track, **Audio Units > particledots > Envra ASDR**.

## Fixed names

Plugin code `Hlsd`, manufacturer `Pdot`, bundle id `com.particledots.hillside`, AU type MIDI effect (`aumi`), target
`Hillside`, engine library `hillside_engine`. Parameter ids, in order: `attack`, `decay`, `sustain`, `release`, `shape`,
`gateMode`, `manualGate`, `outChannel`, `outEnvOn`, `outLinOn`, `gateAOn`, `gateDOn`, `gateSOn`, `gateROn`, `trigOn`,
`sendAs`, and from 0.4.0 `retrigNote`, `retrigger`, `hold`, `holdCc`. Saved with the project besides the parameters: `editorWidth`. The CC and note numbers above and the mapper's
Source menu order are fixed too. These never change, so saved projects keep finding the plugin and its settings.
