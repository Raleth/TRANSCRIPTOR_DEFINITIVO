# Arquitectura de Ana-Trans

## Propósito

Ana-Trans transcribe audio y video a texto. El pipeline es siempre el mismo:

```
entrada (audio/video)
      │  ffmpeg        (conversión)
      ▼
WAV PCM16 mono 16 kHz   (carpeta temporal, se borra al terminar)
      │  whisper.cpp + backend seleccionado (transcripción)
      ▼
TranscriptDocument      (segmentos: texto + tiempos)
      │  FormatWriter  (txt / markdown / latex / docx / pdf)
      ▼
<nombre>_transcripcion.<ext>   (en la carpeta de salida)
```

Se usa igual desde la **GUI GTK** y desde la **CLI**; cambia solo quién
reúne los archivos de entrada y quién muestra el resultado.

## Mapa de módulos

La CLI y GTK comparten el motor y los escritores. [CMake](../CMakeLists.txt) fija
`ana_platform` para el destino solicitado y compila cada fuente de producción
una vez. Los adaptadores incluyen un contrato interno común. El [informe
técnico](MIGRACION_MULTIPLATAFORMA.md) detalla la selección y las pruebas.

| Destino CMake | Código común | Parte nativa |
|---|---|---|
| `ana_download` | Configuración, catálogo, gestión de herramientas, transferencias y recursos | Argumentos, lanzamiento de procesos, ubicación del ejecutable y HTTP |
| `ana_core` | Lotes, audio, Whisper, aceleración, eventos, formatos, limpieza e idiomas | Bloqueo e interrupciones, entorno de gettext |
| `ana_gui` | Ventana y cola GTK | Preparación del escritorio |
| `transcriptor` | Arranque y CLI | Comportamiento de `--auto` y su texto de ayuda |

En Linux, `--auto` entrega las rutas a la aplicación activa por el bus de
sesión. Sin receptor las procesa en la CLI. En Windows ejecuta el lote local.
La detección de un escritorio solo se realiza para el arranque sin argumentos.

```
                   Entrada (carpeta / archivos sueltos)
                               │
                               ▼
   ┌──────────────────────────────────────────────────────────┐
   │  main.c (arranque)                                       │
   │   • sin argumentos → GUI (gui.c)                         │
   │   • con rutas      → CLI (batch.c + process.c)           │
   │   • con --url      → descarga (download.c) y luego lote  │
   └───────────────────────────────┬──────────────────────────┘
                                   │
   ┌───────────────────────────────▼──────────────────────────┐
   │  gui.c — ventana GTK4, pestañas y widgets                │
   │   • construye el ControllerJob con lo elegido            │
   │   • pinta los eventos del motor (progreso, log)          │
   │   • NO ejecuta ffmpeg ni whisper                         │
   └───────────────────────────────┬──────────────────────────┘
                                   │ controller_start (hilo aparte)
   ┌───────────────────────────────▼──────────────────────────┐
   │  controller.c — motor asíncrono (sin dependencia de GTK) │
   │   • lanza process_run_batch en un GThread                │
   │   • descarga las URLs del trabajo (download.c) antes     │
   │   • devuelve eventos a la GUI vía g_idle_add             │
   │   • también lanza la descarga de modelos                 │
   └───────────────────────────────┬──────────────────────────┘
                                   │ process_run_batch
   ┌───────────────────────────────▼──────────────────────────┐
   │  process.c — el lote, archivo por archivo:               │
   │   1) audio.c: ffmpeg → WAV (en dir temporal de cleanup)  │
   │   2) transcribe.c: whisper → TranscriptDocument          │
   │   3) fmt_*.c: escribe el archivo de salida               │
   └──────────────────────────────────────────────────────────┘
```

## Módulos de apoyo

| Módulo | Responsabilidad | Lo usa |
|---|---|---|
| `batch.c` | Enumerar/filtrar/ordenar archivos de audio/video | `main.c`, `gui.c`, `controller.c` |
| `transfer.c` | Copia local, validación, temporales e instalación. Delega HTTP en `transfer/` | `models.c`, `download.c` |
| `launch.c` | Contrato síncrono para capturar un flujo y el estado de salida | `audio.c`, `download.c`, `transfer/transfer_linux.c` |
| `resource_path.c` | Búsqueda relativa al ejecutable de desarrollo o instalado | `config.c`, `i18n.c` |
| `download.c` | yt-dlp standalone gestionado + descarga de URLs públicas | `main.c`, `controller.c` |
| `config.c` | Preferencias: env > `config.ini` > valor por defecto | casi todos |
| `audio.c` | Conversión a WAV con ffmpeg | `process.c` |
| `transcribe.c` | Carga el modelo whisper y transcribe un WAV | `process.c` |
| `backend.c` | Detectar y seleccionar CPU/OpenBLAS/CUDA/Vulkan | `main.c`, `gui.c`, `process.c`, `transcribe.c` |
| `formats.c` | Registro de formatos y escritura de archivos | todos |
| `fmt_*.c` | Un escritor de formato cada uno | `formats.c` |
| `models.c` | Catálogo de modelos del modo sencillo + descarga | `gui.c`, `controller.c`, `config.c` |
| `cleanup.c` | Carpeta temporal de WAV + limpieza ante señales | `process.c` |
| `i18n.c` | Internacionalización (gettext): catálogos, metadatos, cambio en caliente y RTL | `gui.c` |

## Modos de modelo

- **Modo personalizado** (`model-mode=custom`): el usuario indica la ruta a un
  `.bin` de whisper.cpp (campo de la GUI o `WHISPER_MODEL`).
- **Modo sencillo** (`model-mode=easy`, el **valor por defecto**): hay 3
  modelos conocidos en `models.c` (Preciso/Equilibrado/Rápido). Se descargan
  automáticamente los que falten en la GUI. La CLI prepara el modelo seleccionado.
  Se guardan en `g_get_user_data_dir()/anatrans/models` y la GUI muestra su estado.

## Configuración

`config.c` resuelve cada valor en este orden:

1. **Variable de entorno** (override explícito, útil en CLI).
2. **Archivo de preferencias** del usuario
   (`$XDG_CONFIG_HOME/anatrans/config.ini`, p. ej. `~/.config/anatrans/`).
3. **Valor por defecto** del código.

La GUI guarda con *debounce*: al cambiar una preferencia se programa un
`g_timeout_add` (400 ms) que llama a `config_save()` si no se vuelve a
cambiar. No hay botón "Guardar".

La preferencia `transcription-backend` acepta `auto`, `cpu`, `openblas`,
`cuda` y `vulkan`. `backend.c` separa soporte compilado de disponibilidad en
runtime: CUDA exige una GPU NVIDIA; Vulkan puede funcionar con AMD, NVIDIA o
Intel. Los backends inaccesibles se desactivan en la GUI. En modo automático la
prioridad es CUDA → Vulkan → OpenBLAS → CPU.

## Localización

Los catálogos de interfaz viven en `po/` y usan español como idioma base.
Además de las traducciones, cada cabecera `.po` declara `Language`,
`X-Display-Name` y `X-Text-Direction`. Durante la compilación,
`cmake/BuildCatalog.cmake` genera el `.mo` y un archivo `transcriptor.lang` con esos
metadatos. La GUI descubre ambos recursos dinámicamente; añadir un catálogo no
requiere registrarlo en el código, CMake ni las pruebas.

## Entrada de carpetas

Confirmar **Transcribir carpeta** llama a `controller_start_folder`. Este
enumera los medios del primer nivel y lanza `controller_start` con una
copia de las opciones, solo esos archivos y cero URL. La salida relativa
se resuelve dentro de la carpeta. La cola manual y su ruta de salida
se conservan para **Procesar**. Cancelar, elegir una carpeta sin medios
compatibles o encontrar un trabajo en curso deja el motor como estaba.

## Concurrencia

- El **motor** (`controller.c`) corre en un `GThread`. Nunca toca widgets:
  solo publica eventos.
- Los eventos se entregan a la GUI en el **hilo del main loop** mediante
  `g_idle_add`; el callback de la GUI solo pinta.
- `controller_shutdown` espera al hilo e invalida eventos todavía pendientes
  de esa sesión. El cierre de la ventana se aplaza mientras haya trabajo.
- `cleanup.c` registra una salida con `atexit` y protege cada directorio de
  lote con un marcador bloqueado. Los adaptadores vigilan `SIGINT` y `SIGTERM`.
  Linux incluye `SIGHUP`. Un barrido posterior exige que el directorio tenga
  más de una hora, contenga el marcador y se pueda adquirir su bloqueo.

## Decisiones de diseño clave

1. **`controller.c` no depende de GTK**: el trabajo pesado es agnóstico de la
   interfaz; la GUI es solo una "pantalla" de eventos.
2. **WAV intermedios en carpeta temporal** (`cleanup.c`): la carpeta de salida
   del usuario solo recibe los documentos finales.
3. **El modelo whisper se carga una vez por lote** y se reutiliza en todos los
   archivos (aunque ahorrar memoria sea relevante, evita el coste de carga).
4. [El adaptador de escritorio de Linux](../src/app/desktop_linux.c) prepara
   X11 para GTK. En Wayland se necesita XWayland.
5. Cada escritor recibe una ruta provisional dentro del lote. Tras escribir,
   `process.c` copia el resultado sin reemplazar el destino. Si está ocupado,
   intenta `_2`, `_3` y sucesivos antes de la extensión.
