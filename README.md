# Ana-Trans — Audio/Video Transcriber

Transcribe audio and video to text using **GTK 4**, **whisper.cpp** and **ffmpeg**.

> Native Linux and Windows x64 builds. See the [migration and validation report](docs/MIGRACION_MULTIPLATAFORMA.md) and [function inventory](docs/INVENTARIO_FUNCIONES.md) in Spanish.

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

## Build

Linux x64 uses Bash and CMake. Windows x64 uses MSVC and native CMake presets.
The [build guide](docs/COMPILACION.md) covers system packages, Windows commands,
local installation, and troubleshooting in Spanish.

After installing the prerequisites, run these commands from your project checkout.

```sh
git clone https://github.com/microsoft/vcpkg.git vcpkg
git -C vcpkg checkout --detach ea1a7396b05637a53bf23c078647ecc0edee4b80
./build.sh linux
./build/linux/transcriptor
```

The first configure bootstraps vcpkg and installs the manifest dependencies.
Use `./build.sh linux --debug` for Debug, `./build.sh linux --clean` to
recreate Release, and `./build.sh help` to list the options.

## Usage

| Command | Action |
|---|---|
| `./transcriptor` | Opens the GTK GUI |
| `./transcriptor /path/to/folder` | Transcribes every audio/video file in the folder |
| `./transcriptor a.mp4 b.mkv` | Transcribes the given files |
| `./transcriptor --auto a.mp4` | On Linux, sends paths to a running GUI if present. Otherwise, processes the batch locally in the CLI |
| `./transcriptor --url URL` | Downloads a public video with yt-dlp and transcribes it |
| `./transcriptor --url URL --download-dir DIR` | Same, keeping the video in DIR |

Opening a window requires a graphical session. The CLI can run without a desktop. If `name_transcripcion.txt` exists, the next output becomes `name_transcripcion_2.txt`. The same rule applies to all formats.

In the GUI, choose **Folder…** and confirm with **Transcribe folder**.
This immediately processes supported media in that folder, excluding
subfolders. Relative output paths are resolved inside the selected folder.
Individual files and URLs stay queued until you press **Process**.

`--url` can be repeated and combined with local files/folders. In the GUI there
is a URL field to queue public videos — queued URLs appear as rows in the list,
just like files, and can be removed one by one — and, in Preferences, a
persistent videos
folder (default `~/Videos/Ana-Trans`) next to a notice with the yt-dlp tool
status (installed and its path, or pending first download). The flow is
**one click**: pressing Process downloads the queued URLs and, as each one
finishes, transcribes it — together with the local files in the list. Ana-Trans installs the standalone yt-dlp executable for public videos and verifies its SHA-256 checksum.
The default location is `$HOME/.local/share/anatrans/tools/yt-dlp` on Linux and
`%LOCALAPPDATA%\anatrans\tools\yt-dlp.exe` on Windows. Downloads use WinHTTP
on Windows and curl, wget or wget2 on Linux. Video access is anonymous.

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
| `ANATRANS_DATA_DIR` | Model and tool directory | GLib user data directory + anatrans |
| `ANATRANS_CONFIG_DIR` | Directory for config.ini | GLib user config directory + anatrans |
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

The CLI downloads the selected model when needed. The GUI prepares all three easy-mode models on startup. Linux also offers a manual script for other whisper.cpp models.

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
- Visual review of the interface is pending.
- The Linux GTK build uses X11 or XWayland. Desktop initialization sets `GDK_BACKEND=x11` only for the GUI.

## License

Not defined yet.

## Documentation

- [Architecture](docs/ARQUITECTURA.md)
- [Development guide](docs/GUIA_DE_DESARROLLO.md)
- [Dependencies: own code vs third-party](docs/DEPENDENCIAS.md)
- [Transcription backends](docs/BACKENDS.md)

---

**English** · [Español](README.es.md)
