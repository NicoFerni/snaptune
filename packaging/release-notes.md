Real-time pitch correction: VST3, Audio Unit and a standalone app for macOS (universal, Apple Silicon + Intel), VST3 and a standalone app for Windows (64-bit), and VST3, LV2 and a standalone app for Linux (64-bit).

### What's fixed in 2.6.1

A stability update. Nothing about the sound changes.

- **Tuning no longer stops after a glitch upstream:** one broken sample (NaN or Inf) from a plugin before SnapTune, or from the DAW, used to turn the correction off until you reopened the project. The voice kept playing, but untuned. SnapTune now ignores the bad sample and keeps tuning.
- **No more crash or noise from a broken automation value or session:** if a knob received an invalid value from automation or a damaged session, SnapTune could output noise or, on Windows and Intel Macs, crash the DAW. It now uses the knob's default value instead.
- **Safer to close on Windows:** SnapTune releases its fonts when its window closes, not while Windows unloads the plugin. Some DAWs could crash or hang on exit because of this.
- **No freeze on a slow network:** removing SnapTune or closing its window while it was checking for updates on a slow connection could freeze the DAW for a few seconds. The check is now cancelled right away.
- **Saving while the window is open:** a DAW that saves the session in the background while the window is open can no longer clash with the window's own settings.

### What's new in 2.6

- **No more bend at the start of notes:** when the voice dipped briefly, as it often does after a consonant, and then came back on its own, the correction could push it past the note by up to almost a semitone. The tuned voice now stays between the pitch you sang and the target note. Vibrato and the glide between notes work as before.
- **MIDI notes on time in Studio:** with **MIDI notes** on, a new MIDI note used to take effect about 25 ms before the audio it belongs to, so the end of the previous note was pulled toward it. Now the switch lines up with the audio.
- **Type a knob's value:** double-click a knob to type its value, such as `35 ms` or `+1.5 st`, or the word it shows at its lowest setting, such as **Hard** or **Auto**. Press Enter or click elsewhere to apply it, or Esc to cancel. To reset a knob to its default, Alt-click it (Option-click on a Mac). This used to be a double-click.

Sessions saved with earlier versions open as before.

### Install on macOS

1. Download **SnapTune-…-macOS.pkg** below and open it.
2. The installer isn't notarized by Apple yet, so macOS blocks it the first time:
   - **macOS 15 or later:** click **Done**, then go to **System Settings > Privacy & Security**, scroll down and click **Open Anyway**.
   - **macOS 11 to 14:** right-click the .pkg and choose **Open**.
3. Follow the installer, then restart your DAW and rescan plugins (FL Studio: **Options > Manage plugins > Find installed plugins**).

Prefer copying files yourself? **SnapTune-…-macOS.zip** has the bundles and an INSTALL.txt.

### Install on Windows

1. Download **SnapTune-…-Windows-Setup.exe** below and run it.
2. The installer isn't code-signed yet, so SmartScreen may say "Windows protected your PC": click **More info > Run anyway**.
3. Restart your DAW and rescan plugins.

The VST3 goes to `C:\Program Files\Common Files\VST3`. **SnapTune-…-Windows.zip** has the same files for a manual install.

### Install on Linux

1. Download **SnapTune-…-Linux.tar.gz** (x86_64) or **SnapTune-…-Linux-arm64.tar.gz** (64-bit ARM) below and unpack it.
2. In a terminal, in the unpacked folder, run `./install.sh`. It installs for your user, no sudo: the VST3 in `~/.vst3`, the LV2 in `~/.lv2`, and the standalone app in `~/.local/bin` with an entry in the applications menu.
3. Restart your DAW and rescan plugins.

Needs glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36 or later). INSTALL.txt in the tarball says how to install by hand or for every user.

See the [README](https://github.com/NicoFerni/snaptune#readme) for the controls and how it works.
