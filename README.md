# m303s

A simple acid bassline synthesizer (AU / VST3 / standalone) with a squelchy resonant filter, an arpeggiator and an automatic melody generator.

![m303s](docs/screenshot.png)

## What it does

m303s is a monophonic bass synth in the style of classic acid basslines, reduced to the controls that matter. A saw or square oscillator runs through a resonant 4-pole filter with its own envelope. One **cutoff** knob does the sweeping; one **squelch** fader sets how hard the filter envelope and the accents bite.

It plays like a classic acid bass:

- **Slide:** overlapping notes glide into each other without retriggering.
- **Accent:** notes with velocity 100 or higher are louder and squelchier, and repeated accents push the filter further.

Three ways to play:

- **Play:** plays the notes you send, snapped to the chosen scale (rooted on A).
- **Arp:** turns held notes or chords into an arpeggio (up, down, up/down or random, over 1–3 octaves), synced to tempo.
- **Auto:** hold one key and m303s generates a looping acid riff in that key by itself, with rests, slides and accents. **melody** picks the riff, **new** jumps to a random one, **mutate** varies it.

Drive, a dotted echo, a reverb and a sidechain-style "pump" are built in, and everything follows your DAW's tempo or incoming MIDI clock. The interface resizes freely, works in fullscreen and can float as a thin strip on top of other apps (standalone, macOS).

## Parameters

All parameters can be automated from your DAW.

| Parameter | Range | What it does |
|---|---|---|
| **wave** | Saw, Square | Oscillator waveform. |
| **cutoff** | 40 Hz – 10 kHz | Filter cutoff, the main acid sweep. |
| **reso** | 0–100 % | Filter resonance, up to a screaming peak. |
| **squelch** | 0–100 % | Filter envelope amount and accent strength together. |
| **decay** | 0–100 % (≈ 50 ms – 2 s) | How quickly the filter envelope closes after each note. |
| **mode** | Play, Arp, Auto | How incoming notes are played (see above). |
| **arp** | Up, Down, Up/Down, Random | Arpeggiator direction (Arp mode). |
| **octaves** | 1–3 | Octave range of the arpeggio (Arp mode). |
| **scale** | Minor, Phrygian, Dorian, Minor Pent., Root + 5th | Scale for all modes. Play and Arp snap notes to it in A; Auto uses the held key as root. |
| **rate** | 1/8, 1/16, 1/32 | Step length for Arp and Auto. |
| **melody** | 0–999 | Which riff Auto mode plays. Every number is a different riff. |
| **new** | button | Jumps to a random melody number. |
| **mutate** | button | Varies the current riff slightly. |
| **drive** | 0–100 % | Distortion after the filter. |
| **echo** | 0–100 % | Dotted-eighth ping-pong echo; more echo also means more repeats. |
| **space** | 0–100 % | Reverb amount, size and length. |
| **pump** | 0–100 % | How deep the sound ducks on each kick trigger (see *Sync and sidechain*). |
| **volume** | −30 to +6 dB | Output level (with a soft safety limiter). |
| **tempo** | 60–200 BPM | Tempo used when there is no DAW tempo and no MIDI clock. |
| **midi ch** | Omni, 1–16 | Which MIDI channel m303s listens to. |

## Getting started

### Requirements

- **macOS** (tested on macOS 13). Windows and Linux should work with the same steps but are untested.
- [CMake](https://cmake.org) 3.22 or newer and [Git](https://git-scm.com).
- A C++17 compiler: Xcode or the Xcode Command Line Tools on macOS (`xcode-select --install`), Visual Studio 2022 on Windows, GCC or Clang on Linux (plus the [JUCE Linux dependencies](https://github.com/juce-framework/JUCE/blob/master/docs/Linux%20Dependencies.md)).
- An internet connection for the first build: the [JUCE](https://juce.com) framework is downloaded automatically.

### Download and build

```sh
git clone https://github.com/mikaweinmayr/m303s.git
cd m303s
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The first build takes a few minutes.

### Install

On macOS the build copies the plugins into your user plugin folders automatically:

- Audio Unit: `~/Library/Audio/Plug-Ins/Components/m303s.component`
- VST3: `~/Library/Audio/Plug-Ins/VST3/m303s.vst3`

On Windows and Linux the VST3 is in `build/M303S_artefacts/Release/VST3/`; copy it into your VST3 folder if it was not copied automatically.

### Start

- **In a DAW:** rescan your plugins and load **m303s** as an instrument. In FL Studio on macOS: *Options → Manage plugins → Find installed plugins*, then mark m303s as a favourite.
- **Standalone:** open `build/M303S_artefacts/Release/Standalone/m303s.app` (macOS) or the `m303s` executable on other systems. All MIDI inputs are opened automatically; use the **audio/midi** button to change the audio output or MIDI settings.

Then play some notes, hold a chord in **Arp** mode, or switch to **Auto** and hold one key.

### Sync and sidechain

- **Tempo:** m303s uses the DAW's tempo. Without a DAW it follows incoming **MIDI clock** (24 pulses per quarter note; a MIDI *Start* message resets to the downbeat), and otherwise the **tempo** parameter.
- **Pump:** notes on **MIDI channel 16** are never played. Each one ducks the sound instead, like a sidechained kick. Send your kick pattern on channel 16 and set **pump** to taste.

## License

m303s is free software, released under the **GNU Affero General Public License v3.0** (see [LICENSE](LICENSE)).

It is built with [JUCE](https://juce.com) (© Raw Material Software Limited), which is used under its AGPLv3 open-source licence. JUCE is not included in this repository; it is downloaded from the official JUCE repository when you build.

## Trademarks

m303s is an independent project. It is not affiliated with, endorsed by or connected to Roland Corporation, and it contains no Roland code, samples or designs. TB-303 is a trademark of Roland Corporation; "303" in the name only refers to the general style of acid basslines.

VST is a registered trademark of Steinberg Media Technologies GmbH. Audio Units and macOS are trademarks of Apple Inc. FL Studio is a trademark of Image-Line Software. They are used here only to describe compatibility; this project is not affiliated with or endorsed by any of these companies.
