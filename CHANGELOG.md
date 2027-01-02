# Changelog

What changed for people who use Echo Dock, newest first. Each release has one section, `## <version> (<date>)`;
its text becomes the release notes.

## 0.6.1 (2027-01-02)

- Fixed: *Update* in the bar could open the page of an older release when two came out close together. It now always opens the newest one.
- Nothing else changes. Your projects open with the same settings and sound the same.

## 0.6.0 (2027-01-02)

- The panel is easier to read: the delay time and TAP are now right under Time, Trails is under the function knob, and each name is clearly next to its own control.
- The Model and Trails switches can be dragged, as well as clicked.
- The treadle is about a third shorter, so the window takes less height.
- The same top bar, settings and About panel as in Redbean and Box4, its siblings from 60 Cycle. The gear at the top right opens the settings: *Add firmware…* and *About* are there now.
- *About Echo Dock* also shows the version, and links to the project, its releases and its issues.
- After 7 days of use, a small note in the corner asks if you'd like to support the project on Ko-fi. *Later* puts it off for 30 days, *No thanks* ends it for good, also in Redbean and Box4.
- Your projects open with the same settings and sound the same.

## 0.5.1 (2026-12-31)

- Fixed on macOS: Echo Dock crashed the host as soon as the firmware was added, and again each time a project with it was opened. If you use a Mac, replace the version you have with this one.
- Nothing changes on Windows and Linux. Your projects open with the same settings and sound the same.

## 0.5.0 (2026-12-29)

- Much lighter on the CPU: about a third of what 0.4.0 needs while you play.
- In bypass, and in silence once the last echo is gone, Echo Dock rests after about 6 seconds and then uses almost no CPU. It wakes with the first sound. The modulation stands still while it rests, and goes on from there. With Repeat near its maximum the echoes never end, so it keeps running.
- It loads faster.
- A new look: the pedal is drawn with a treadle as its footswitch, which says *On* or *Bypassed*. A light flashes at the delay time, green while on and amber in bypass. The window opens larger and can still be resized.
- Every control of the pedal works from the keyboard: Tab to a control, then the arrow keys for a knob.
- Your projects open with the same settings and sound the same.

## 0.4.0 (2026-12-20)

- New users are told what is missing: until the firmware is added, Echo Dock shows *One more step: add the firmware*, with what the file is and how to add it. If a file is refused, the reason stays on screen: not the firmware, damaged, or a version not known yet.
- Echo Dock tells you when a newer version is out: *Update* in the bar opens its release page, × skips that version. Nothing is downloaded or installed by itself. It asks GitHub at most once a day, only while an Echo Dock window is open; the README says how to turn it off.

## 0.3.2 (2026-12-20)

- Much less latency: Echo Dock now adds about 0.8 ms (37 samples at 48 kHz), where it added 7.3 ms (349 samples). It held back a buffer of sound that it never needed. Playing through it live feels more direct, and the host has less to compensate for.
- The latency is still reported to the host, so nothing moves in a project you already have.

## 0.3.1 (2026-12-19)

- Echo Dock's maker is now "60 Cycle": hosts that sort plugins by maker list it there instead of under "patrickiel".
- On macOS the plugin has a new identity (bundle ID), so the host may see it as new and rescan it. If Echo Dock shows up twice, delete the old copy from your plugin folders and rescan. Projects that use it still open with their settings.

## 0.3.0 (2026-12-10)

Measured from nine recordings of a real module:

- Mod works as on the module. It does little up to the middle and a lot past it: Digital's chorus now reaches 29 ms (it had 6) and is slower, Analog's vibrato 7 ms (it had 1.5), and on Digital the two sides move differently, as they do on the module. Tape keeps a little wow with Mod at the minimum.
- Sweep is the module's: a much wider and faster filter that wanders between the two sides (about every 1.3 s, on Tape 1.6 s), narrower and louder on Tape and Analog.
- Mix brings the echo in more gently: at the middle it is 12 dB under the dry signal, where it used to be as loud. New instances start with Mix at the middle.
- Analog's repeats lose more of their highs.
- Tape's echo is darker above 3 kHz (6 dB less at 8 kHz).
- New: Tape tuning, opened from the bar. Five sliders for what the pedal has no knobs for: the depth and the hold time of Tape's wow and of its flutter, and how fast the delay time glides to each new value. They start at the measured settings, are saved with the project and can be automated.
- Hosts that sort plugins by maker now list Echo Dock under "patrickiel" instead of "Echo Dock Project".
- Projects saved with an older version open with the same knob settings but sound different: the echo is quieter below the maximum of Mix, and Mod is weaker below the middle and stronger above. Check Mix and Mod in them.

## 0.2.0 (2026-12-09)

- Tape sounds like a real module's: thinner repeats with less of their highs cut, and a deep, slow wow that sets the echo on one side and every few seconds may throw it to the other with a pitch swoop. Measured from a recording of a real module.
- Mod goes deeper on Digital (chorus) and Analog (vibrato), after a real module's owner found it far too shallow.
- Projects saved with 0.1.0 open as before, with the same knob settings, but Tape, Digital and Analog sound different, so check the Mod and Repeat knobs in them.

## 0.1.0 (2026-12-08)

- First release: the ToneCore Echo Park module's DSP program as a VST3, an Audio Unit (macOS) and a standalone app, with the module's controls: Mix, Repeat, Time and Mod, the function knob, the Tape / Digital / Analog switch, Trails, tap tempo and the footswitch.
- You add the image read from your own module's SPI flash chip; none is included.
- The knob curves and the Tape, Digital and Analog settings are this project's own, tuned by ear: the module's controller program has not been read.
