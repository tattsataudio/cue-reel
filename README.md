# VidVST

A VST3/AU plugin by **Tattsat Audio** (manufacturer code `Ttst`, plugin code `Vvst`) that embeds a
video player inside a DAW. The default view displays the video frame matching the host's current
playhead position. A toggleable filmstrip panel (top-right "Edit" button) lets you queue multiple
video clips back-to-back via "Add Clip..." and shows a read-only, auto-scrolling view of the
sequence and the current playhead position - there is no trim/reorder/delete. The plugin emits the
active clip's audio track as its audio output.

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
cmake --build --preset macos-arm64-debug --target VidVST_Standalone VidVST_VST3 VidVST_AU
```

**The first build takes 10–30+ minutes.** It clones JUCE and builds FFmpeg from source
(`./configure && make`, full codec set: `--enable-gpl --enable-nonfree --enable-version3`).
This is expected — it is not a hang. Subsequent builds are fast since FFmpeg is only rebuilt
if its source changes.

Build artifacts land in:

```
build/VidVST_artefacts/Debug/Standalone/VidVST.app
build/VidVST_artefacts/Debug/VST3/VidVST.vst3
build/VidVST_artefacts/Debug/AU/VidVST.component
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
auval -v aumu Ttst Vvst
```

## Manual verification checklist

Run this for any change to `VideoEngine`, `FrameCache`, or `PluginProcessor::processBlock`.
Use the Standalone app for fast iteration, then confirm in a real DAW (Reaper recommended for
quick plugin rescans).

1. Add a clip via the filmstrip panel's "Add Clip..." button — first frame displays in the
   Player view.
2. Press play — video and audio play together, roughly real-time.
3. Move the DAW playhead while stopped — the displayed frame updates to match (this is the
   core requirement: the plugin must always show the frame at the current playhead position).
4. Rapid scrub (drag playhead back and forth quickly) — no crash; brief silence is acceptable,
   audio glitches/clicks are not.
5. Loop region playback — clean restart at the loop boundary, no pop or frame flash.
6. Rewind to start / jump to a far position — re-seek completes correctly.
7. Add a second clip, play across the cut into it — clean transition, no doubled or dropped
   frames.
8. Play forward with the filmstrip panel open — it auto-scrolls to keep the playhead visible as
   it moves past the currently visible edge.
9. Save the DAW project, close it, reopen — clip list and order round-trip correctly from the
   plugin's saved state.
10. Move or rename a referenced video file, then reload the project — the plugin shows a clear
    "file not found" state instead of crashing or failing silently.
