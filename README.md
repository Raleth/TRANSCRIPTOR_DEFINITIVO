# Ana-Trans — Audio/Video Transcriber

Transcribe audio and video to text using **GTK 4**, **whisper.cpp** and **ffmpeg**.

> **Windows 11 x64 is experimental and may be unstable.** Both Release and Debug build with MSVC. Command-line transcription has been tested. Interactive Windows desktop testing is still pending.
>
> Linux x64 builds in both configurations and passed the GTK window test on X11.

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

Install the [system prerequisites](docs/COMPILACION.md) (guide in Spanish) and open a terminal in the project root.
If you have neither a local `vcpkg/` directory nor a clone configured through `VCPKG_ROOT`, run these commands once per machine.

```sh
git clone https://github.com/microsoft/vcpkg.git vcpkg
git -C vcpkg checkout --detach ea1a7396b05637a53bf23c078647ecc0edee4b80
```

### Linux x64 · Bash

Each build runs CTest. `./test.sh` also runs the repository checks.

```sh
./build.sh linux
./build.sh linux --debug
./test.sh
```

### Windows mini PC · CMD or PowerShell

After [checking synchronization](docs/COMPILACION.md#mini-pc-con-windows),
open a terminal in the project folder and choose one configuration. The script
loads Visual Studio, builds and runs CTest in the same session.

```bat
.\compilar-minipc.cmd
.\compilar-minipc.cmd debug
```

The executables are under `C:\Build\TRANSCRIPTOR_DEFINITIVO\Modular-Release`
and `C:\Build\TRANSCRIPTOR_DEFINITIVO\Modular-Debug`.

### Windows x64 · Local checkout

Open **x64 Native Tools Command Prompt for VS 2022** in the project root.
If you prepared a local vcpkg clone, run `set "VCPKG_ROOT=%CD%\vcpkg"`.

```bat
cmake --preset windows
cmake --build --preset windows --parallel 4
ctest --preset windows

cmake --preset windows-debug
cmake --build --preset windows-debug --parallel 4
ctest --preset windows-debug
```

## Usage

On the mini PC, replace `build\windows` with the script output folder. These Release examples assume a local checkout. For Debug, replace `build/linux` with `build/linux-debug` or `build\windows` with `build\windows-debug`. Replace `URL` with the public video address.

| Action | Linux (Bash) | Windows (CMD) |
|---|---|---|
| Open the window | `./build/linux/transcriptor` | `build\windows\transcriptor.exe` |
| Show help | `./build/linux/transcriptor --help` | `build\windows\transcriptor.exe --help` |
| Check backends | `./build/linux/transcriptor --list-backends` | `build\windows\transcriptor.exe --list-backends` |
| Transcribe files | `./build/linux/transcriptor a.mp4 b.mkv` | `build\windows\transcriptor.exe a.mp4 b.mkv` |
| Transcribe a folder | `./build/linux/transcriptor "My audio"` | `build\windows\transcriptor.exe "My audio"` |
| Download and transcribe | `./build/linux/transcriptor --url "URL" --download-dir "Videos"` | `build\windows\transcriptor.exe --url "URL" --download-dir "Videos"` |

Repeat `--url` for multiple videos or combine it with files and folders. The optional `--download-dir` sets the video folder. `OUTPUT_DIR` sets the transcript folder.

The GUI requires a graphical session. The CLI runs without a desktop. With `--auto a.mp4`, Linux sends the file to an active window if one exists. Windows and Linux without an active window process it in the console. Use `--auto` with local paths only.

If `name_transcripcion.txt` exists, the next output becomes `name_transcripcion_2.txt`. The same rule applies to all formats.

In the GUI, choose **Folder…** and confirm with **Transcribe folder**.
This immediately processes supported media in that folder, excluding
subfolders. Relative output paths are resolved inside the selected folder.
Individual files and URLs stay queued until you press **Process**.

You can remove queued URLs individually. **Preferences** lets you change the video folder and check the status of `yt-dlp`. Press **Process** to download the queued videos and transcribe the batch together with any local files.

Ana-Trans installs the standalone yt-dlp executable for public videos and verifies its SHA-256 checksum.
The default location is `$HOME/.local/share/anatrans/tools/yt-dlp` on Linux and
`%LOCALAPPDATA%\anatrans\tools\yt-dlp.exe` on Windows. Downloads use WinHTTP
on Windows and curl, wget or wget2 on Linux. Video access is anonymous.

yt-dlp's own progress (percent, speed, ETA and errors) is shown **live on the
console** Ana-Trans was launched from, both in CLI and GUI mode. `[anatrans]`
lines are also printed when installing the tool and before each download.

### Environment variables

| Variable | Description | Default |
|---|---|---|
| `TRANSCRIPT_LANG` | Language (`auto`, `es`, `en`, …) | `auto` |
| `TRANSCRIPT_FORMAT` | Output format (`txt`, `markdown`, `latex`, `docx`, `pdf`) | `docx` |
| `OUTPUT_DIR` | Output folder | `transcripciones/` |
| `WHISPER_MODEL` | Path to a custom `.bin` model (custom mode) | — |
| `FFMPEG_BIN` | ffmpeg executable | Windows installation / vcpkg / `PATH` |
| `TRANSCRIBE_BACKEND` | `auto`, `cpu`, `openblas`, `cuda`, or `vulkan` | `auto` |
| `ANATRANS_DOWNLOAD_DIR` | Folder for downloaded videos | `Ana-Trans` in the user's videos folder |
| `ANATRANS_DATA_DIR` | Model and tool directory | GLib user data directory + anatrans |
| `ANATRANS_CONFIG_DIR` | Directory for config.ini | GLib user config directory + anatrans |
| `ANATRANS_YTDLP_BIN` | Alternative path to the yt-dlp executable | app-managed |

### Acceleration

The default build includes OpenBLAS and Vulkan. CUDA requires a separate CUDA-enabled build, an NVIDIA GPU and its driver. See the [backend selection commands](docs/BACKENDS.md#cli).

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
CMakeLists.txt         Build configuration
CMakePresets.json      linux, linux-debug, windows, windows-debug
scripts/               Model download helper script
src/                   Sources: GUI, CLI, pipeline and output formats
```

## Status & limitations

- In the [extended test run](docs/COMPILACION.md#verificación-de-esta-revisión), Linux passed all 14 tests in each configuration. Windows passed 13 and skipped `gui_test` in each configuration because the SSH session had no desktop.
- The Linux GTK build uses X11 or XWayland. Desktop initialization sets `GDK_BACKEND=x11` only for the GUI.

## License

Not defined yet.

## Documentation

- [Migration and validation report](docs/MIGRACION_MULTIPLATAFORMA.md)
- [Function inventory](docs/INVENTARIO_FUNCIONES.md)
- [Architecture](docs/ARQUITECTURA.md)
- [Development guide](docs/GUIA_DE_DESARROLLO.md)
- [Dependencies: own code vs third-party](docs/DEPENDENCIAS.md)
- [Transcription backends](docs/BACKENDS.md)

---

**English** · [Español](README.es.md)
