# Ana-Trans — Audio/Video Transcriber

Transcribe audio and video to text using **GTK 4**, **whisper.cpp** and **ffmpeg**.

> ⚠️ **Work in progress / incomplete.** Verified on **Linux**. **Windows is not tested yet** — its functionality still needs to be reviewed.

## Features

- GTK4 GUI: pick files or a whole folder, choose the model, language and output format.
- CLI with batch processing (a folder or any list of media files).
- Output formats: `txt`, `markdown`, `latex`, `docx`, `pdf`.
- **Easy mode** (default): 3 Whisper models, auto-downloaded on first run and reused afterwards.
- **Custom mode**: use any whisper.cpp `.bin` model.
- **Multilingual UI**: discovers installed catalogs and switches the interface language at runtime, without restarting.
- **VAD (Silero)**: silences are trimmed before transcription — no hallucinations or premature stops on long pauses. The model (885 KB) is downloaded and verified (SHA-256) automatically on first use.
- Backend selection: standard CPU, CPU + OpenBLAS, NVIDIA CUDA, Vulkan, or automatic.
- Backends that are not compiled, lack a driver, or are incompatible with the hardware are disabled automatically.

## Requirements

- CMake ≥ 3.25, Ninja and a C17/C++17 compiler.
- **vcpkg** cloned into `./vcpkg` (GTK 4, ffmpeg, whisper.cpp, llama.cpp and libzip are built from it).
- Linux: GCC/Clang + `pkg-config`.
- Windows: Visual Studio Build Tools (MSVC) — *untested*.

## Build

One command configures, builds and tests. The build always lives inside
`build/` (`build/linux` or `build/windows`):

```sh
git clone https://github.com/microsoft/vcpkg.git vcpkg
./build.sh linux        # configures, builds and runs the tests
./build/linux/transcriptor
```

For the Windows version (from Windows):

```bat
build.sh windows
build\windows\transcriptor.exe
```

By default every run **deletes the previous build** (`build/<target>`) before
configuring, so no stale artifacts are mixed in; dependencies already compiled
under `vcpkg_installed/` are kept. Options: `--no-clean` (incremental build),
`--no-test` (skip ctest) and `./build.sh clean <target>` (delete only). Tests
in `qa/tests/` are always compiled and executed at the end.

> The first run compiles all dependencies (GTK4, ffmpeg, whisper.cpp, libzip)
> from vcpkg — it can take a long time.

> ⚠️ **Windows is not fully tested.** Model auto-download, data paths and the GUI still need to be reviewed. Expect issues.

## Usage

| Command | Action |
|---|---|
| `./transcriptor` | Opens the GTK GUI |
| `./transcriptor /path/to/folder` | Transcribes every audio/video file in the folder |
| `./transcriptor a.mp4 b.mkv` | Transcribes the given files |
| `./transcriptor --url URL` | Downloads a public video with yt-dlp and transcribes it |
| `./transcriptor --url URL --download-dir DIR` | Same, keeping the video in DIR |

`--url` can be repeated and combined with local files/folders. In the GUI there
is a URL field to queue public videos — queued URLs appear as rows in the list,
just like files, and can be removed one by one — and, in Preferences, a
persistent videos
folder (default `~/Videos/Ana-Trans`) next to a notice with the yt-dlp tool
status (installed and its path, or pending first download). The flow is
**continuous**: adding a URL automatically starts the download and, when it
finishes, the transcription — no need to click Process twice. If a job is
already running, the URL is queued and processed when it finishes. The standalone
`yt-dlp` executable
(Linux x86_64) is managed automatically at
`~/.local/share/anatrans/tools/yt-dlp` and verified with SHA-256 before
install. Public content only; no cookies or authentication. Windows support is
a future phase.

yt-dlp's own progress (percent, speed, ETA and errors) is shown **live on the
console** Ana-Trans was launched from, both in CLI and GUI mode; `[anatrans]`
lines are also printed when installing the tool and before each download.

Environment variables:

| Variable | Description | Default |
|---|---|---|
| `TRANSCRIPT_LANG` | Language (`auto`, `es`, `en`, …) | `auto` |
| `TRANSCRIPT_FORMAT` | Output format (`txt`, `markdown`, `latex`, `docx`, `pdf`) | `docx` |
| `OUTPUT_DIR` | Output folder | `transcripciones/` |
| `WHISPER_MODEL` | Path to a custom `.bin` model (custom mode) | — |
| `FFMPEG_BIN` | ffmpeg executable | vcpkg build / `PATH` |
| `TRANSCRIBE_BACKEND` | `auto`, `cpu`, `openblas`, `cuda`, or `vulkan` | `auto` |
| `ANATRANS_DOWNLOAD_DIR` | Folder for downloaded videos | `~/Videos/Ana-Trans` |
| `ANATRANS_YTDLP_BIN` | Alternative path to the yt-dlp executable | app-managed |

Inspect backend availability:

```sh
./build/linux/transcriptor --list-backends
```

CUDA requires an NVIDIA GPU and driver. Vulkan can use AMD, NVIDIA, or Intel
through a working Vulkan driver. OpenBLAS is a CPU backend. Explicitly
requesting an unavailable backend fails in CLI; `auto` uses the documented CPU
fallback.

## Models

In easy mode, models are downloaded on demand to `~/.local/share/anatrans/models` (Linux) or `%LOCALAPPDATA%\anatrans\models` (Windows):

| GUI option | Model | Size | Best for |
|---|---|---|---|
| Preciso | `large-v3-turbo` | ~1.6 GB | Maximum speech fidelity, slower |
| Equilibrado | `medium` | ~1.5 GB | Balance between quality and speed |
| Rápido | `small` | ~0.5 GB | Fastest, lightweight, slightly less accurate |

Manual download (any whisper.cpp model):

```sh
./scripts/download-ggml-model.sh small
```

## Project layout

```
CMakeLists.txt         Build system (CMake presets: linux, windows)
scripts/               Model download helper script
src/                   Sources: GUI, CLI, pipeline and output formats
```

## Status & limitations

- Work in progress / **incomplete**.
- **Linux is the reference platform**; Windows functionality is **pending review**.
- GTK built by vcpkg only supports the X11 backend, so `GDK_BACKEND=x11` is forced at startup.

## License

Not defined yet.

## Documentation

- [Architecture](docs/ARQUITECTURA.md)
- [Development guide](docs/GUIA_DE_DESARROLLO.md)
- [Dependencies: own code vs third-party](docs/DEPENDENCIAS.md)
- [Transcription backends](docs/BACKENDS.md)

---

**English** · [Español](README.es.md)
