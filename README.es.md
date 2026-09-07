# Ana-Trans — Transcriptor de audio/video

Transcribe audio y video a texto usando **GTK 4**, **whisper.cpp** y **ffmpeg**.

> ⚠️ **Proyecto en desarrollo / incompleto.** Verificado en **Linux**. **Windows aún no está probado** — falta revisar sus funcionalidades.

## Características

- GUI GTK4: elige archivos o una carpeta completa, modelo, idioma y formato de salida.
- CLI con procesamiento por lotes (carpeta o lista de archivos de audio/video).
- Formatos de salida: `txt`, `markdown`, `latex`, `docx`, `pdf`.
- **Modo sencillo** (por defecto): 3 modelos de Whisper, descargados automáticamente en el primer uso y reutilizados después.
- **Modo personalizado**: usa cualquier modelo `.bin` de whisper.cpp.
- **Interfaz multilingüe**: descubre los catálogos instalados y cambia el idioma de la interfaz en caliente, sin reiniciar.
- **VAD (Silero)**: los silencios se recortan antes de transcribir — sin alucinaciones ni cortes prematuros en audios con pausas largas. El modelo (885 KB) se descarga y verifica (SHA-256) automáticamente en el primer uso.
- Selección de backend: CPU normal, CPU + OpenBLAS, NVIDIA CUDA, Vulkan o automático.
- Los backends no compilados, sin driver o incompatibles con el hardware se desactivan automáticamente.

## Requisitos

- CMake ≥ 3.25, Ninja y un compilador C17/C++17.
- **vcpkg** clonado en `./vcpkg` (GTK 4, ffmpeg, whisper.cpp, llama.cpp y libzip se compilan desde ahí).
- Linux: GCC/Clang + `pkg-config`.
- Windows: Visual Studio Build Tools (MSVC) — *sin probar*.

## Compilación

Un solo comando compila y prueba. La build se crea siempre dentro de `build/`
(`build/linux` o `build/windows`):

```sh
git clone https://github.com/microsoft/vcpkg.git vcpkg
./build.sh linux        # configura, compila y ejecuta los tests
./build/linux/transcriptor
```

Para la versión Windows (desde Windows):

```bat
build.sh windows
build\windows\transcriptor.exe
```

Por defecto cada ejecución **borra la build anterior** (`build/<target>`) antes
de configurar, para que no queden artefactos mezclados; las dependencias ya
compiladas en `vcpkg_installed/` se conservan. Opciones: `--no-clean` (build
incremental), `--no-test` (omitir ctest) y `./build.sh clean <target>` (solo
borrar). Los tests de `qa/tests/` se compilan siempre y se ejecutan al final.

> La primera ejecución compila todas las dependencias (GTK4, ffmpeg,
> whisper.cpp, libzip) desde vcpkg — puede tardar bastante.

> ⚠️ **Windows no está probado a fondo.** La auto-descarga de modelos, las rutas de datos y la GUI están pendientes de revisar. Espera fallos.

## Uso

| Comando | Acción |
|---|---|
| `./transcriptor` | Abre la GUI GTK |
| `./transcriptor /ruta/carpeta` | Transcribe todos los audio/video de la carpeta |
| `./transcriptor a.mp4 b.mkv` | Transcribe los archivos indicados |
| `./transcriptor --url URL` | Descarga un video público con yt-dlp y lo transcribe |
| `./transcriptor --url URL --download-dir DIR` | Igual, conservando el video en DIR |

En la GUI hay un campo de URL para encolar videos públicos y, en
Preferencias, una carpeta de videos persistente (por defecto
`~/Videos/Ana-Trans`) junto a un aviso con el estado de la utilidad
`yt-dlp` (si está instalada y en qué ruta, o si falta por descargar).
Las URLs en cola se muestran como filas en la lista, igual que los
archivos, y se pueden quitar una por una.
El flujo es **continuo**: al añadir una URL se inicia automáticamente la
descarga y, al terminar, la transcripción — sin necesidad de pulsar
Procesar dos veces. Si ya había un trabajo en curso, la URL queda en cola
y se procesa sola al terminar.
El ejecutable standalone de `yt-dlp` (Linux x86_64)
se gestiona automáticamente en `~/.local/share/anatrans/tools/yt-dlp` y se
verifica con SHA-256 antes de instalarse. Solo contenido público; sin
cookies ni autenticación. La compatibilidad con Windows es una fase futura.

El progreso de `yt-dlp` (porcentaje, velocidad, ETA y errores) se muestra
**en vivo en la consola** desde donde se lance Ana-Trans, tanto en CLI como
en GUI; también se imprimen líneas `[anatrans]` al instalar la herramienta,
al iniciar cada descarga y con el idioma que whisper detecta en cada audio.

Variables de entorno:

| Variable | Descripción | Por defecto |
|---|---|---|
| `TRANSCRIPT_LANG` | Idioma (`auto`, `es`, `en`, …) | `auto` |
| `TRANSCRIPT_FORMAT` | Formato (`txt`, `markdown`, `latex`, `docx`, `pdf`) | `docx` |
| `OUTPUT_DIR` | Carpeta de salida | `transcripciones/` |
| `WHISPER_MODEL` | Ruta a un modelo `.bin` personalizado (modo personalizado) | — |
| `FFMPEG_BIN` | Ejecutable de ffmpeg | compilado por vcpkg / `PATH` |
| `TRANSCRIBE_BACKEND` | `auto`, `cpu`, `openblas`, `cuda` o `vulkan` | `auto` |
| `ANATRANS_DOWNLOAD_DIR` | Carpeta para videos descargados | `~/Videos/Ana-Trans` |
| `ANATRANS_YTDLP_BIN` | Ruta alternativa al ejecutable yt-dlp | gestionado por la app |

Diagnóstico de backends:

```sh
./build/linux/transcriptor --list-backends
```

CUDA solo funciona con una GPU NVIDIA y su driver. Vulkan puede funcionar con
AMD, NVIDIA o Intel. OpenBLAS es una aceleración de CPU. La selección manual
de un backend inaccesible falla explícitamente en CLI; `auto` usa el fallback
documentado hacia CPU.

## Modelos

En modo sencillo los modelos se descargan bajo demanda en `~/.local/share/anatrans/models` (Linux) o `%LOCALAPPDATA%\anatrans\models` (Windows):

| Opción GUI | Modelo | Tamaño | Ideal para |
|---|---|---|---|
| Preciso | `large-v3-turbo` | ~1,6 GB | Máxima fidelidad del habla, más lento |
| Equilibrado | `medium` | ~1,5 GB | Equilibrio entre calidad y velocidad |
| Rápido | `small` | ~0,5 GB | El más veloz y ligero, algo menos preciso |

Descarga manual (cualquier modelo de whisper.cpp):

```sh
./scripts/download-ggml-model.sh small
```

## Estructura del proyecto

```
CMakeLists.txt         Sistema de build (presets CMake: linux, windows)
scripts/               Script de descarga de modelos
src/                   Fuentes: GUI, CLI, pipeline y formatos de salida
```

## Estado y limitaciones

- Proyecto en desarrollo / **incompleto**.
- **Linux es la plataforma de referencia**; las funcionalidades en Windows están **pendientes de revisión**.
- El GTK compilado por vcpkg solo soporta el backend X11, por lo que se fuerza `GDK_BACKEND=x11` al iniciar.

## Licencia

Aún no definida.

## Documentación

- [Arquitectura](docs/ARQUITECTURA.md)
- [Guía de desarrollo](docs/GUIA_DE_DESARROLLO.md)
- [Dependencias: código propio vs terceros](docs/DEPENDENCIAS.md)
- [Backends de transcripción](docs/BACKENDS.md)

---

[English](README.md) · **Español**
