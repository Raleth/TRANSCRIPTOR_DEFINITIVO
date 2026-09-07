# Repository Instructions

## Build and Verify

- This is a single C17/C++17 CMake project; Linux is the reference platform. Clone vcpkg into `./vcpkg` before configuring: `git clone https://github.com/microsoft/vcpkg.git vcpkg`.
- Use `./build.sh linux` (or `./build.sh windows` from Windows) for a single-command build: it deletes the previous `build/<target>` by default, configures, compiles, and runs the CTest suite. `--no-clean` keeps the previous build, `--no-test` skips ctest, `./build.sh clean <target>` only deletes. Under the hood it drives the checked-in presets (`cmake --preset linux`, `cmake --build --preset linux`). The first configure builds the manifest dependencies and may be slow.
- The Linux binary is `build/linux/transcriptor`. Run the GUI with no arguments; pass files or a folder for headless batch CLI mode, and `--url <URL>` to download a public video with the managed yt-dlp standalone before transcribing. `--list-backends` reports actual backend availability.
- Verificación unificada: `./test.sh` (wrapper de `qa/run.sh`) descubre automáticamente checks en `qa/checks/*.check.sh` y tests en `qa/tests/*/test.cmake` sin listas fijas. Usa `./test.sh --list` para inspeccionar, `--group validation|build|integration`, `--check <id>` o `--test <name>` para ejecuciones parciales. El runner respeta `qa:depends` y bloquea dependientes si falla una dependencia.
- `ctest --test-dir build/linux` sigue funcionando tras `cmake --preset linux && cmake --build --preset linux`, pero el flujo recomendado es `./test.sh`. Los tests reales viven ahora en `qa/tests/` (ver `qa/README.md`); `scripts/check-i18n.sh` sigue requiriendo `msgfmt` y `scripts/build-mo.sh` regenera `locale/` en cada build.
- There is no repository-configured lint, formatter, CI workflow, or separate typecheck; use the CMake build, CTest, and i18n check for focused verification.

## Structure and Runtime

- `src/main.c` dispatches GUI versus CLI. Both paths share `process.c`: ffmpeg converts each input to temporary mono 16 kHz PCM16 WAV, whisper.cpp transcribes it, and `fmt_*.c` writes the selected output.
- `src/download.c` is the single boundary with the yt-dlp standalone executable: it manages the Linux x86_64 binary (SHA-256 verified install at `$XDG_DATA_HOME/anatrans/tools/yt-dlp`), and turns public HTTP/HTTPS URLs into local paths. URLs are passed via argv, never through a shell. CLI (`--url`) and `controller.c` both go through it.
- `gui.c` must not perform the heavy pipeline directly. `controller.c` runs work in a `GThread` and publishes events with `g_idle_add`; only the GUI/main-loop callback should update widgets.
- `cleanup.c` owns temporary WAV cleanup. Signal handlers may use only async-signal-safe operations (`unlink`, `rmdir`, `_exit`); do not call GLib, allocate, or log from them.
- GTK from vcpkg is built with X11 only, so `main.c` deliberately forces `GDK_BACKEND=x11`; do not remove or bypass this without rebuilding GTK with Wayland support.
- `config.c` resolves environment variables before `$XDG_CONFIG_HOME/anatrans/config.ini`, then defaults. Easy mode is the default and stores downloaded models under the GLib user-data directory (`anatrans/models`).

## Change Conventions

- Keep project code in C17 with four-space indentation, `static` for file-private functions, GLib allocation/error APIs, and `GError **` for fallible APIs. Follow the existing Spanish comments and `[PROYECTO]`/`[DEPENDENCIA]` markers.
- Adding an output format requires a `src/fmt_<name>.c` writer, registration in `src/formats.c`, and an entry in `CMakeLists.txt`.
- GUI strings use gettext: dynamic strings go through `i18n_t`/`t_`, static widget text is registered with `i18n_bind`; keep Spanish `msgid` values stable and update both `po/es.po` and other catalogs when strings change.
- Model downloads use `scripts/download-ggml-model.sh <model> [models_path]` and need `sh` plus `curl`, `wget`, or `wget2`. Video downloads reuse the same `curl`/`wget` for the managed yt-dlp install. Do not commit generated `build/`, `locale/`, `vcpkg/`, `vcpkg_installed/`, or `compile_commands.json` artifacts.
