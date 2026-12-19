<!-- Add your images to docs/ using the filenames below. -->
<p align="center">
  <img src="docs/banner.png" alt="bleed2vst banner" width="100%">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Windows-10%20%7C%2011-222222?style=for-the-badge&logo=windows&logoColor=white" alt="Windows 10 and 11">
  <img src="https://img.shields.io/badge/Plugin-VST3-222222?style=for-the-badge" alt="VST3">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-AGPL--3.0-222222?style=for-the-badge" alt="AGPL-3.0 license"></a>
</p>

<p align="center">
  **A simple YouTube-to-sample plugin for FL Studio.**<br>
  Paste a link, get the audio, BPM and key — then drag the sample into your project.
</p>

<p align="center">
  <img src="docs/screenshot.png" alt="bleed2vst plugin screenshot" width="520">
</p>

## Features

- Download audio from YouTube as WAV or MP3.
- Detect the sample's BPM and musical key.
- Show Camelot notation and the relative key.
- Drag samples directly into FL Studio.
- Drop your own audio files to analyse them.
- yt-dlp, FFmpeg and Node.js are included in the installer.

## Download & install

1. Download the latest `bleed2vst-installer` from [Releases](../../releases/latest).
2. Close FL Studio and run the installer.
3. In FL Studio, open **Options → Manage plugins → Find installed plugins**.
4. Find **bleed2vst** and add it to a mixer track.

**Requirements:** Windows 10/11 (64-bit) and FL Studio 20 or later. Other VST3 hosts may work too.

> **Note:** The installer is not code-signed. Windows may show a SmartScreen warning. Only run installers downloaded from this repository's Releases page.

## How to use

1. Open bleed2vst in FL Studio.
2. Paste a YouTube link.
3. Wait for the download and analysis to finish.
4. Drag the sample into your project.

<p align="center">
  <img src="docs/drop.png" alt="Dropping an audio file into bleed2vst" width="420">
</p>

You can also drag a local WAV, MP3, FLAC, OGG or AIFF file onto the plugin to analyse it.

## Where files are stored

| Item | Location |
| --- | --- |
| VST3 plugin | `C:\\Program Files\\Common Files\\VST3\\bleed2vst.vst3` |
| Downloaded samples | `Documents\\Image-Line\\FL Studio\\Audio\\bleed2vst` |
| yt-dlp files | `%APPDATA%\\bleed2vst` |

## Build

### GitHub Actions

Push to `main` to start the **Build installer** workflow. When it finishes, open the workflow run and download the installer from **Artifacts**.

To publish a release, push a version tag (for example, `v1.0.0`).

### Build locally

You need Visual Studio 2022 with the C++ workload, CMake 3.22+, Node.js 18+ and Inno Setup 6.

```powershell
cmake -B build -A x64
cmake --build build --config Release --target Bleed2VST_VST3
powershell -File installer\build.ps1
```

The installer will be created in `installer\\Output\\`.

## Project structure

| Folder / file | Description |
| --- | --- |
| `source/` | VST3 plugin source code |
| `engine/` | BPM and key analysis |
| `installer/` | Windows installer files |
| `.github/workflows/` | GitHub Actions build workflow |
| `docs/` | README banner and screenshots |

## License

[AGPL-3.0](LICENSE). This project is based on [Snag](https://github.com/sethhs/snag); see [NOTICE](NOTICE).

<sub>bleed2vst is not affiliated with or endorsed by Image-Line, YouTube or Google. Only download audio you have the right to use.</sub>
