# Dependencias del proyecto

Este documento explica qué librerías, herramientas y servicios externos usa
**Ana-Trans**, para qué sirve cada uno y dónde aparece en el código.

Regla general en el código: lo marcado **`[PROYECTO]`** es lógica escrita por
nosotros; lo marcado **`[DEPENDENCIA]`** es código o binario de terceros.

## Tabla rápida

| Dependencia | ¿Qué es? | ¿Para qué se usa aquí? | Archivos | Fuente |
|---|---|---|---|---|
| **GLib** | Biblioteca base de C de GNOME: tipos, `GError`, contenedores, main loop, procesos (`g_spawn`), rutas | Prácticamente todo el proyecto | Todos los `src/*` | vcpkg (port `glib`) |
| **GTK 4** | Toolkit de interfaz gráfica | Ventanas, widgets, diálogos de la GUI | `gui.c`, `gui.h`, `main.c` | vcpkg (port `gtk`) |
| **whisper.cpp** | Implementación en C/C++ del modelo Whisper (OpenAI) | Transcripción de audio a texto | `transcribe.c`, `transcribe.h` | vcpkg (port `whisper-cpp`) |
| **ggml CPU** | Backend CPU de ggml | Transcripción por CPU normal | `backend.c`, `transcribe.c` | transitiva de `whisper-cpp` |
| **OpenBLAS/BLAS** | Operaciones lineales aceleradas en CPU | Backend `openblas` opcional | `backend.c` | feature `ggml[blas]` |
| **CUDA/cuBLAS** | Runtime y librerías NVIDIA | Backend `cuda` opcional | `backend.c`, `transcribe.c` | feature `whisper-cpp[cuda]` |
| **Vulkan** | API y driver multiplataforma de GPU | Backend `vulkan` opcional | `backend.c`, `transcribe.c` | feature `whisper-cpp[vulkan]` |
| **yt-dlp** (standalone) | Descarga de videos desde URLs públicas | `download.c`, `download.h` | binario externo gestionado en Linux y Windows x64 |
| **llama.cpp** | Infraestructura de modelos LLM en C/C++ | **No se usa en el código fuente** | — | vcpkg (port `llama-cpp`) |
| **libzip** | Biblioteca para crear/leer archivos ZIP | Generar documentos DOCX | `fmt_docx.c` | vcpkg (port `libzip`) |
| **cairo + Pango** | Dibujo 2D y renderizado de texto UTF-8 | Generar PDF | `fmt_pdf.c` | vcpkg (ports `cairo` y `pango`) |
| **ffmpeg** | Suite de conversión de audio/video (binario) | Convertir la entrada a WAV PCM16 mono 16 kHz | `audio.c` | vcpkg (features `ffmpeg`/`ffprobe`) o del sistema |
| **vcpkg** | Gestor de dependencias C/C++ de Microsoft | Compila e instala las librerías del proyecto | `vcpkg.json`, `CMakeLists.txt`, `CMakePresets.json` | clon externo en `./vcpkg` |
| **WinHTTP o curl/wget/wget2** | Transferencias HTTP/S | Modelos y herramientas | `src/transfer/` | sistema operativo |
| **Hugging Face** | Servidor web que aloja los modelos | Servir los modelos Whisper en formato ggml | `models.c` | servicio externo |

## Detalle por dependencia

### GLib — [DEPENDENCIA]
- **Qué usamos**: `GError` (errores), `GPtrArray`/`GString` (datos), `GKeyFile`
  (config.ini), `g_spawn_sync` (procesos), `g_idle_add` (hilos → main loop),
  `GDir` (carpetas), `g_path_*`, `g_str_*`, `g_ascii_*`, funciones de
  memoria (`g_new`, `g_free`, `g_clear_pointer`), `g_get_user_data_dir()`.
- **Dónde**: todos los archivos; los `.h` incluyen `<glib.h>`.

### GTK 4 — [DEPENDENCIA]
- **Qué usamos**: `GtkApplication`, `GtkWindow`, entradas, botones, combos,
  radios, cajas, `GtkTextBuffer`, diálogos de archivos, `GtkDropDown`.
- **Dónde**: `gui.c`/`gui.h` y el arranque en `main.c`.

### whisper.cpp — [DEPENDENCIA]
- **Qué usamos**: `whisper.h` (`struct whisper_context`, `whisper_full_params`,
  `whisper_full`, `whisper_full_n_segments`, `whisper_full_get_segment_*`).
- **Dónde**: `transcribe.c`/`transcribe.h`.
- **Nota**: el port de vcpkg es `whisper-cpp`; expone el target CMake `whisper`.

### llama.cpp — [DEPENDENCIA DECLARADA PERO SIN USO]
- Aparece en `vcpkg.json` y en `CMakeLists.txt` (`find_package(llama)` y
  `target_link_libraries(... llama)`), pero **ningún fuente la utiliza**:
  la transcripción la hace whisper.cpp. Es candidata a eliminarse para
  simplificar la compilación.

### libzip — [DEPENDENCIA]
- **Qué usamos**: `zip_open`, `zip_source_buffer`, `zip_file_add`, `zip_close`
  para empaquetar el DOCX (es un ZIP con XML dentro).
- **Dónde**: `fmt_docx.c` (`#include <zip.h>`).

### cairo / Pango — [DEPENDENCIA]
- **Qué usamos**: `cairo_pdf_surface_create`, `pango_cairo_create_layout` para
  dibujar el PDF.
- **Dónde**: `fmt_pdf.c`. Ambos se declaran en `vcpkg.json` y se enlazan
  mediante pkg-config.

### ffmpeg — [DEPENDENCIA]
- Se ejecuta como **proceso externo** (no se enlaza): `audio.c` lanza
  `ffmpeg -y -loglevel error -i <entrada> -ar 16000 -ac 1 -c:a pcm_s16le <wav>`.
- `config_get_ffmpeg_bin()` da prioridad a `FFMPEG_BIN`. En Windows busca
  después el FFmpeg incluido en la instalación. En ambos sistemas busca
  a continuación el binario de vcpkg y, por último, el de `PATH`.

### yt-dlp — [DEPENDENCIA EXTERNA EN RUNTIME]
- Ejecutable **standalone** oficial (`yt-dlp_linux` en Linux x64 y `yt-dlp.exe` en Windows x64).
  no se enlaza ni se incluye en el repositorio.
- Se invoca con `--progress --newline` y su **stderr se hereda**: el progreso
  (porcentaje, velocidad, ETA) y los errores se ven en vivo en la consola desde
  la que se ejecute Ana-Trans, tanto en CLI como en GUI.
- `download.c` lo instala en el subdirectorio `tools` de los datos de Ana-Trans, verificando
  el SHA-256 publicado en `SHA2-256SUMS` del mismo release antes del reemplazo
  atómico. Override manual con `$ANATRANS_YTDLP_BIN`.
- Descarga solo contenido público HTTP/HTTPS con perfil MP4; las URLs se pasan
  por argv (nunca por shell) y las transcripciones van a la carpeta de salida
  habitual.
- Anclajes para pruebas (solo tests, sin uso normal): `ANATRANS_YTDLP_URL` y
  `ANATRANS_YTDLP_SUMS_URL` permiten apuntar las descargas del instalador a
  fixtures `file://` locales.

### Modelo VAD Silero — [DEPENDENCIA EXTERNA EN RUNTIME]
- `silero-v5.1.2-ggml.bin` (885 KB, HuggingFace ggml-org/whisper-vad), usado por
  whisper.cpp 1.8.6 para recortar silencios antes de transcribir (evita
  alucinaciones y cortes prematuros en pausas largas).
- `download.c` lo descarga y verifica (SHA-256 fijado) a
  `models/` en el directorio de datos del usuario durante el primer uso. Se puede cambiar la URL con
  `ANATRANS_VAD_URL`. Si no está disponible, se transcribe sin VAD.

### vcpkg — [HERRAMIENTA DE BUILD]
- `vcpkg.json` declara las dependencias; `CMakePresets.json` apunta al
  toolchain antes de detectar el compilador. Las librerías se instalan en
  `vcpkg_installed/`. El registro integrado usa la revisión que fija
  `vcpkg-configuration.json`.
- El host usa `pkgconf` y `gettext[tools]` de vcpkg para localizar los módulos
  GTK y generar los catálogos. La aplicación enlaza con `Intl::Intl` (libc en
  Linux o el port `gettext-libintl` en Windows).
- La [guía de compilación](COMPILACION.md) indica cómo preparar el clon y qué
  paquetes del sistema requiere GTK/X11 en Linux.

### Descarga manual de modelos en Linux — [PROYECTO, con partes de terceros]
- `scripts/download-ggml-model.sh` está basado en el script oficial del
  proyecto whisper.cpp (ggerganov). Descarga los `.bin` desde Hugging Face
  (`huggingface.co/ggerganov/whisper.cpp`). Requiere `sh` y `curl`/`wget`.

## Qué es de Ana-Trans ([PROYECTO])

Todo lo que no esté en la tabla anterior: la GUI, el motor asíncrono
(`controller`), el pipeline (`process`), la configuración (`config`), el
escaneo de archivos (`batch`), la gestión de modelos (`models`), la limpieza
de temporales (`cleanup`), el sistema de formatos (`formats` + `fmt_*`) y el
arranque (`main`).

## Archivo → tipo

| Archivo | Tipo | Dependencias directas |
|---|---|---|
| `src/main.c` | PROPIO | GTK, GLib |
| `src/gui.c` | PROPIO | GTK4, GLib, módulos propios |
| `src/controller.c` | PROPIO | GLib, módulos propios |
| `src/process.c` | PROPIO | GLib, módulos propios |
| `src/transcribe.c` | PROPIO | **whisper.cpp**, GLib |
| `src/audio.c` | PROPIO | **ffmpeg** (binario), GLib |
| `src/batch.c` | PROPIO | GLib |
| `src/config.c` | PROPIO | GLib |
| `src/models.c` | PROPIO | GLib, transfer.c |
| `src/transfer.c`, `src/launch.c`, `src/resource_path.c` | PROPIO | GLib/GIO y contratos internos |
| `src/download.c` | PROPIO | GLib, modelos, lanzamiento, transferencia e instalación de yt-dlp |
| `src/backend.c` | PROPIO | GGML según las capacidades compiladas |
| `src/i18n.c` | PROPIO | GLib, gettext y recursos |
| `src/cleanup.c` | PROPIO | GLib, biblioteca C, bloqueo opaco |
| `src/**/*_linux.c` | PROPIO | GLib/GIO, D-Bus de sesión, X11, POSIX, flock, procfs y curl/wget/wget2 según la operación |
| `src/**/*_windows.c` | PROPIO | GLib, biblioteca C de Microsoft, Win32, User32 y WinHTTP según la operación |
| `src/formats.c` | PROPIO | GLib |
| `src/fmt_txt.c`, `src/fmt_markdown.c`, `src/fmt_latex.c` | PROPIO | GLib |
| `src/fmt_docx.c` | PROPIO | **libzip**, GLib |
| `src/fmt_pdf.c` | PROPIO | **cairo/Pango**, GLib |
| `scripts/download-ggml-model.sh` | PROPIO (base de terceros) | sh, curl/wget |
