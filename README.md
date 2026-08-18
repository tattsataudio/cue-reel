# Cue Reel

![Cue Reel (Standalone)](Assets/Screenshots/standalone.png)

A VST3/AU plugin by **Tattsat Audio** that plays a video file in sync with your DAW's timeline -
load a video, and the plugin always shows the frame matching the playhead's current position,
while feeding the video's audio track out as the plugin's audio output. It's built for scoring
and sound design work: with the video living inside the DAW as a synced instrument track, you
can compose, record, and mix against picture without juggling a separate video player and
fighting to keep it in sync. This matters most in DAWs with no built-in video playback at all -
Ableton Live, Bitwig Studio, FL Studio, Reason, and LUNA among them - where scoring to picture
otherwise means running a separate video player alongside the DAW and manually keeping the two
in sync by hand.

Built with [JUCE](https://juce.com) and [FFmpeg](https://ffmpeg.org). macOS only for v1
(VST3, AU, Standalone; arm64).

## License

GPLv3 — see [LICENSE](LICENSE). This project links JUCE under its GPL tier and FFmpeg built with
`--enable-gpl --enable-nonfree`, so the whole project must remain GPL-licensed and redistributable
in source form. See [CLAUDE.md](CLAUDE.md) for the reasoning and constraints this places on the code.

## Prerequisites

```bash
brew install nasm pkg-config cmake ninja
```

Xcode (full install, not just Command Line Tools) is required for AU/VST3 code signing steps and
`auval`.

## Building

```bash
cmake --preset macos-arm64-debug
cmake --build --preset macos-arm64-debug --target CueReel_Standalone CueReel_VST3 CueReel_AU
```

**The first build takes 10–30+ minutes.** It clones JUCE and builds FFmpeg from source
(`./configure && make`, full codec set: `--enable-gpl --enable-nonfree --enable-version3`).
This is expected — it is not a hang. Subsequent builds are fast since FFmpeg is only rebuilt
if its source changes.

Build artifacts land in:

```
build/CueReel_artefacts/Debug/Standalone/Cue Reel.app
build/CueReel_artefacts/Debug/VST3/Cue Reel.vst3
build/CueReel_artefacts/Debug/AU/Cue Reel.component
```

`COPY_PLUGIN_AFTER_BUILD` is enabled, so VST3/AU builds are also copied to the standard
`~/Library/Audio/Plug-Ins/{VST3,Components}/` locations automatically.

## Testing

Pure-logic unit tests (`Tests/`) run via the Standalone binary's built-in `juce::UnitTestRunner`
integration — see `Tests/CMakeLists.txt`. There is no automated test for the real-time
decode/audio path (not practically unit-testable); any change to `Source/VideoEngine/` or
`PluginProcessor::processBlock` requires manual verification in the Standalone app and a real
DAW (Reaper recommended for quick plugin rescans).

After any AU-affecting change, run:

```bash
auval -v aumu Ttst Cure
```
