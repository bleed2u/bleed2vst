# bleed2vst

**YouTube to sample VST3 plugin for FL Studio.**
Paste a link, get the BPM and key, drag the sample straight into your project.

## Features

- Paste a YouTube link and the audio downloads as WAV or MP3 automatically.
- BPM and key for every sample, with the Camelot number and relative key.
- Drag **DRAG INTO FL STUDIO** onto a channel or the playlist.
- Drop any WAV, MP3, FLAC, OGG or AIFF file on the plugin to get its BPM and key.
- Nothing else to install: yt-dlp, FFmpeg and Node come bundled, and yt-dlp updates itself weekly.

## Install

1. Download `bleed2vst-installer-v1.0.0.exe` from the [latest release](../../releases/latest).
2. Close FL Studio and run the installer.
3. In FL Studio: **Options → Manage plugins → Find installed plugins**, then add **bleed2vst** to any mixer track.

The installer is not code-signed, so Windows may show "Windows protected your PC". Click **More info**, then **Run anyway**.

Requirements: Windows 10 or 11 (64-bit), FL Studio 20 or later (any VST3 host works).

| What | Where |
| --- | --- |
| The plugin | `C:\Program Files\Common Files\VST3\bleed2vst.vst3` |
| Your samples | `Documents\Image-Line\FL Studio\Audio\bleed2vst` |
| yt-dlp copy | `%APPDATA%\bleed2vst` |

## Build the installer on GitHub (no tools needed)

Every push to `main` runs **Actions → Build installer** and attaches `bleed2vst-installer-v1.0.0.exe` to the run
(open the run, scroll to **Artifacts**). To publish it as a release, push a tag such as `v1.0.0`.

## Build locally

Needs Visual Studio 2022 (C++ workload), CMake 3.22+, Node.js 18+ and [Inno Setup 6](https://jrsoftware.org/isinfo.php).

```
cmake -B build -A x64
cmake --build build --config Release --target Bleed2VST_VST3
powershell -File installer\build.ps1
```

The installer is written to `installer\Output\`.

## Layout

| Path | What it holds |
| --- | --- |
| `source/plugin.cpp` | The plugin window, downloading and drag and drop |
| `source/analysis.h` | Finding the bundled tools, plus a fallback BPM and key detector |
| `engine/analyze.js` | BPM and key detection with Essentia.js |
| `installer/bleed2vst.iss` | The installer |
| `installer/build.ps1` | Bundles the tools and builds the installer |
| `.github/workflows/build.yml` | Builds everything on GitHub |

## License

[AGPL-3.0](LICENSE). Based on [Snag](https://github.com/sethhs/snag) by sethhs, see [NOTICE](NOTICE).
Only download audio you have the right to use.
