# e01s01 — Descargar y transcribir URLs públicas desde CLI

**Maturity:** 3 — Countable  
**Type:** feat  
**Risk:** P0  
**BCPs:** 8

## 1. Business narrative

Un usuario que encuentra un video público debe poder obtener su transcripción sin
abrir el navegador para descargarlo manualmente ni instalar Python o yt-dlp.

## 2. Problem statement

El CLI actual interpreta cada argumento posicional como un archivo o una
carpeta local. No existe una frontera segura para adquirir videos remotos ni
un ejecutable yt-dlp gestionado por la aplicación.

## 3. Actors

- Usuario Linux x86_64 que ejecuta Ana-Trans desde terminal.
- GitHub Releases como origen del ejecutable oficial.
- Sitio público soportado por los extractores de yt-dlp.

## 4. User value

Una orden descarga el video, lo conserva y reutiliza el pipeline probado de
ffmpeg y whisper.cpp para producir la transcripción elegida.

## 5. Main flow

1. El usuario pasa una o varias opciones `--url <URL>`.
2. Ana-Trans valida esquema HTTP/HTTPS y arquitectura Linux x86_64.
3. Si falta yt-dlp, obtiene `yt-dlp_linux` y `SHA2-256SUMS`, verifica SHA-256 e instala atómicamente.
4. Descarga cada URL con el perfil MP4 en el directorio configurado.
5. Captura la ruta final que yt-dlp imprime mediante `after_move:filepath`.
6. Combina esas rutas con entradas locales y llama una sola vez a `process_run_batch()`.
7. Conserva los videos y escribe las transcripciones en `OUTPUT_DIR` o la salida existente.

## 6. Alternative and failure flows

- URL no HTTP/HTTPS: rechazo antes de lanzar procesos.
- Arquitectura distinta de x86_64: error explícito sin descargar assets incompatibles.
- Fallo de checksum: se borra el temporal y no se reemplaza un ejecutable válido.
- Sitio no soportado o video no disponible: se reporta por URL y las demás entradas continúan.
- Archivo de video ya existente: no se sobrescribe ni se crea una copia numerada.
- Sin modelo Whisper: se conserva el video descargado y el CLI falla como hoy antes de transcribir.

## 7. Requirements

### ADDED: Entrada de URL pública en CLI

Ana-Trans debe aceptar `--url <http-or-https-url>` de forma repetible y permitir
mezclar URLs con archivos locales.

### ADDED: Ejecutable yt-dlp gestionado

Ana-Trans debe instalar el asset oficial `yt-dlp_linux` bajo
`$XDG_DATA_HOME/anatrans/tools/yt-dlp`, después de validar el checksum publicado
para el mismo release.

### ADDED: Conservación separada de video y transcripción

El video debe permanecer en XDG Videos/Ana-Trans o en `--download-dir`; la
transcripción debe permanecer en la carpeta de salida existente.

### MODIFIED: Entradas procesables por el CLI

**Before:** Solo se aceptan archivos y carpetas locales de audio/video.  
**After:** Se aceptan esos mismos recursos y, explícitamente mediante `--url`,
URLs públicas que se resuelven a rutas locales antes del lote.

## 8. External dependencies

- `yt-dlp` `[OK]`, ejecutable standalone oficial, no biblioteca enlazada.
- GitHub Releases para instalación inicial solicitada por el usuario.
- ffmpeg existente para combinación de pistas y conversión a WAV.

Detalle verificado: `yt-dlp_linux` soporta Linux x86_64 con glibc 2.17+ y el
repositorio publica `SHA2-256SUMS` junto al asset.

## 9. Architecture

Se añadirá `src/download.c/.h` como única frontera con yt-dlp. Su propósito será
resolver el directorio, asegurar el ejecutable y convertir una URL en una ruta
local. Sus callers serán `main.c` y `controller.c` en la historia GUI.

**Reason for Depth:** una frontera dedicada evita duplicar instalación,
validación, argumentos y parsing entre CLI y GUI, y permite probar procesos
externos sin cargar Whisper.

`process_run_batch()` no conocerá URLs y conservará su contrato de rutas locales.

## 10. Data and configuration

- Binario: `$XDG_DATA_HOME/anatrans/tools/yt-dlp`.
- Temporal de instalación: mismo directorio con sufijo temporal impredecible.
- Videos: `g_get_user_special_dir(G_USER_DIRECTORY_VIDEOS)/Ana-Trans`.
- Fallback: `~/Videos/Ana-Trans`.
- Override CLI: `--download-dir <ruta>`, solo para esa ejecución.
- Preferencia persistente será añadida por e01s02.

## 11. CLI interface

```text
transcriptor --url URL [--url URL...] [--download-dir DIR] [archivo|carpeta...]
```

La ayuda documentará alcance público, no-playlist, destino y conservación del video.

## 12. Security and trust boundaries

- Solo esquemas HTTP y HTTPS.
- URL pasada como argumento después de `--`; nunca `sh -c`.
- Checksum SHA-256 obligatorio antes de `chmod` y rename.
- Descarga a temporal y rename atómico.
- No cookies, credenciales, cabeceras personalizadas ni secretos en logs.
- El nombre final lo genera yt-dlp dentro del directorio controlado.
- Pruebas con caracteres de shell demostrarán ausencia de interpretación.

## 13. Error handling

Los errores deben identificar la fase: instalación, checksum, ejecución,
compatibilidad del sitio, ruta final o transcripción. `GError **` será el contrato
de fallos del módulo nuevo. Una URL fallida no elimina videos correctos.

## 14. Progress and observability

El CLI imprimirá fases por URL: preparando herramienta, descargando, descargado y
transcribiendo. No se promete porcentaje exacto en la primera versión. La salida
completa de yt-dlp se reservará para errores, sin exponer parámetros sensibles.

## 15. Compatibility

- Se preservan archivos y carpetas posicionales.
- Se preservan `--backend`, `--list-backends` y variables actuales.
- Linux x86_64 es el único target de esta historia.
- Se documentará la futura selección de `yt-dlp.exe` para Windows.

## 16. Test strategy

Los tests no accederán a Internet. Un ejecutable yt-dlp falso verificará argv,
creará un MP4 fixture e imprimirá su ruta final. Fixtures de checksum probarán
instalación válida, corrupción y preservación del binario anterior.

## 17. Acceptance criteria

### Scenario: URL pública descargada y transcrita

```gherkin
Given un yt-dlp válido y una URL HTTPS pública compatible
When el usuario ejecuta transcriptor --url URL
Then el video MP4 queda en Videos/Ana-Trans
And la ruta descargada entra al pipeline de transcripción
And la transcripción queda en la carpeta OUTPUT_DIR configurada
```

### Scenario: video existente

```gherkin
Given que el video con título e identificador ya existe
When se procesa nuevamente la misma URL
Then el archivo no se sobrescribe
And no aparece una copia duplicada
And el archivo existente puede transcribirse
```

### Scenario: checksum inválido

```gherkin
Given que el asset descargado no coincide con SHA2-256SUMS
When Ana-Trans intenta instalar yt-dlp
Then la instalación falla
And no queda un ejecutable parcial
And un ejecutable válido anterior no es reemplazado
```

### Scenario: URL hostil

```gherkin
Given una URL HTTPS que contiene caracteres interpretables por un shell
When Ana-Trans invoca yt-dlp
Then la URL llega como un único argumento literal
And no se ejecuta ningún comando adicional
```

### Scenario: archivo local sin regresión

```gherkin
Given un archivo multimedia local válido
When se ejecuta el CLI sin --url
Then el comportamiento y la salida coinciden con el flujo anterior
```

## 18. Out of scope

Cookies, autenticación, playlists, selector avanzado de calidad, actualización
silenciosa, traducción, subtítulos y Windows.

## 19. Risks

- Cambios frecuentes de sitios: mostrar stderr y permitir reemplazo explícito del binario en una entrega futura.
- Licencia del binario PyInstaller: documentar GPLv3+ y no incrustarlo en el repositorio.
- Salida de yt-dlp cambiante: usar `--print after_move:filepath`, no analizar texto humano.
- Disco insuficiente: conservar error y no iniciar Whisper con una ruta incompleta.

## 20. Implementation steps

1. Añadir fixtures y tests de frontera para instalación, checksum e invocación literal → verify: `./test.sh --test download_test`
2. Implementar `download.c/.h` y registrar el módulo en CMake → verify: `cmake --build --preset linux`
3. Extender CLI con `--url` y `--download-dir` conservando entradas locales → verify: `./test.sh --test cli_download_test`
4. Actualizar ayuda y documentación de dependencia/licencia → verify: `rg -q 'yt-dlp_linux' README.es.md docs/DEPENDENCIAS.md`
5. Ejecutar validación completa sin regresiones → verify: `./test.sh`

## Verification Script (Step-by-Step)

1. Configurar un modelo Whisper válido.
2. Ejecutar una URL pública corta con `--url`.
3. Confirmar que el MP4 queda en `~/Videos/Ana-Trans`.
4. Confirmar que la transcripción queda en la salida configurada.
5. Repetir y comprobar que no aparece una segunda copia.
6. Ejecutar un archivo local para confirmar compatibilidad anterior.
