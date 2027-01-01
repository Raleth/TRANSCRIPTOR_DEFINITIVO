# Guía de desarrollo

Objetivo de este documento: que una persona sin contexto pueda **compilar,
entender y modificar** Ana-Trans con seguridad.

## Compilar

Prepara las herramientas y vcpkg según la [guía de compilación](COMPILACION.md).
Ejecuta los comandos desde la raíz de tu copia local.

| Plataforma | Release | Debug |
|---|---|---|
| Linux x64 (Bash) | `./build.sh linux` | `./build.sh linux --debug` |
| Windows x64 (CMD con MSVC) | `cmake --preset windows && cmake --build --preset windows --parallel 4 && ctest --preset windows` | `cmake --preset windows-debug && cmake --build --preset windows-debug --parallel 4 && ctest --preset windows-debug` |

La réplica del [mini PC](COMPILACION.md#mini-pc-con-windows) usa directorios
externos para ambas compilaciones.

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

El archivo central de cada módulo define las decisiones comunes. Las
funciones privadas de una unidad son `static`. Las llamadas entre unidades
tienen prototipo en un encabezado público o en un contrato interno.
Consulta el [inventario](INVENTARIO_FUNCIONES.md) y el
[informe de migración](MIGRACION_MULTIPLATAFORMA.md).

## Añadir una operación o un sistema

1. Comprueba si la biblioteca estándar, GLib/GIO o un módulo existente ya
   resuelven la operación. En ese caso añade una sola implementación.
2. Si solo difiere un paso, declara ese paso en `<nombre>_platform.h`.
   Documenta errores, memoria, hilo y duración de cada parámetro. Usa un tipo
   opaco cuando cambie la representación del recurso.
3. Incluye ese mismo encabezado en las variantes `_linux.c` y `_windows.c`.
   La llamada central usa el nombre del contrato. Declara las dos rutas en
   CMake mediante una sola entrada `src/<módulo>/<nombre>_${ana_platform}.c`
   dentro del destino propietario.
4. Enlaza la prueba con `ana_download`, `ana_core` o `ana_gui`. Prueba un caso
   válido, un fallo y la liberación de recursos en ambos sistemas.
5. Para una plataforma adicional, amplía la selección al inicio de CMake,
   incorpora las variantes de los ocho contratos, revisa herramientas, enlace,
   instalación y presets. Actualiza también la lista y el patrón de sufijos en
   [la comprobación de arquitectura](../qa/tests/architecture/check.cmake).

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
3. Añade el archivo a `ana_core` en `CMakeLists.txt`.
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
3. Compila el perfil elegido. Los catálogos y sus metadatos se generan en
   `share/transcriptor/locale/` dentro del directorio de compilación.
4. En Linux, ejecuta `./test.sh --check validation-i18n` para validar metadatos,
   claves y marcadores de formato. En ambos sistemas, CTest comprueba los
   idiomas, su dirección y el cambio de idioma en caliente.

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
   (`ggml-<id>.bin`), `label`, `desc`, tamaño en bytes y SHA-256.
2. Contrasta el tamaño y el SHA-256 con la publicación del modelo y verifica la descarga desde un perfil vacío en ambos sistemas.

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

Para aislar un problema de transcripción, prueba un archivo local en la
consola y salida de texto. Los ejemplos usan los binarios Debug y el modelo
configurado. Para usar `small`, elige **Rápido** en la pestaña **Transcripción** del modo sencillo.

**Linux (Bash)**

```sh
./build/linux-debug/transcriptor --list-backends
TRANSCRIPT_FORMAT=txt ./build/linux-debug/transcriptor "prueba.mp3"
```

**Windows (CMD)**

```bat
build\windows-debug\transcriptor.exe --list-backends
set "TRANSCRIPT_FORMAT=txt"
build\windows-debug\transcriptor.exe "prueba.mp3"
set "TRANSCRIPT_FORMAT="
```

En CMD, `set` afecta a la sesión actual. La última línea elimina la variable.
`g_print` y `g_printerr` escriben en consola. Para investigar problemas de
memoria en Linux puedes usar GDB o Valgrind.

## Qué NO tocar sin entenderlo antes

- Los manejadores de `src/cleanup/` usan las rutas preparadas antes de la
  interrupción. Mantén fuera de ellos GLib, las reservas y los mensajes.
- El **bucle de eventos** de `controller.c`: la GUI recibe eventos en su
  hilo; modificar la entrega rompe toda la interfaz.
- En Linux, el puerto GTK de vcpkg usa X11. Conserva la preparación en
  `src/app/desktop_linux.c` mientras se necesite XWayland.

## Windows

Windows 11 x64 sigue en fase experimental. Los perfiles `windows` y
`windows-debug` compilaron con MSVC y pasaron las pruebas de transcripción
por consola. Para comprobar la interfaz, repite la
[prueba de ventana desde el escritorio](COMPILACION.md#comprobar-la-ventana-de-windows).
