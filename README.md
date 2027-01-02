<p align="center">
  <a href="https://github.com/60cycle"><picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/60-cycle-logo-light.svg">
    <img src="docs/60-cycle-logo-dark.svg" alt="60 Cycle" width="200">
  </picture></a>
</p>

<h1 align="center">Echo Dock</h1>

<p align="center">
  <b>Runs the original ToneCore Echo Park DSP program on an emulated DSP56364.</b><br>
  VST3, Audio Unit and standalone app for Windows, macOS and Linux. Bring your own firmware.
</p>

<p align="center">
  <a href="https://github.com/60cycle/echodock/releases/latest"><img src="https://img.shields.io/github/v/release/60cycle/echodock?color=b87718" alt="Latest release"></a>
  <a href="#legal"><img src="https://img.shields.io/badge/license-AGPL--3.0-b87718" alt="License: AGPL-3.0"></a>
  <a href="https://ko-fi.com/patrickiel"><img src="https://img.shields.io/badge/Ko--fi-support-b87718?logo=ko-fi&logoColor=white" alt="Support on Ko-fi"></a>
</p>

A VST3 / Audio Unit / standalone plugin that runs the DSP program of a ToneCore Echo Park module on an emulated DSP56364. It doesn't model the delay: the delay line, filters, saturation and modulation are the original code.

**Echo Dock needs one more file before it echoes: the Echo Park's firmware** (a 64 KB `.bin`, also called a flash dump or ROM). It isn't included and the plugin never downloads it: you read it from your own module's flash chip and add it once. See [Add your firmware](#add-your-firmware).

![Echo Dock: a green pedal with its knobs, switches and a treadle as the footswitch](docs/echodock.png)

## What it needs

- **Windows** 10 or 11, 64-bit
- **macOS** 10.15 or later, Apple Silicon or Intel
- **Linux** x86-64, glibc 2.35+ (Ubuntu 22.04, Debian 12, Fedora 36 or newer)

The interface uses the system web view (WebView2 on Windows, `libwebkit2gtk-4.1` or `-4.0` on Linux). Without it the plugin still works, with a plainer window.

## Install

Copy the plugin to your plugin folder:

| | VST3 (`Echo Dock.vst3`) | Audio Unit (`Echo Dock.component`) |
|---|---|---|
| Linux | `~/.vst3` | |
| Windows | `C:\Program Files\Common Files\VST3` | |
| macOS | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/Components` |

Or run the standalone `Echo Dock` app.

On macOS the plugin is unsigned. Allow it once after copying (same for the `.component` or `.app`):

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Echo\ Dock.vst3
```

## Add your firmware

Until it has the firmware, the plugin shows *One more step: add the firmware* and passes your signal through dry.

1. **Have the file**: a read of the Echo Park's flash chip, firmware 1.02. It is a `.bin` of 64 KB (65,536 bytes); a `.zip` with the `.bin` inside works as it is.
2. **Add it**: drop it onto the plugin, or click **Choose the file…** (or **Add firmware…** in the settings, behind the gear at the top right).

Only known firmware is accepted; the plugin checks this SHA-256:

| Version | SHA-256 of bytes 0..3294 |
|---|---|
| 1.02 | `e886a61d6d5497f89530c06dc968f0bbf543d52e95f6fc1c5dcda6ac55554f45` |

You do this once: the file is copied to `~/.config/EchoDock` (Linux), `%APPDATA%\EchoDock` (Windows) or `~/Library/EchoDock` (macOS). Projects save the controls, never the firmware.

### Reading the chip

The DSP program is in an **SST25VF512** (8-pin SPI flash, 64 KB) on the module's board. Open the module and read the chip with an SPI programmer (CH341A, TL866, T48…), using a test clip or with the chip off the board. Save it as `.bin`. Reading doesn't change the chip.

If the file is refused, the message says why:

| Message | Meaning |
|---|---|
| *Not the Echo Park firmware* | A different file: wrong size or kind. |
| *…but it is damaged (checksum mismatch)* | Right kind, bad bytes: read the chip again (check the chip type and clip contact), or copy the file again. |
| *…a version Echo Dock doesn't know yet* | Reads fine but its SHA-256 isn't listed above: a bad read, or an untested firmware version. Please open an issue with the SHA-256 shown. |

## Using it

The module's own:

- **Mix**, **Repeat**, **Time**, **Mod**. Mix brings the echo in gently (12 dB under the dry signal at the middle); above the middle the dry fades out, until only echo remains.
- **Function**: Normal, Tap 8th triplet, Tap dotted 8th, Slap, Swell, Sweep, Ducking, Multi 1, Multi 2, Ping Pong, Reverse.
- **Model** (Tape, Digital, Analog) and **Trails** switches.
- **Footswitch** (the treadle) turns the effect on and off, and says which. In bypass the dry signal always passes.
- **Light**: green while the effect is on, amber flashes in bypass. It flashes at the delay time.
- **TAP** sets the tempo: two taps set it, further taps within 3 s are averaged in. Turning Time takes over again. The delay time shows between Time and TAP, marked *tap* when tapped.
- Knobs: drag up/down, Shift for fine control, double-click for the middle. The arrow keys work too, after Tab.

Not on the module:

- **Tape tuning** (button in the bar): five sliders for the Tape model's wander, which the module sets by itself. Wow depth and wow time are the slow drift of the delay time, flutter depth and flutter time the fast one, and glide is how fast the delay time moves to each new value. The depths are what Mod at the maximum gives; less Mod gives less. They start at this project's settings (the wow measured from a real module), are saved with the project and can be automated. Drag sideways, Shift for fine control, double-click for the default. Which values the wander takes, and on which side, is the DSP program's own and cannot be set.

Changing function or model restarts the delay line: existing echoes fade out and new ones start (after about 40 ms when the feedback loop changes).

### Stereo

| Functions | Echoes | Max time |
|---|---|---|
| Normal, Sweep, Ducking | true stereo | 2.235 s per side |
| Multi, Ping Pong | mono-summed, dry stays stereo | 2.5 s by tap |
| Reverse | mono-summed, dry stays stereo | 2.235 s |
| Swell | mono-summed, dry included | |

A mono input feeds both sides. So does a stereo input with one side silent (below -80 dBFS for half a second, e.g. a guitar on input 1); a signal on that side brings it back at once, and a true stereo source is never altered. A mono output is the sum of both sides at full echo level.

## Updates

Echo Dock tells you when a newer version is out: *Update x.y.z* appears in the bar. Click it to open the release page in your browser, then download and install it as the first time. Click × to skip that version; you hear about the next one. Nothing is downloaded or installed by itself.

To find out, Echo Dock asks GitHub for the latest release, at most once a day and only while its window is open. The request contains nothing but the installed version. What it found is kept in `update.json`, next to `flash.bin`. To turn the check off, put `"check": false` in that file, for example `{ "check": false }`. On Linux the check needs libcurl, which nearly every system has; without it there is no check.

## The note about Ko-fi

Echo Dock is free. Once you have used it on 7 different days, a small note in the corner asks if you'd like to support it on Ko-fi. It comes at most once in 30 days and 3 times in all, and never again after *No thanks* or a visit to Ko-fi. Redbean and Box4 share the count and your answer, so you aren't asked by each of them. They are kept in `support.json`, in the folder `60 Cycle` in your application data folder, and nothing is sent anywhere. To turn the note off beforehand, put `{ "ask": false }` in that file.

## Limits

- The module has two programs. Echo Dock runs the **DSP program** from the flash. The **controller program**, in the module's P89LPC935 microcontroller, hasn't been read, so Echo Dock has its own (`core/controller.cpp`).
- Parameter units were measured on the emulated DSP (`dumps/NOTES.md`); ranges come from the owner's manual (Time 53 ms–2.235 s, tap up to 2.5 s, Slap 10–150 ms). The Mod knob on all three models, the Sweep function, the Mix knob's echo level and Tape's and Analog's filters were measured from recordings of a real module, at the knob positions recorded. The rest (the other functions' settings, the curves between the measured points, the saturation) is tuned by ear and won't match a real module exactly. A log of the SHI bus between a real module and its dock would settle them.
- Latency is about 0.8 ms (37 samples at 48 kHz): the two sample rate conversions and the dock's own 12 frames. It is reported to the host.
- In bypass, and in silence once the last echo is gone, the emulated DSP rests after about 6 s and uses almost no CPU. It wakes with the first sample that needs it. With Repeat near its maximum the echoes never die out, so it keeps running.

## Building

Requires CMake ≥ 3.22, a C++17 compiler, and on Linux the WebKitGTK 4.1, GTK 3 and libcurl dev packages.

```
git clone --depth 1 --branch 8.0.15 https://github.com/juce-framework/JUCE third_party/JUCE8
git -C third_party/JUCE8 apply ../../plugin/patches/juce8-linux-webview.patch
git clone https://github.com/dsp56300/dsp56300 third_party/dsp56300
git -C third_party/dsp56300 checkout 5694221
git -C third_party/dsp56300 submodule update --init --recursive
git -C third_party/dsp56300 apply ../../sim/patches/dsp56300-dl4.patch
cmake -S plugin -B plugin/build -DCMAKE_BUILD_TYPE=Release
cmake --build plugin/build -j --target EchoDock_VST3 EchoDock_Standalone
```

Output goes to `plugin/build/EchoDock_artefacts/Release/` (on macOS also target `EchoDock_AU`).

Tests and command-line tools (`sim/` needs only dsp56300):

```
cmake -S sim -B sim/build -DCMAKE_BUILD_TYPE=Release && cmake --build sim/build -j
python3 -I tools/check.py <flash.bin>                          # controller + DSP checks
cmake --build plugin/build --target echodocktest && plugin/build/echodocktest <flash.bin>   # processor
sim/build/render <flash.bin> --model tape --time 0.4 --repeat 0.6 --out out.wav       # listen
```

## Layout

| Path | Contents |
|---|---|
| `core/` | The dock (DSP56364 on dsp56300), flash image check, controller |
| `plugin/` | JUCE plugin: audio, resampling, input sensing, flash library, WebView editor |
| `sim/` | CLI tools: `probe` (DSP with hand-set parameters), `render` (DSP with the controller) |
| `ui/index.html` | Editor page; open in a browser to preview (`?demo`, `&about`) |
| `tools/` | Analysis and check scripts |
| `dumps/NOTES.md` | Flash layout and DSP parameter map (images and extracts stay out of the repo) |
| `docs/` | README screenshot |

To redo the screenshot, serve `ui/` (e.g. `python3 -m http.server 8765` inside it) and run:

```sh
google-chrome --headless=new --hide-scrollbars --force-device-scale-factor=2 --window-size=1000,738 \
  --screenshot=docs/echodock.png "http://127.0.0.1:8765/index.html?demo"
```

## Legal

- **License:** Copyright © 2026 Patrick Demichiel. The code here is free software under the GNU General Public License, version 3 or later ([LICENSE](LICENSE)). A built plugin also contains JUCE 8 (AGPLv3) and dsp56300 (GPLv3), so binaries are distributed as a whole under the GNU Affero General Public License, version 3 ([LICENSE-AGPL-3.0](LICENSE-AGPL-3.0)). There is no warranty.
- **Source code:** https://github.com/60cycle/echodock. Changes to dsp56300 are in `sim/patches/`, to JUCE in `plugin/patches/`.
- **Third-party components:** listed in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). If you pass a binary on, include its `licenses` folder; `plugin/collect-licenses.sh <folder>` creates it.
- **Firmware:** none is included or downloaded. The firmware is © its owner; use an image read from a module you own.
- **Trademarks:** Line 6, ToneCore and Echo Park are trademarks of Yamaha Guitar Group, Inc., named here only to say which firmware the plugin runs. Echo Dock is an independent project, not affiliated with or endorsed by Yamaha Guitar Group or Line 6. VST is a registered trademark of Steinberg Media Technologies GmbH.

## 60 Cycle

Echo Dock is part of [60 Cycle](https://github.com/60cycle): free audio plugins and guitar rigs. Its siblings run original firmware too:

- [Redbean](https://github.com/60cycle/redbean): a guitar amp modeler, from the PODxt firmware.
- [Box4](https://github.com/60cycle/box4): a delay, a modulation and a filter pedal, from the DL4, MM4 and FM4 firmware.
