# Cue Reel

A VST3/AU plugin by **Tattsat Audio** (manufacturer code `Ttst`, plugin code `Cure`) that embeds a
video player inside a DAW. The default view displays the video frame matching the host's current
playhead position, with the loaded video's file path watermarked along the bottom edge, and emits
the video's audio track as the plugin's audio output. There is only ever one video loaded at a
time - selecting a new one (via the centre "Select Video" button, or "Change Video" once one is
already loaded) replaces it. The plugin window automatically resizes to match the loaded video's
aspect ratio. A toggleable "TIMELINE" panel along the bottom shows a read-only scrubber/playhead
view of the loaded video - there is no trim/reorder/delete.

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
`PluginProcessor::processBlock` requires the manual verification checklist below.

After any AU-affecting change, run:

```bash
auval -v aumu Ttst Cure
```

## Manual verification checklist

Run this for any change to `VideoEngine`, `FrameCache`, or `PluginProcessor::processBlock`.
Use the Standalone app for fast iteration, then confirm in a real DAW (Reaper recommended for
quick plugin rescans).

1. Select a video via the centre "Select Video" button — first frame displays in the Player
   view, the plugin window resizes to the video's aspect ratio, and the file path watermark
   appears along the bottom edge.
2. Press play — video and audio play together, roughly real-time.
3. Move the DAW playhead while stopped — the displayed frame updates to match (this is the
   core requirement: the plugin must always show the frame at the current playhead position).
4. Rapid scrub (drag playhead back and forth quickly) — no crash; brief silence is acceptable,
   audio glitches/clicks are not.
5. Loop region playback — clean restart at the loop boundary, no pop or frame flash.
6. Rewind to start / jump to a far position — re-seek completes correctly.
7. Open the TIMELINE panel and use its "Change Video" button to select a different video —
   clean replacement (playback restarts against the new file, no crash), and the window resizes
   again to the new video's aspect ratio.
8. Play forward with the TIMELINE panel open — it auto-scrolls to keep the playhead visible as
   it moves past the currently visible edge.
9. Save the DAW project, close it, reopen — the loaded video round-trips correctly from the
   plugin's saved state, including the window resizing to its aspect ratio on reopen.
10. Move or rename the referenced video file, then reload the project — the plugin shows a clear
    "file not found" state instead of crashing or failing silently.
