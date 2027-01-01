# Ana-Trans — Transcriptor de audio/video

Transcribe audio y video a texto usando **GTK 4**, **whisper.cpp** y **ffmpeg**.

> **Windows 11 x64 está en fase experimental y puede ser inestable.** Compila con MSVC en Release y Debug y se ha probado la transcripción por consola. Falta validar la interfaz en una sesión interactiva de Windows.
>
> Linux x64 también compila en ambos perfiles y pasó la prueba de ventana GTK en X11.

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

## Compilación

Instala los [requisitos de cada sistema](docs/COMPILACION.md) y abre una consola en la raíz del proyecto.
Si aún no tienes `vcpkg/` ni un clon configurado con `VCPKG_ROOT`, prepara la versión del proyecto una sola vez en cada equipo.

```sh
git clone https://github.com/microsoft/vcpkg.git vcpkg
git -C vcpkg checkout --detach ea1a7396b05637a53bf23c078647ecc0edee4b80
```

### Linux x64 · Bash

Cada compilación incluye CTest. `./test.sh` ejecuta además los controles del repositorio.

```sh
./build.sh linux
./build.sh linux --debug
./test.sh
```

### Mini PC con Windows · CMD o PowerShell

Tras [confirmar la sincronización](docs/COMPILACION.md#mini-pc-con-windows),
abre la terminal en la carpeta del proyecto y elige un perfil. El script
carga Visual Studio, compila y ejecuta CTest en la misma sesión.

```bat
.\compilar-minipc.cmd
.\compilar-minipc.cmd debug
```

Los ejecutables quedan en `C:\Build\TRANSCRIPTOR_DEFINITIVO\Modular-Release`
y `C:\Build\TRANSCRIPTOR_DEFINITIVO\Modular-Debug`.

### Windows x64 · Copia local

Abre **x64 Native Tools Command Prompt for VS 2022** en la raíz del proyecto.
Si preparaste el clon local de vcpkg, ejecuta `set "VCPKG_ROOT=%CD%\vcpkg"`.

```bat
cmake --preset windows
cmake --build --preset windows --parallel 4
ctest --preset windows

cmake --preset windows-debug
cmake --build --preset windows-debug --parallel 4
ctest --preset windows-debug
```

## Uso

En el mini PC, sustituye `build\windows` por la carpeta de salida del script. Los ejemplos usan Release desde la raíz de una copia local. Para Debug cambia `build/linux` por `build/linux-debug` o `build\windows` por `build\windows-debug`. Sustituye `URL` por la dirección pública del vídeo.

| Acción | Linux (Bash) | Windows (CMD) |
|---|---|---|
| Abrir la ventana | `./build/linux/transcriptor` | `build\windows\transcriptor.exe` |
| Ver la ayuda | `./build/linux/transcriptor --help` | `build\windows\transcriptor.exe --help` |
| Consultar los backends | `./build/linux/transcriptor --list-backends` | `build\windows\transcriptor.exe --list-backends` |
| Transcribir archivos | `./build/linux/transcriptor a.mp4 b.mkv` | `build\windows\transcriptor.exe a.mp4 b.mkv` |
| Transcribir una carpeta | `./build/linux/transcriptor "Mis audios"` | `build\windows\transcriptor.exe "Mis audios"` |
| Descargar y transcribir | `./build/linux/transcriptor --url "URL" --download-dir "Videos"` | `build\windows\transcriptor.exe --url "URL" --download-dir "Videos"` |

Puedes repetir `--url` y combinarlo con archivos o carpetas. `--download-dir` es opcional y guarda los vídeos. `OUTPUT_DIR` controla dónde se escriben las transcripciones.

La ventana requiere una sesión gráfica. La consola funciona sin escritorio. Con `--auto a.mp4`, Linux envía el archivo a la ventana activa si existe. En Windows y en Linux sin ventana activa se procesa en consola. Usa `--auto` solo con rutas locales.

Si ya existe `nombre_transcripcion.txt`, la siguiente salida se guarda como `nombre_transcripcion_2.txt`. El mismo criterio se aplica a los demás formatos.

En la ventana, pulsa **Carpeta…** y confirma con **Transcribir carpeta**.
Se procesan de inmediato los audios y vídeos compatibles del primer nivel,
sin entrar en subcarpetas. Una salida relativa se resuelve dentro de la
carpeta elegida. Los archivos individuales y las URL siguen en la cola
manual hasta pulsar **Procesar**.

Puedes quitar las URL de la cola una a una. En **Preferencias** puedes cambiar la carpeta de vídeos y consultar el estado de `yt-dlp`. Al pulsar **Procesar**, se descargan los vídeos y se transcribe el lote junto con los archivos locales.

Ana-Trans instala y verifica con SHA-256 el ejecutable de yt-dlp para contenido público.
En Linux se guarda en `$HOME/.local/share/anatrans/tools/yt-dlp` y en Windows
en `%LOCALAPPDATA%\anatrans\tools\yt-dlp.exe`. El programa usa WinHTTP en
Windows y curl, wget o wget2 en Linux. El acceso a vídeos es anónimo.

El progreso de `yt-dlp` (porcentaje, velocidad, ETA y errores) se muestra
**en vivo en la consola** desde donde se lance Ana-Trans, tanto en CLI como
en GUI. También se imprimen líneas `[anatrans]` al instalar la herramienta,
al iniciar cada descarga y con el idioma que whisper detecta en cada audio.

### Variables de entorno

| Variable | Descripción | Por defecto |
|---|---|---|
| `TRANSCRIPT_LANG` | Idioma (`auto`, `es`, `en`, …) | `auto` |
| `TRANSCRIPT_FORMAT` | Formato (`txt`, `markdown`, `latex`, `docx`, `pdf`) | `docx` |
| `OUTPUT_DIR` | Carpeta de salida | `transcripciones/` |
| `WHISPER_MODEL` | Ruta a un modelo `.bin` personalizado (modo personalizado) | — |
| `FFMPEG_BIN` | Ejecutable de ffmpeg | instalación de Windows / vcpkg / `PATH` |
| `TRANSCRIBE_BACKEND` | `auto`, `cpu`, `openblas`, `cuda` o `vulkan` | `auto` |
| `ANATRANS_DOWNLOAD_DIR` | Carpeta para videos descargados | `Ana-Trans` en la carpeta de vídeos del usuario |
| `ANATRANS_DATA_DIR` | Carpeta de modelos y herramientas | directorio de datos de GLib + anatrans |
| `ANATRANS_CONFIG_DIR` | Carpeta de config.ini | directorio de configuración de GLib + anatrans |
| `ANATRANS_YTDLP_BIN` | Ruta alternativa al ejecutable yt-dlp | gestionado por la app |

### Aceleración

El perfil predeterminado incluye OpenBLAS y Vulkan. CUDA requiere una compilación específica, una GPU NVIDIA y su controlador. Consulta los [comandos para elegir un backend](docs/BACKENDS.md#cli).

## Modelos

En modo sencillo los modelos se descargan bajo demanda en `~/.local/share/anatrans/models` (Linux) o `%LOCALAPPDATA%\anatrans\models` (Windows):

| Opción GUI | Modelo | Tamaño | Ideal para |
|---|---|---|---|
| Preciso | `large-v3-turbo` | ~1,6 GB | Máxima fidelidad del habla, más lento |
| Equilibrado | `medium` | ~1,5 GB | Equilibrio entre calidad y velocidad |
| Rápido | `small` | ~0,5 GB | El más veloz y ligero, algo menos preciso |

La CLI descarga el modelo seleccionado cuando falta. La GUI prepara los tres modelos del modo sencillo al iniciar. En Linux también puedes utilizar el script manual para otros modelos de whisper.cpp.

```sh
./scripts/download-ggml-model.sh small
```

## Estructura del proyecto

```
CMakeLists.txt         Configuración de compilación
CMakePresets.json      linux, linux-debug, windows, windows-debug
scripts/               Script de descarga de modelos
src/                   Fuentes: GUI, CLI, pipeline y formatos de salida
```

## Estado y limitaciones

- En la [última verificación ampliada](docs/COMPILACION.md#verificación-de-esta-revisión), Linux superó 14 de 14 pruebas por perfil. Windows superó 13 y omitió `gui_test` en cada perfil porque la sesión SSH carecía de escritorio.
- En Linux, la ventana GTK de vcpkg usa X11 o XWayland. La preparación gráfica establece `GDK_BACKEND=x11` solo cuando se solicita la ventana.

## Licencia

Aún no definida.

## Documentación

- [Informe de migración y pruebas](docs/MIGRACION_MULTIPLATAFORMA.md)
- [Inventario de funciones](docs/INVENTARIO_FUNCIONES.md)
- [Arquitectura](docs/ARQUITECTURA.md)
- [Guía de desarrollo](docs/GUIA_DE_DESARROLLO.md)
- [Dependencias: código propio vs terceros](docs/DEPENDENCIAS.md)
- [Backends de transcripción](docs/BACKENDS.md)

---

[English](README.md) · **Español**
