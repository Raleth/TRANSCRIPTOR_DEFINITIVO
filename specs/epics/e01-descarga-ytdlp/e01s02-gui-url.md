# e01s02 — Descargar y transcribir URLs públicas desde GUI

**Maturity:** 3 — Countable  
**Type:** feat  
**Risk:** P0  
**BCPs:** 8

## 1. Business narrative

Un usuario de escritorio debe poder pegar una URL pública, elegir dónde conservar
el video y obtener su transcripción sin utilizar la terminal ni congelar la GUI.

## 2. Problem statement

La GUI actual solo mantiene una cola de rutas locales. El controlador conoce
transcripciones y descargas de modelos, pero no trabajos compuestos que primero
resuelvan URLs a archivos locales.

## 3. Actors

- Usuario de la interfaz GTK.
- Controlador en hilo de trabajo.
- Módulo de descarga creado en e01s01.
- Pipeline local existente de ffmpeg y whisper.cpp.

## 4. User value

La misma capacidad del CLI se presenta con controles accesibles, estado visible y
una carpeta de videos persistente.

## 5. Main flow

1. El usuario pega una URL HTTP/HTTPS en la vista principal y la añade a la cola.
2. Puede conservar la carpeta predeterminada o elegir otra en Preferencias.
3. Al pulsar Procesar, el controlador descarga las URLs en segundo plano.
4. Cada ruta final se añade al conjunto de archivos locales del trabajo.
5. El controlador ejecuta el lote de transcripción existente.
6. La GUI informa descarga, transcripción, éxito y errores desde callbacks del main loop.
7. El video permanece en la carpeta de videos y la transcripción en la salida configurada.

## 6. Alternative and failure flows

- Campo vacío o esquema inválido: validación inmediata sin iniciar trabajo.
- Una URL falla: se marca su fila con error y las restantes pueden continuar.
- yt-dlp falta: el mismo worker instala y valida el standalone antes de descargar.
- El usuario cierra la ventana durante el trabajo: se conserva la política actual de esperar al worker.
- Directorio elegido no puede crearse: error visible y ninguna descarga parcial se presenta como completa.

## 7. Requirements

### ADDED: Cola de URLs en GUI

La vista principal debe admitir una o varias URLs públicas además de archivos locales,
mostrando suficiente información para distinguir ambos tipos.

### ADDED: Carpeta persistente de videos

Preferencias debe mostrar el directorio de videos, permitir seleccionarlo y guardar
`download-dir` en `config.ini`.

### MODIFIED: Trabajo del controlador

**Before:** `ControllerJob` contiene exclusivamente rutas locales y comienza cargando Whisper.  
**After:** puede contener URLs; el worker las descarga primero, obtiene rutas locales y
solo entonces llama al pipeline existente.

### MODIFIED: Eventos de progreso

**Before:** las fases visibles son modelo, conversión, transcripción y finalización.  
**After:** se añaden preparación de yt-dlp y descarga, manteniendo la entrega de eventos
por `g_idle_add` y sin actualizar widgets desde el worker.

## 8. External dependencies

Reutiliza `yt-dlp` `[OK]`, ffmpeg y el módulo `download.c/.h` de e01s01. No añade
dependencias de CMake ni bibliotecas de red adicionales.

## 9. Architecture

`gui.c` conservará URLs como datos de entrada y construirá un `ControllerJob`
extendido. `controller.c` será el único orquestador GUI del flujo descarga → rutas
locales → `process_run_batch()`.

**Reason for Depth:** extender el trabajo del controlador es necesario para mantener
las operaciones bloqueantes fuera de GTK y preservar una única política de eventos.

El módulo `download.c` no conocerá widgets ni gettext.

## 10. Data and configuration

Nueva clave:

```ini
[preferences]
download-dir=/ruta/elegida
```

Prioridad propuesta:

```text
ANATRANS_DOWNLOAD_DIR > config.ini > XDG Videos/Ana-Trans > ~/Videos/Ana-Trans
```

La selección GUI se persiste mediante el debounce existente de `config_save()`.
`--download-dir` del CLI sigue siendo un override por ejecución y no modifica la
preferencia silenciosamente.

## 11. GUI interface

- Campo URL en la vista principal.
- Botón “Añadir URL”.
- Filas distinguibles para archivos y URLs.
- Preferencia “Carpeta de videos descargados”.
- Botón selector de carpeta.
- Estados traducibles para preparar, descargar, transcribir y completar.

## 12. Security and trust boundaries

- La GUI acepta únicamente URL HTTP/HTTPS.
- No muestra ni solicita cookies o credenciales.
- No concatena URL en comandos.
- El ejecutable sigue sujeto a checksum e instalación atómica.
- Los mensajes no deben volcar contenido potencialmente sensible fuera de lo necesario.
- Nuevas cadenas y paths deben tratarse como datos, no como markup GTK.

## 13. Error handling

Los errores por URL se asocian a su fila. Un fallo de descarga no se presenta como
fallo de Whisper. Si ninguna URL produce archivo y no hay entradas locales, el trabajo
termina con un resumen fallido y la GUI vuelve a habilitar controles.

## 14. Progress and observability

Eventos nuevos diferenciarán `preparando-descarga` y `descargando`. El porcentaje
puede ser indeterminado en esta versión; la barra puede pulsar o mostrar fase. Cada
cambio de widgets ocurre en `on_controller_event()`.

## 15. Compatibility

- Selección de archivos y carpetas locales continúa disponible.
- Preferencias existentes conservan sus valores.
- Catálogos incompletos usan msgid español como fallback.
- Linux/X11 sigue siendo el target de referencia.
- Fase futura Windows: seleccionar asset `.exe`, adaptar permisos/rutas y añadir preset de pruebas.

## 16. Test strategy

Tests del controlador usarán un downloader falso y un procesador sustituible o fixture
mínimo para verificar orden de fases y que eventos se despachan en el main loop. Tests
de configuración usarán `XDG_CONFIG_HOME`, `XDG_DATA_HOME` y `XDG_VIDEOS_DIR`
temporales. El check i18n validará todas las cadenas nuevas.

## 17. Acceptance criteria

### Scenario: flujo completo desde GUI

```gherkin
Given una URL pública compatible y configuración válida
When el usuario la añade y pulsa Procesar
Then la ventana permanece receptiva
And se muestran las fases de descarga y transcripción
And el video y la transcripción aparecen en sus carpetas respectivas
```

### Scenario: carpeta personalizada persistente

```gherkin
Given que el usuario selecciona una carpeta de videos
When cierra y vuelve a abrir Ana-Trans
Then la carpeta seleccionada continúa configurada
And las descargas nuevas se guardan allí
```

### Scenario: descarga fallida

```gherkin
Given una URL pública no soportada por yt-dlp
When se procesa la cola
Then la fila muestra un error de descarga
And los controles vuelven a estar disponibles
And las demás entradas válidas pueden completarse
```

### Scenario: interfaz segura por hilos

```gherkin
Given una descarga en curso
When el worker publica progreso
Then los widgets solo se modifican desde callbacks del main loop
And la GUI no queda bloqueada por el proceso externo
```

### Scenario: entradas locales conservadas

```gherkin
Given una cola formada únicamente por archivos locales
When el usuario pulsa Procesar
Then no se invoca yt-dlp
And el comportamiento coincide con la versión anterior
```

## 18. Out of scope

Vista previa, miniaturas, metadatos remotos previos, cancelación inmediata, cookies,
playlists, calidad avanzada, actualizador automático y Windows funcional.

## 19. Risks

- `gui.c` ya es grande: añadir solo controles y callbacks indispensables; no crear un framework de vistas.
- Vida útil del `ControllerJob`: copiar URLs igual que las rutas antes de lanzar el hilo.
- Cierre durante descarga: conservar la política actual y documentar la espera.
- Traducciones: mantener msgid español estable y actualizar la totalidad de los catálogos.

## 20. Implementation steps

1. Añadir tests de configuración aislados para default XDG, fallback y persistencia → verify: `./test.sh --test download_config_test`
2. Añadir tests del controlador para descarga previa, copia de URLs, fases y fallos parciales → verify: `./test.sh --test controller_download_test`
3. Extender config y controller manteniendo process como consumidor de rutas locales → verify: `./test.sh --test controller_download_test`
4. Añadir controles GUI, selector y filas de URL con cadenas gettext → verify: `./test.sh --group validation`
5. Actualizar documentación y registrar explícitamente la fase Windows → verify: `rg -qi 'Windows' docs/BACKENDS.md README.es.md`
6. Ejecutar la regresión completa → verify: `./test.sh`

## Verification Script (Step-by-Step)

1. Abrir Ana-Trans sin argumentos.
2. Elegir una carpeta temporal para videos en Preferencias.
3. Añadir una URL pública corta y pulsar Procesar.
4. Confirmar que la ventana se puede mover y repintar durante la descarga.
5. Confirmar el MP4 en la carpeta elegida y la transcripción en la salida actual.
6. Reiniciar y confirmar que la carpeta elegida persiste.
7. Procesar un archivo local y confirmar que yt-dlp no interviene.
