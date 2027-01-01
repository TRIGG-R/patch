# PATCH

A modular synthesizer for the **TrimUI Brick Pro** (1024x768, NextUI). It opens with a single module, the OUTPUT: you add modules one at a time and join them with cables, all with the console's own controls.

![A sequenced voice: clock, sequencer, oscillator, filter, envelope and amplifier](images/patch.png)

- 28 module types, up to 32 modules on a canvas with no edges
- each cable takes the shape of the signal going through it
- sequencers, a drum machine, a sampler, a ping-pong delay, a mixer with send and return
- USB MIDI in and out, and MIDI clock sync
- up to 8 separate outputs with an Outbox 8

## Install

You need a Brick Pro running NextUI, with SSH enabled, and Docker on your computer.

```sh
git clone https://github.com/TRIGG-R/patch.git
cd patch
make deploy HOST=root@<console-ip>
```

This builds the arm64 binary and copies it to `Tools/tg5040/PATCH.pak`. Then open **Tools > PATCH**.

## Intro

![ED SATURA intro](images/intro.png)

PATCH opens with a short **ED SATURA** intro (about 3 s): the name in thin capitals on black, one red line, and a quiet low chord. Press any button to skip it.

## First sound

1. Press **X**, choose **VCO**, press **A**, pick a type and press **A**.
2. Put the cursor on the oscillator's **OUT** and hold **A**: a cable starts.
3. Still holding **A**, move to **L** of the OUTPUT and release.

![One oscillator wired to the output](images/first-sound.png)

**A melody:** CLOCK GATE > SEQ CLOCK, SEQ PITCH > VCO PITCH, SEQ GATE > ENV GATE, VCO > VCA IN, ENV > VCA CV, VCA > OUTPUT L.

## Controls

| Control | Action |
|---|---|
| D-pad | jump to the next port, knob or title |
| Left stick | move around the patch |
| Right stick up / down | zoom |
| Right stick click | see the whole patch |
| X | add a module (D-pad or either stick to browse, A to choose, B to go back) |
| hold A on a port | pull a cable, release on the other end (release elsewhere to drop it) |
| hold A on a title | move the module (left stick or D-pad), release to drop it |
| B | unplug, or cancel |
| L1 / R1 | turn the knob under the cursor |
| Right stick left / right | turn it smoothly |
| Y twice | delete the module |
| R2 | play the BUTTON module |
| Start | mute |
| Select (held) | help |
| L2 | save / load patches |
| Menu | save and quit |
| Select + Start (2 s) | save and quit |

![Help screen](images/help.png)

## Modules

![Module menu](images/module-menu.png)

Oscillator, filter and sequencer types are chosen when the module is created.

![Choosing an oscillator type](images/vco-types.png)

| Module | What it does |
|---|---|
| **VCO** | SINE, TRIANGLE, SAW, PULSE, SUPERSAW, FM, PLUCK |
| **VCF** | LOW PASS, BAND PASS, HIGH PASS, NOTCH, LADDER, VOWEL, COMB |
| **SEQ** | 8 STEPS, 16 STEPS, RANDOM, SPINNER |
| **SAMPLER** | records the IN cable or the microphone, plays it back |
| **DRUMS** | kick, snare and hat on 16 steps |
| **NOISE** | noise with a color knob |
| **FOLD** | wave folder |
| **SCOPE** | shows the signal going through it |
| **LFO** | slow wave to move other knobs |
| **ENV** | attack and decay, started by a gate |
| **VCA** | volume driven by a signal |
| **CLOCK** | tempo, internal or from MIDI |
| **BUTTON** | gate while R2 is held |
| **RANDOM** | a new random value on each gate |
| **MIXER** | 2 to 8 inputs, send and stereo return |
| **DELAY** | stereo ping-pong echo |
| **MIDI IN / MIDI OUT** | keyboard in, external instruments out |

An input takes one cable (use a MIXER to add signals); an output can feed several inputs. Feedback loops are allowed. On a PITCH input, 1.0 is one octave.

## Sequencers

![16 step, spinner and random sequencers](images/sequencers.png)

All of them output PITCH (to VCO PITCH) and GATE (to ENV GATE).

- **8 / 16 STEPS:** one note per step, moved forward by a CLOCK.
- **RANDOM:** a loop of 2 to 16 steps, moved by a CLOCK. CHANGE at 0 freezes it; higher values keep transforming it.
- **SPINNER:** balls fall inside a turning polygon and each bounce plays the note of the side it hits. No CLOCK needed. Knobs: SPIN, SIDES (3 to 8), BALLS (1 to 6), GRAVITY.

**CLOCK:** BPM from 0 (stopped) to 1000. L1 / R1 move by 1 BPM, or 10 when held.

## Drums

![Drum machine](images/drums.png)

**A** switches a step on or off. A CLOCK with DIV x4 moves it in sixteenth notes; with no cable it plays at 120 BPM. Outputs: MIX, KICK, SNARE, HAT.

**TR KICK**, **TR SNR** and **TR HAT** fire one part on each pulse (BUTTON, CLOCK, a sequencer GATE), on top of the grid. With no CLOCK cable, the grid stops running by itself as soon as a trig is wired.

The words **KICK**, **SNARE** and **HAT** are the tunes: put the cursor on one and use L1 / R1 or the right stick, -12 to +12 semitones.

## Mixer and delay

![Ping-pong delay on the mixer's send and return](images/send-return.png)

The **INPUTS** knob sets 2 to 8 channels, each with a level (**LVL**) and a send amount (**SND**, taken after the level). SND starts at 0.

The **DELAY** is a ping-pong: the first echo comes out of **OUT L** after TIME, the next one out of **OUT R** after twice TIME, and so on (FEEDBK).

To use it in stereo on the send: SEND > DELAY IN, DELAY OUT L > **RET L**, OUT R > **RET R**, then MIXER **OUT L** > OUTPUT 1 and **OUT R** > OUTPUT 2. Set the delay's MIX to 100. With RET L alone, the return goes to both sides.

## Sampler

Put the cursor on **REC**, press **A** to record and **A** to stop (8 s at most). It records what is wired into **IN**, otherwise the microphone. The **REC** input does the same from a signal: it records for as long as the signal is high. Without a GATE cable the sample loops; with one: HIT (once), LOOP (restarted by each gate), HOLD (while the gate lasts). Recordings are saved next to the patch. Playback uses 4-point interpolation, with extra reads when pitched up; microphone takes are cleared of offset and rumble, then brought up to level.

## Scope

![Scope module](images/scope.png)

Put it on a cable (IN > THRU). **TIME** from 3 ms to 1.8 s, vertical **ZOOM** up to x8.

## MIDI

Any USB MIDI device is picked up, even when plugged in while running. `MIDI` shows at the bottom right and lights on each message.

- **MIDI IN:** PITCH, GATE, VEL and CC (CC number 1 is the mod wheel). CHANNEL: ALL or 1 to 16.
- **MIDI OUT:** PITCH and GATE play an external instrument; the CC input sends a controller.
- **CLOCK SYNC = MIDI:** follows MIDI clock, start and stop.

## Multiple outputs (Outbox 8)

The OUTPUT has 8 inputs. A USB sound card with at least 4 channels is used automatically, and input *n* goes to jack *n*. Without one, odd inputs go left and even inputs right; input 1 alone fills both sides.

## Saving

![Eight save slots](images/save-load.png)

**L2** opens 8 slots: **X** saves, **A** loads (press twice to confirm), **NEW PATCH** starts again from the OUTPUT alone. The current patch is kept in `.userdata/shared/PATCH.dat` and saved automatically.

## Lights

All the console's LEDs turn solid red while PATCH runs. The previous settings come back when it closes.

## Not yet tried on real hardware

MIDI devices, the Outbox 8 jack order and microphone recording have only been checked in software or not at all.

## Development

macOS with SDL2 and SDL2_ttf (`brew install sdl2 sdl2_ttf`):

```sh
make          # desktop build
make test     # drives the app with simulated buttons, plus 400 random patches
make shots    # the same, with screenshots
make deploy   # arm64 build (Docker) and copy to the console
```

To avoid typing the address each time, create `local.mk` with `HOST = root@<console-ip>` and, if needed, `SSH = ssh -i <your-key>`.

## License

The code is released under the [GNU General Public License v3](LICENSE). The font (IBM Plex Mono) has its own license: see [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt).
