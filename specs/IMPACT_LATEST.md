# Evaluación de impacto: descarga y transcripción por URL

## Target

Se ampliarán `src/main.c`, `src/gui.c`, `src/controller.c/.h`, `src/config.c/.h`,
`CMakeLists.txt`, catálogos gettext y documentación. Se añadirá un módulo
`src/download.c/.h` como frontera única con el ejecutable standalone de yt-dlp.

## Propósito de los módulos existentes

- `main.c`: selecciona GUI o CLI, interpreta opciones y prepara lotes locales.
- `gui.c`: construye widgets y transforma acciones del usuario en trabajos del controlador.
- `controller.c`: ejecuta trabajo pesado en `GThread` y publica eventos al main loop.
- `config.c`: resuelve env > config.ini > valor predeterminado y persiste preferencias.
- `process.c`: recibe rutas locales, convierte con ffmpeg y transcribe con whisper.cpp.

## Callers y dependientes

- `main.c` llama directamente a `batch`, `config`, `backend` y `process`.
- `gui.c` llama a `config` y `controller`.
- `controller.c` llama a `models` y `process`.
- `process.c` depende de que todas sus entradas sean rutas locales válidas.
- CMake y los tests dependen de los scripts originales de `scripts/`; esa carpeta
  fue restaurada antes de planificar.

## Contratos que deben preservarse

1. Sin argumentos, el programa abre la GUI.
2. Los argumentos locales continúan aceptando archivos y carpetas.
3. `process_run_batch()` sigue recibiendo exclusivamente rutas locales.
4. El modelo Whisper se carga una sola vez por lote.
5. Ningún widget GTK se actualiza desde un hilo de trabajo.
6. Los eventos del controlador llegan mediante el main loop.
7. La carpeta de transcripciones conserva la prioridad `OUTPUT_DIR > config > defecto`.
8. Los WAV temporales continúan bajo responsabilidad de `cleanup.c`.
9. Las cadenas nuevas de GUI pasan por gettext.

## Dependientes afectados

- `src/main.c`: parser CLI y composición de archivos locales más descargas.
- `src/gui.c`: estado de URLs, controles, preferencias y presentación de eventos.
- `src/controller.c/.h`: trabajo compuesto descarga → transcripción.
- `src/config.c/.h`: nueva preferencia `download-dir` y resolución XDG.
- `src/process.c`: no debe cambiar su API salvo que las pruebas revelen una necesidad.
- `CMakeLists.txt`: registrar el nuevo módulo y tests.
- `po/*.po` y `po/transcriptor.pot`: textos nuevos.

## Cobertura existente

- `qa/tests/integration/backend`: cubre backends, no descargas.
- `qa/tests/integration/i18n-*`: cubre catálogos y layout.
- No existe cobertura del parser CLI, controlador o pipeline con procesos externos.

## Brechas de pruebas

- Instalación atómica y checksum del ejecutable.
- Invocación sin shell y tratamiento de URLs maliciosas.
- Captura de la ruta final emitida por yt-dlp.
- Archivo existente y ausencia de duplicados.
- Error de red, sitio no compatible y salida inesperada.
- Persistencia de la carpeta de videos.
- Composición de entradas locales y descargadas.
- Secuencia de eventos de GUI.

## Risk: High

La función toca dos entradas de usuario, ejecuta código descargado, modifica CLI y
GUI y enlaza un servicio externo con el pipeline principal. La cobertura actual
no prueba esas fronteras.

## Recommended action

Proceder con dos historias verticales, empezando por CLI y pruebas con dobles
locales. La validación SHA-256, instalación atómica, `argv` sin shell y límites
HTTP/HTTPS son requisitos de la primera historia, no endurecimiento diferido.
