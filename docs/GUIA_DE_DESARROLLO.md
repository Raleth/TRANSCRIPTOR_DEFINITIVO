# Guía de desarrollo

Objetivo de este documento: que una persona sin contexto pueda **compilar,
entender y modificar** Ana-Trans con seguridad.

## Compilar

Sigue la [guía de compilación](COMPILACION.md) para preparar las herramientas y
el clon de vcpkg. Ejecuta `./build.sh linux` para compilar y probar o
`./build.sh linux --debug` para obtener símbolos de depuración.

## Estructura de `src/`

| Archivo | Qué contiene |
|---|---|
| `main.c` | Arranque: decide CLI o GUI |
| `gui.c` | Ventana GTK4: pestaña Transcripción y Preferencias |
| `batch.c` | Escaneo/filtrado de archivos de audio/video |
| `download.c` | yt-dlp standalone gestionado y descarga de URLs públicas |
| `config.c` | Preferencias (env > config.ini > default) |
| `audio.c` | Conversión a WAV con ffmpeg |
| `transcribe.c` | Transcripción con whisper.cpp y backend elegido |
| `backend.c` | Detección y selección de CPU/OpenBLAS/CUDA/Vulkan |
| `process.c` | El lote: convierte + transcribe + escribe |
| `controller.c` | Motor asíncrono (hilo) que llama a process |
| `formats.c` | Registro de formatos de salida |
| `fmt_txt.c`, `fmt_markdown.c`, `fmt_latex.c`, `fmt_docx.c`, `fmt_pdf.c` | Un formato cada uno |
| `models.c` | Modelos del modo sencillo (catálogo + descarga) |
| `cleanup.c` | WAV temporales y limpieza ante señales |

Cada módulo tiene su `.h` (interfaz pública documentada) y su `.c`
(implementación). **Todas las funciones internas son `static`**: solo se
expone en el `.h` lo que otros módulos deben usar.

## Convenciones del código

- **Lenguaje**: C17 (los archivos `.c`), C++17 (solo para consumir librerías).
  El estándar lo fija CMake (`.c_std_17`).
- **Librerías base**: GLib para memoria/tipos/errores; GTK 4 solo en la GUI.
- **Comentarios en español**, con el marcado:
  - `[PROYECTO]` = lógica propia de Ana-Trans.
  - `[DEPENDENCIA]` = librería o herramienta de terceros.
  - Los includes se agrupan: primero `/* módulos del proyecto */`, luego
    `/* dependencias (sistema / vcpkg) */`.
- **Errores**: siempre `GError**` en las funciones que pueden fallar; nunca
  códigos de retorno crípticos.
- **Memoria**: funciones `g_*` de GLib (`g_new`, `g_free`, `g_clear_pointer`);
  el `*.h` documenta quién libera cada estructura.
- **Texto de usuario**: en español, directamente (no hay sistema de
  traducciones todavía).
- **Estilo**: 4 espacios, llaves de función en línea propia, `static` para lo
  interno, prototipos estáticos al inicio del `.c` cuando hacen falta.

## Añadir un formato de salida nuevo

1. Crea `src/fmt_<x>.c` con una variable `FormatWriter` (id, label,
   extension, función `write`) y la función `fmt_<x>_register()`.
2. Declara y llama `fmt_<x>_register()` dentro de `formats_init()`
   (`src/formats.c`).
3. Añade el archivo a `add_executable` en `CMakeLists.txt`.
4. El resto (desplegable de la GUI, CLI, configuración) funciona solo.

Modelo a imitar: `src/fmt_markdown.c` (el más corto).

## Añadir un idioma a la interfaz

La interfaz se traduce con **gettext** (módulo `src/i18n.c`); el español es el
idioma base (los `msgid` son las cadenas en español) y el cambio de idioma es
**en caliente** (sin reiniciar). Para añadir un idioma:

1. Crea `po/<codigo>.po` (copia de `po/en.po` como plantilla) y traduce los
   `msgstr`.
2. Completa la cabecera del catálogo: `Language: <codigo>`,
   `X-Display-Name: <nombre propio>` y `X-Text-Direction: ltr` o `rtl`.
3. Ejecuta `./build.sh linux`. Los catálogos y sus metadatos se generan en
   `build/linux/share/transcriptor/locale/`.
4. Ejecuta `./test.sh --check validation-i18n` para validar metadatos, claves y
   placeholders. `ctest --preset linux` comprueba los idiomas, su dirección y
   el cambio de idioma en caliente.

No es necesario modificar `src/`, `CMakeLists.txt` ni las pruebas. El selector
descubre automáticamente cualquier catálogo instalado y obtiene su nombre y
dirección desde los metadatos.

Reglas al añadir/mover textos de la GUI:

- Envuélvelos en `t_("...")` para mensajes dinámicos (estado, progreso) o
  regístralos con `i18n_bind(widget, tipo, "texto base")` para los textos
  estáticos (títulos, botones, placeholders, pestañas).
- Los `msgid` no deben variar entre versiones (el catálogo los referencia);
  cambia el texto en `es.po` y en el código a la vez.
- Los textos con `%s`/`%d` deben mantener los mismos placeholders en todas
  las traducciones (lo comprueba `check-i18n.sh`).

## Añadir un modelo al modo sencillo

1. Añade una entrada a `k_models` en `src/models.c` con `id`, `filename`
   (`ggml-<id>.bin`), `label` y `desc`.
2. Comprueba que `scripts/download-ggml-model.sh` acepta ese `id` (la lista
   está en la variable `models` del script). Si no, añádelo allí.

## Modificar la GUI

- Todo el estado vive en `AppState` (`gui.c`, struct al inicio).
- `build_ui()` crea los widgets; los callbacks se llaman `on_*`.
- Para una preferencia nueva:
  1. Añade getter/setter en `config.c`/`config.h`.
  2. Añade el widget en la pestaña Preferencias de `build_ui()`.
  3. Conecta el callback que llama al setter y programa el guardado con
     `schedule_config_save()` (debounce de 400 ms).
- La barra de progreso y el log se alimentan únicamente desde
  `on_controller_event()`: no escribas en widgets desde otro sitio.

## Depurar

- La **CLI** es la vía más rápida (sin ventanas):
  `./build/linux/transcriptor /tmp/prueba.mp3`.
- `g_print`/`g_printerr` salen por consola; en la GUI el log también se imprime.
- Para problemas de transcripción prueba con el modelo `small` (rápido) y
  `TRANSCRIPT_FORMAT=txt`.
- Para comprobar la disponibilidad real de aceleradores usa
  `./build/linux/transcriptor --list-backends`. CUDA exige NVIDIA; Vulkan
  también puede funcionar con AMD o Intel.
- `gdb ./build/linux/transcriptor` y `valgrind` funcionan con normalidad.

## Qué NO tocar sin entenderlo antes

- Los **handlers de señal** de `cleanup.c`: solo pueden usar operaciones
  async-signal-safe (`unlink`, `rmdir`, `_exit`). Añadir `g_*` ahí es un bug.
- El **bucle de eventos** de `controller.c`: la GUI recibe eventos en su
  hilo; modificar la entrega rompe toda la interfaz.
- La línea `g_setenv ("GDK_BACKEND", "x11", TRUE)` de `main.c`: quitarla hace
  que la GUI no abra en sesiones Wayland con el GTK de vcpkg.

## Windows (estado pendiente)

Los presets `windows` y `windows-debug` están preparados para MSVC x64.
La [guía de compilación](COMPILACION.md#windows-x64-experimental) describe las
herramientas y el flujo de prueba pendiente.
