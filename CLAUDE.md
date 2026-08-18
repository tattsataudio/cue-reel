# Cue Reel — CLAUDE.md

## What this project is

A macOS VST3/AU/Standalone plugin (JUCE + FFmpeg) by Tattsat Audio that displays the video frame
at the DAW's current playhead position and emits the video's audio track as plugin audio output.
There is only ever one video loaded at a time - selecting a new one (via the centre "Select
Video" button, or "Change Video" on the toggleable TIMELINE panel once one is already loaded)
replaces it. The plugin window auto-resizes to the loaded video's aspect ratio, and the video's
file path is watermarked along the bottom edge of the frame. The TIMELINE panel (toggled via a
top-right button on the default player view) shows a read-only scrubber/playhead view of the
loaded video - there is no interactive editing (no trim/move/reorder/delete), and no concept of
multiple clips or a queue.

## License

GPLv3. JUCE is used under its GPL/open-source tier (no commercial JUCE license). FFmpeg is built
with `--enable-gpl --enable-nonfree --enable-version3` (full codec set). Because of this:

- **Never** add or link a proprietary/closed-source dependency.
- **Never** suggest a commercial-JUCE-only module or API.
- The whole project's source must remain GPL-compatible and redistributable in source form.

## Real-time audio thread rules (non-negotiable)

`PluginProcessor::processBlock()` and anything it calls must **never**:

- allocate memory (no `new`, no `juce::String` construction, no STL container growth, no
  `juce::Image` creation)
- lock a mutex/`CriticalSection` that the decode thread or message thread also hold for
  non-trivial durations
- call any FFmpeg function directly (all FFmpeg calls belong on the decode thread only)
- touch any `juce::Component` or other GUI object

The **only** audio-thread ↔ decode-thread communication is:

- the audio thread writes an atomic `targetTimelineSeconds` once per block
- the audio thread reads from the lock-free audio ring buffer in `FrameCache`

On any cache miss, output silence for that block — **never** block waiting for decode. If you
touch `FrameCache` or `VideoEngine`, re-read this section before changing anything.

## Threading model quick reference

| Thread | Responsibilities | Forbidden |
|---|---|---|
| Audio thread (`processBlock`) | Read host position → atomic store target position; pull from audio ring buffer or output silence on miss | malloc, locks, FFmpeg calls, GUI calls |
| Decode thread (`VideoEngine`'s internal thread) | Poll target position; seek/decode via FFmpeg; write audio ring buffer + video double-buffer; read a locked `ClipTimeline` snapshot (low frequency) | touching JUCE GUI components directly |
| Message thread (UI) | Paint latest video frame (lock-free atomic index read); handle TIMELINE toggle / `FilmstripPanel` input (Select/Change Video, zoom, auto-scroll); mutate `ClipTimeline` via `addClip` only (locked, low frequency) | any FFmpeg decode call; blocking on the decode thread |
| Thumbnail worker thread (`ThumbnailGenerator`'s internal thread) | Dequeue thumbnail requests (clip file + timestamp) from the message thread; seek/decode via its own dedicated `VideoDecoder` instance; publish decoded images back to the message thread via `juce::MessageManager::callAsync` | touching JUCE Components directly; sharing a `VideoDecoder` instance or open file handle with `VideoEngine`'s decode thread; blocking the message thread |

Do not add new threads without updating this table. See `Source/VideoEngine/` for the full design.

## Build

First build fetches JUCE (git, pinned tag) and builds FFmpeg from source
(`./configure && make`, full codec set) via `ExternalProject_Add` — this takes **10–30+
minutes** on first configure/build. This is expected, not a hang. Requires `nasm` and
`pkg-config` on the host (`brew install nasm pkg-config`).

```bash
cmake --preset macos-arm64-debug
cmake --build --preset macos-arm64-debug
```

Artifacts land in `build/CueReel_artefacts/Debug/{Standalone,VST3,AU}/`.

## Testing approach

- Pure-logic unit tests (`ClipTimeline` time-mapping math, `FilmstripLayout` bounds/grid math)
  live in `Tests/` using `juce::UnitTestRunner` — run these for any `EditModel` change.
- There is no automated audio-thread/decode-thread integration test (real-time + FFmpeg decode
  timing isn't practically unit-testable); changes to `VideoEngine`/`FrameCache`/`processBlock`
  require **manual** verification in the Standalone app and at least one real host (Reaper
  recommended for fast rescans). See the checklist in [README.md](README.md).
- Run `auval -v aumu Ttst Cure` after any AU-affecting change.

## JUCE Component / painting conventions

- Coordinates are top-left origin, component-local, in logical pixels — JUCE handles the Retina
  backing scale internally; don't hand-scale for DPI.
- Prefer `juce::FlexBox`/`juce::Grid` for general dynamic UI layout (e.g. `FilmstripPanel`'s
  top bar) over manual `setBounds()` math. `FilmstripComponent`'s filmstrip is the deliberate
  exception: each clip's width is data-driven (proportional to trimmed duration via
  `FilmstripLayout::computeAbsoluteClipBounds`), not a general flow layout, so manual bounds
  computation there is intentional, not a shortcut.
- `VideoFrameComponent` uses `juce::Image` + `g.drawImage()` (not OpenGL) in v1 — do not
  introduce `juce::OpenGLContext` without discussing the host-compatibility tradeoffs noted in
  the architecture plan (GL context lifecycle across host window reparenting is a real footgun).
- The UI's typeface is Poppins, embedded as binary data (`Assets/Fonts/*.ttf` →
  `juce_add_binary_data(CueReelFonts ...)` in `CMakeLists.txt`) rather than assumed to be
  installed on the host — never depend on a system font being present. Get it via
  `Theme::uiFont()`/`Source/UI/Fonts.h`, never construct a raw `juce::Font`/`FontOptions`
  directly. The one exception is `Theme::monoFont()` (system monospace, used only by
  `TransportOverlay`'s LCD timecode) — Poppins isn't a tabular-figure typeface, so using it
  there would make the digits jitter in width as they change during playback.
- Toolbar icons (`Source/UI/Icons.h`) are hand-drawn `juce::Path` vector icons, not image
  assets or an icon font — keep new icons in that style for consistency. If you change one and
  can't visually verify it in a running app, render it offscreen to a PNG first (see git history
  around the icon rework for the pattern: a temporary `juce::UnitTest` in `Tests/` that draws to
  a `juce::Image` and writes it via `juce::PNGImageFormat`) rather than shipping unverified path
  geometry — a previous pass shipped a broken speaker icon this way.

## Code style

- Match JUCE's own style for JUCE-facing code (camelCase methods, member vars without a prefix).
- All FFmpeg C-API resource ownership is wrapped in RAII inside `Source/VideoEngine/VideoDecoder`
  — never call raw `av_*` alloc/free pairs outside that class.
- Prefer `juce::ValueTree` + listeners over ad-hoc observer patterns for any new model state
  (matches `ClipTimeline`'s existing pattern).

## Platform scope

macOS only for v1 (VST3, AU, Standalone; arm64). Windows/Linux support is plausible future work,
but do not add cross-platform code paths speculatively — the FFmpeg configure flags, AU format,
and build verification steps are all macOS-specific as written.
