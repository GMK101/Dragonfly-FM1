# Dragonfly by GMK · Factory 32

A monophonic synth and generative 16-step sequencer for the **M-VAVE FM-1**. Build techno and tech house bass lines in a chosen key and scale. Swap the sound while the pattern plays, or keep the sound and change the groove.

**[Firmware downloads](https://github.com/GMK101/Dragonfly-FM1/releases)** · [Installation and backup](#installation) · **[Dragonfly FM-1 Player’s Manual](docs/Dragonfly-FM1-Manual.pdf)** · [Download the interactive PDF](https://github.com/GMK101/Dragonfly-FM1/raw/refs/heads/main/docs/Dragonfly-FM1-Manual.pdf)

Open the downloaded PDF to use the clickable panel map on page 3. Page 19 shows what each knob does in all five modes.

![Live controls showing the density and rhythm](lcd/lcd-live.png) ![Sequencer showing a scale-aware piano roll](lcd/lcd-seq.png)

**Try it offline.** Download the repository with **Code → Download ZIP**, extract it and open [Dragonfly.html](Dragonfly.html) in a desktop browser. Press **Play**. Try Deep House Bass with Night Shift at 126 BPM. Change Density to add or remove notes. Turn up Evolve to introduce variation on later passes.

**On the FM-1.** Press PLAY/STOP. Turn PRESETS to choose one of 32 sounds and ALGORITHM to choose one of 32 patterns. Press GLO for the four live controls or SEQ to edit individual steps. Edits on the instrument last until power-off or a reload.

[Panel reference](#fm-1-panel) · [Build for Ubuntu or WSL](#build-on-ubuntu-or-wsl) · [Mac setup](#mac-setup) · [Tests](#verification-and-next-steps) · [Dependencies](#independent-application-and-dependencies)

## Installation

**Back up your FM-1 before switching firmware.** Export your projects, sound banks and samples with your current firmware’s tools and keep a verified backup for this specific unit. Dragonfly cannot read other firmwares’ projects, banks or samples. It uses shared flash for system settings and may overwrite data. Reinstalling a firmware does not restore your work. Dragonfly’s own patch and pattern edits live in RAM and disappear when you power off.

1. On the [Releases page](https://github.com/GMK101/Dragonfly-FM1/releases), download `dragonfly-1.0.0.fwsc` and compare its SHA-256 with the one in the release notes. In Windows PowerShell, run `Get-FileHash .\dragonfly-1.0.0.fwsc` in your download folder. On Linux, run `sha256sum dragonfly-1.0.0.fwsc`.
2. Charge the **M-VAVE FM-1**, close other MIDI apps and connect it directly with a USB data cable. Start the FM-1 normally. Use an FM-1 updater that accepts a local `.fwsc` file. Select the FM-1 and the downloaded package. Check the model and filename before confirming. If the updater reports a mismatch, stop.
3. Keep power and USB connected through both restarts. Wait for the updater to finish. The Live screen should appear. Press **PLAY/STOP**, then turn **PRESETS** to change the sound. The expected USB product is `Dragonfly` and the full v1.0.0 identity is `FM-1_41010000`.
4. To switch back, use [The Firmware Hub](https://thefirmwarehub.com/) and choose **Back to official V15** under Official firmware. Restoring stock can overwrite all four sound banks. Restore your data separately from your backup.

For an example of a compatible updater, the [fm1-base installer](https://github.com/tidelands/fm1-base/blob/7bc43d485ee4bc3e2735f05beab88d5e897e4940/tools/fm1_install.py) supports normal USB MIDI updates. On a computer with native MIDI access, a checkout of that platform and its Python dependencies, run `python3 tools/fm1_install.py --info` in the platform directory first. Check the device, then run `python3 tools/fm1_install.py /path/to/dragonfly-1.0.0.fwsc` and review the prompt. A WSL build alone does not provide access to USB MIDI.

**If an update fails**, follow the [FM-1 rescue guide](https://thefirmwarehub.com/tools/rescue/) for what the device shows. A recovery flash via m-bootloader bypasses the normal update path. Do not interrupt a write to test recovery.

**Hardware status.** A previous development build ran on an FM-1. The exact v1.0.0 package still needs real-device checks from stock V15 and another custom firmware, a normal update away from Dragonfly, USB identity and recovery. The Firmware Hub has not reviewed this release.

## Build on Ubuntu or WSL

Use a normal user account in x86-64 Ubuntu. On Windows, open Ubuntu through WSL. From the repository root, build the versioned package with

```sh
python3 build-dragonfly.py --release 1.0.0
```

The launcher asks before installing missing Ubuntu packages, fetches pinned tools, verifies three AC79 SDK files, runs the tests and checks the package identity and loader. A new directory under `Dragonfly-builds/` holds the firmware, SHA-256 file, build log, metadata, display capture and reader dictionary. The launcher never communicates with an instrument.

For a development build, run `python3 build-dragonfly.py` without a version. This makes `dragonfly.fwsc` with ID `FM-1_4100`. The manual GitHub Actions workflow checks this development build. For releases, the platform appends two digits each for major, minor and patch to `FM-1_41`.

When changing [reader labels](src/words.tsv), copy the generated `web/words/<id>.json` from the build output to `src/<id>.json` on the default branch. Keep the older files available for installed versions. The [Hub card](fmhub.json) is separate from the generated platform metadata in `firmware.json`.

## Browser preview

The offline instrument includes a kick guide, local preset storage and MIDI export. Try Acid Bass with Acid Line A and set Drift to Wild. Toggle the kick guide to hear where the bass lands against a four-on-the-floor pulse.

## Sound and sequencing

Dragonfly takes inspiration from GMK Tech SynthPod. Changing a preset preserves the pattern. Loading a pattern preserves sound, tempo and transport. Generate changes the seed and clears manual overrides, leaving key, scale, timing and sound alone.

- Six styles cover Techno, Tech House, Acid, Minimal, Electro and Melodic. Feel sets Sparse, Groove or Busy at 5, 8 or 13 hits. Density fine-tunes the underlying 16-step grid. Short loops play only the active prefix. Edits take priority, and Chance can skip hits.
- Drift sets melodic movement. Wild adds occasional cutoff changes. Evolve varies unpinned steps on later cycles. At zero the grid repeats. Chance still rolls deterministically on each pass. Restart reproduces the same decisions when controls stay fixed.
- Each active step carries pitch, chance, one to four triggers, accent and a cutoff offset. A held pitch stays in the selected scale. Chromatic allows manual semitone placement and uses minor for generated lines. Swing delays alternate steps by up to half their duration. Rates are 1/8, 1/16 and 1/32. Pitch starts in octave 1, 2 or 3.
- Thirty-two mono patches use 18 oscillator mixes, a resonant two-pole low-pass filter, envelopes and saturation. P09-P24 start with scale-relative rhythmic templates. The remaining slots use selected generator settings. All templates and settings are original to Dragonfly. No VST3 code, preset bytes or song transcriptions are included. The browser and C implementations use matching pattern algorithms. Their audio arithmetic differs in precision.
- The browser saves sounds and patterns in separate lists in local storage. Moving the HTML file or changing browsers can make those saves unavailable. Export MIDI captures one traversal from the initial cycle at 480 ticks per quarter, including swing, gate, ratchets and accents. Every enabled step is included regardless of chance. The kick guide and audio effects stay out of the MIDI file.

The FM-1 app currently keeps edits in RAM. Its controls address the sequencer and one mono synth. VST preset import, user flash saves, external MIDI sync and live MIDI out, chords, live polyphony, the full oscillator matrix and stereo effects remain outside this version.

## The 240 x 240 FM-1 display

The instrument starts on **Live**. Turn K1 to set density. The large number is the generator target out of 16. Rests are short grey marks and taller bars carry accents. A shortened loop blanks the steps past its end. K2 sets Evolve, K3 sets Swing and K4 sets tempo.

Press **SEQ** to edit the same pattern as a piano roll while it plays. Press **GLO** to return to Live, or press **SEQ** again. Screen changes preserve the pattern and the clock. The upper left shows the selected step. The orange marker under the grid follows playback independently of the selected column.

1. Press one of the 16 white keys to select a step, counting from the left. Press that key again to turn the step on or off. The first press after entering SEQ only selects.
2. Turn K1 to move one scale degree per click. The octave uses eight rows in minor or major, six in minor pentatonic and thirteen in chromatic. The top row is the octave. An orange outline marks the selected pitch even on a rest.
3. K2 changes chance, K3 changes ratchets and K4 changes the cutoff offset. LFO toggles accent. Mint notes with a centre mark are accented. Blue notes are ordinary hits.

The C display is in `src/display.h`. It sends the LCD a maximum band of 240 x 122 pixels. During steady playback, a step change alone repaints only a 240 x 7 marker. A density adjustment alone redraws the 80 x 54 number and the rhythm strip. The five PNGs in `lcd/` are host renders made with the pinned platform graphics code and its Barlow fonts. Hardware brightness, contrast, performance and readability in stage lighting still need checking on a physical FM-1.

## Independent application and dependencies

The original Dragonfly application code is licensed under the [Mozilla Public License 2.0](LICENSE). The [third-party notices](THIRD_PARTY_NOTICES.txt) identify platform and board support revisions, SDK components and fonts with their licences. For the matching application source, download the source archive on the same [GitHub release](https://github.com/GMK101/Dragonfly-FM1/releases) as your package.

The synth generates its audio in code. The 32 factory patches are parameter sets and the 32 patterns use generator settings and original note templates. The package carries no sound samples, recordings or imported preset banks.

[Felucca](https://github.com/hugelton/Felucca) served as a design reference. Dragonfly is an independent application. The instrument, pattern logic, bank settings and interface are maintained here. The device build fetches [fm1-base](https://github.com/tidelands/fm1-base) as a separate dependency. That platform uses [felucca-bsp](https://github.com/hugelton/felucca-bsp) for low-level hardware support. The Felucca instrument application, its sounds, artwork and repository history are outside this project.

## FM1 Open compatibility study

The main application uses fm1-base. A separate experiment in `fm1-open/pod_cells.h` converts one generated cycle into the melodic step format defined in M-VAVE's [FM1 Open V14 instrument.h](https://github.com/m-vave/fm1_open/blob/main/app/instrument.h). It maps notes, rests, accent velocity and 25/50/75/100 percent chance. It accepts DX7, 303, Pluck and PSG source types and rejects drum or sampler tracks. It returns the length and writes only a caller-provided RAM buffer. It never writes to the device or changes an existing project.

This is a data conversion test. It uses the official default gate and leaves playback order, ratchets, locks, swing, patch conversion, real-time editing and the host UI to a future integration. To keep M-VAVE's synth and mixer, the next step would be a preview-only Generate action in the Open application. Compare the resulting notes in the Workbench, then consider applying them to a chosen melodic track with the official sequence API and undo support. The custom voice still needs the separate full application.

Reproduce the 256 mapping checks with a local checkout of M-VAVE's repository in a sibling folder named fm1_open. The Python helper extracts the two public declarations used by the test, so the check does not require linking the binary SDK.

```sh
python3 tools/check_open.py ../fm1_open/app/instrument.h .build/open
cc -std=c11 -O2 -I.build/open tests/open_cells.c -o .build/check-open
.build/check-open
```

## FM-1 panel

K1 through K4 refer to the four knobs labelled KNOB1 through KNOB4. SELECT is the scale knob. The separate SEL button is unused.

| Control | Action |
| --- | --- |
| PLAY/STOP, HOME | Start or stop, restart at the beginning |
| PRESETS, ALGORITHM | Choose sound, choose pattern |
| SELECT, keys, OCT −/+ | Choose scale, set root outside SEQ, transpose by octave |
| REC | Generate a new line, replacing edits |
| GLO | Live controls. K1 density, K2 evolve, K3 swing, K4 tempo |
| ARP | K1 style, K2 feel, K3 drift, K4 seed |
| EDIT | K1 length, K2 direction, K3 rate, K4 gate |
| FX | K1 cutoff, K2 resonance, K3 decay, K4 drive |
| SEQ | Open the piano roll or return to Live. The 16 white keys select and toggle steps. K1 pitch, K2 chance, K3 ratchet, K4 cutoff offset. LFO toggles accent. |
| ENV | Additional shortcut to the same step editor |

## Mac setup

Clone or extract the repository in a writable folder. **The standalone preview needs no development tools.** For the C project, the pinned setup supports native Apple silicon macOS and x86-64 Linux. For an Intel Mac, use an x86-64 Linux environment for the full build. On an Apple silicon Mac, use a native Terminal window. Install Apple's command line tools with `xcode-select --install` if absent. Run these commands from the folder containing this README.

```sh
sh mac-build.sh check
sh mac-build.sh preview
```

Check only reports prerequisites. Preview downloads [fm1-base](https://github.com/tidelands/fm1-base/tree/7bc43d485ee4bc3e2735f05beab88d5e897e4940), its submodule and the build dependencies into the project, runs the tests, then builds the C host simulator and browser emulator. It prints the local server command. Open [the emulator](http://127.0.0.1:8080/) after starting that server. This second preview exercises the actual C application and panel layout.

For the device build, install and start [Docker Desktop for Mac](https://docs.docker.com/desktop/setup/install/mac-install/) or a Podman machine that supports Linux amd64 containers. The project fetches the pinned JieLi Linux tools and AC79 SDK files. A separate Linux installation is unnecessary on Apple silicon.

```sh
sh mac-build.sh firmware
```

This reruns the preview build first. If all upstream checks pass, the expected package is `src/build/dragonfly.fwsc`. The script has no install or flash step. This Mac path makes a development build. For the versioned package, use the Ubuntu command above. The Mac build has not been verified on hardware.

## Verification and next steps

To regenerate the tables and HTML and compare the C and JavaScript engines, run these commands from the repository root on Linux or macOS with Python 3.9+, Node.js 18+ and a C11 compiler. These checks run offline.

```sh
python3 tools/build.py
mkdir -p .build
cc -std=c11 -O2 tests/check.c -o .build/check
cc -std=c11 -O2 tests/factory.c -o .build/factory
.build/check
.build/factory
node tests/parity.js .build/check
node tests/playback.js
```

The native screen test checks every text box and LCD transfer against the actual platform dimensions. It compares 1,200 incremental control changes with full redraws. The Windows run used MSVC, Pillow 12.2 with RAQM, the pinned font generator and the platform renderer. After the Mac or Linux setup above, reproduce the captures from the project root with the following commands. The output folder receives PPM files. Run this in a development copy because the capture names are reused.

```sh
base=.build/fm1-base
mkdir -p .build/lcd
"$base/.venv/bin/python" "$base/tools/gen_font.py" .build/lcd/felucca_font.h
cc -std=c11 -O2 -DPLAT_HOST -I"$base/include" -I"$base/device" -I.build/lcd tests/lcd.c -o .build/lcd/render
(cd .build/lcd && ./render)
```

Windows host checks used MSVC in C11 mode and Node 24. They cover 137,088 pattern cases, 9,073 exact C/JS comparisons, transport timing, a mock FM-1 panel using the upstream plat.h header, 672 factory comparisons, and all 1,024 sound/pattern combinations at both 44.1 and 48 kHz. The local Edge check verified the audio worklet, generation, lane changes, independent sound and pattern recall, MIDI creation, start and stop. The mock display checks bounds using approximate font widths. It cannot measure hardware audio load or verify the physical LCD.

- Edit `banks.json` for the patch and pattern bank, then run `python3 tools/build.py` to regenerate the C bank and standalone HTML. The field order is in that script. The fifth numeric sound value selects the oscillator mix. The last pattern value selects a groove, with zero for pure generation. The 16 cells of each groove use r, s, t, q, f, x, v and o for scale degrees from the root to its octave. Uppercase adds an accent. A dot gives the generator a position to fill if density rises. REC, a style turn or a seed change releases the groove. Regenerate both banks.h and grooves.h with the same build command.
- The real-time C code lives in `src/engine.h`, `src/voice.h` and `src/pattern.h`. The panel adapter is `src/app.c`. Keep the matching JavaScript in `web/` in step when changing the engine. Re-run parity after generator changes.
- Before any hardware trial, identify the installed firmware, export the existing sounds, projects and samples separately, and verify recovery for that unit. The [official workbench](https://open.m-vave.com/fm1-workbench) warns that a return to stock V15 overwrites all four sound banks. Check [the FM-1 recovery notes](https://fm1-dev.github.io/wiki/Recovery.html) first.
- [M-VAVE FM1 Open](https://github.com/m-vave/fm1_open) supplies a binary device engine. The [maintainer's SDK clarification](https://github.com/m-vave/fm1_open/issues/3) explains the limit on custom native engines. This project uses the [community platform](https://github.com/tidelands/fm1-base) so the audio callback is ours.
