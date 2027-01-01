# Repository Instructions

## Build and Verify

- Para compilar y probar Ana-Trans en Linux, Windows o ambos en paralelo, usa [compilar-ana-trans](.agents/skills/compilar-ana-trans/SKILL.md). Consulta el [manual del entorno](../README.md) y las [instrucciones comunes](../AGENTS.md) en la raíz de Proyectos. En Windows, confirma la sincronización y usa los presets nativos en la réplica del proyecto. Los resultados locales de ambos equipos quedan excluidos de Syncthing.

- All application and test sources use C17. CMake also configures C++17 to link the existing libraries. Prepare a vcpkg clone at the revision in [the build guide](docs/COMPILACION.md). Use `./vcpkg` or set `VCPKG_ROOT` to the absolute path of an external clone.
- Run `./build.sh linux` to configure, build incrementally, and run CTest. Use `--debug` for a separate Debug build, `--clean` to recreate the build, `--no-test` to build the app only, and `./build.sh clean linux` to remove the generated build directory. Use the native windows and windows-debug presets with MSVC on the mini PC. vcpkg bootstrap and manifest installation happen during configure.
- The Linux binary is `build/linux/transcriptor`. Run the GUI with no arguments; pass files or a folder for headless batch CLI mode, and `--url <URL>` to download a public video with the managed yt-dlp standalone before transcribing. `--list-backends` reports actual backend availability.
- Verificación unificada: `./test.sh` (wrapper de `qa/run.sh`) descubre automáticamente checks en `qa/checks/*.check.sh` y tests en `qa/tests/*/test.cmake` sin listas fijas. Usa `./test.sh --list` para inspeccionar, `--group validation|build|integration`, `--check <id>` o `--test <name>` para ejecuciones parciales. El runner respeta `qa:depends` y bloquea dependientes si falla una dependencia.
- `ctest --preset linux` works after `cmake --preset linux && cmake --build --preset linux`. CMake generates catalogs under the build directory. The standalone i18n validation uses GNU gettext and writes its own catalogs to `locale/`.
- There is no repository-configured lint, formatter, CI workflow, or separate typecheck; use the CMake build, CTest, and i18n check for focused verification.

## Structure and Runtime

- `src/main.c` dispatches GUI versus CLI. Both paths share `process.c`: ffmpeg converts each input to temporary mono 16 kHz PCM16 WAV, whisper.cpp transcribes it, and `fmt_*.c` writes the selected output.
- `src/download.c` is the single boundary with the yt-dlp standalone executable: it manages the platform-specific binary with SHA-256 verification under the user data directory, and turns public HTTP/HTTPS URLs into local paths. URLs are passed via argv, never through a shell. CLI (`--url`) and `controller.c` both go through it.
- `gui.c` must not perform the heavy pipeline directly. `controller.c` runs work in a `GThread` and publishes events with `g_idle_add`; only the GUI/main-loop callback should update widgets.
- `cleanup.c` owns batch lifetimes and the temporary WAV and document. Native handlers in `src/cleanup/` use paths prepared before interruption. Keep handlers free of GLib calls, allocation and logging.
- The Linux GTK port builds for X11. Keep `GDK_BACKEND=x11` in `src/app/desktop_linux.c` until GTK is rebuilt with Wayland support.
- `config.c` resolves environment variables before `$XDG_CONFIG_HOME/anatrans/config.ini`, then defaults. Easy mode is the default and stores downloaded models under the GLib user-data directory (`anatrans/models`).

## Change Conventions

- Keep project code in C17 with four-space indentation, `static` for file-private functions, GLib allocation/error APIs, and `GError **` for fallible APIs. Follow the existing Spanish comments and `[PROYECTO]`/`[DEPENDENCIA]` markers.
- Adding an output format requires a `src/fmt_<name>.c` writer, registration in `src/formats.c`, and an entry in `ana_core` in `CMakeLists.txt`.
- See [the platform contracts](docs/MIGRACION_MULTIPLATAFORMA.md). Use a shared internal `*_platform.h` for native operations and let CMake select the implementation. Link tests against the production targets.
- GUI strings use gettext: dynamic strings go through `i18n_t`/`t_`, static widget text is registered with `i18n_bind`; keep Spanish `msgid` values stable and update both `po/es.po` and other catalogs when strings change.
- Model and tool downloads use `src/transfer.c`. The adapters in `src/transfer/` use WinHTTP on Windows and curl, wget or wget2 on Linux. The optional Linux script downloads additional models manually. Do not commit generated `build/`, `locale/`, `vcpkg/`, `vcpkg_installed/`, or `compile_commands.json` artifacts.
