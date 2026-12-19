# Bundles yt-dlp, ffmpeg and node next to the plugin and builds the installer.
# Run from the repo root after building the plugin:  ./installer/build.ps1
$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$root = Split-Path $here
$bin = Join-Path $here "stage\bin"
New-Item -ItemType Directory -Force $bin | Out-Null

# BPM / key engine (Essentia.js)
if (-not (Test-Path "$root\engine\node_modules")) { Push-Location "$root\engine"; npm ci; Pop-Location }

# yt-dlp (the plugin keeps itself updated from here on)
if (-not (Test-Path "$bin\yt-dlp.exe")) {
    Invoke-WebRequest -UseBasicParsing "https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe" -OutFile "$bin\yt-dlp.exe"
}

# node.exe, runs the BPM / key engine
if (-not (Test-Path "$bin\node.exe")) { Copy-Item (Get-Command node).Source $bin }

# ffmpeg.exe, a static build (not a package-manager shim)
if (-not (Test-Path "$bin\ffmpeg.exe")) {
    $zip = Join-Path $env:TEMP "ffmpeg.zip"
    Invoke-WebRequest -UseBasicParsing "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip" -OutFile $zip
    $tmp = Join-Path $env:TEMP "ffmpeg-extract"
    Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
    Expand-Archive $zip $tmp
    Copy-Item (Get-ChildItem $tmp -Recurse -Filter ffmpeg.exe | Select-Object -First 1).FullName $bin
}

foreach ($f in "yt-dlp.exe", "node.exe", "ffmpeg.exe") {
    if (-not (Test-Path "$bin\$f")) { Write-Error "$f is missing from $bin"; exit 1 }
}

$iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe") |
    Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { Write-Error "Inno Setup 6 not found (winget install JRSoftware.InnoSetup)"; exit 1 }
& $iscc /Q (Join-Path $here "bleed2vst.iss")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Get-ChildItem (Join-Path $here "Output") | Select-Object Name, @{ n = "MB"; e = { [math]::Round($_.Length / 1MB, 1) } }
