# BUG-2026-09-15T123000: el modelo large-v3-turbo no carga (descarga truncada sin verificación)

## Problem

El modelo más pesado y preciso (`large-v3-turbo`) falla al cargar en el
momento de transcribir. Lo esperado es que los 3 modelos del catálogo
carguen correctamente tras la descarga. Reproducción: modo sencillo con
`easy-model=large-v3-turbo` y transcribir cualquier WAV:

```
whisper_model_load: ERROR not all tensors loaded from model file - expected 587, got 281
No se pudo cargar el modelo de whisper: ~/.local/share/anatrans/models/ggml-large-v3-turbo.bin
```

## Root Cause Analysis

- El archivo `ggml-large-v3-turbo.bin` local ocupa 729 190 400 bytes;
  el tamaño real en HuggingFace es 1 624 555 275 bytes (45 % truncado).
  Los otros dos modelos (`medium`, `small`) tienen el tamaño correcto.
- Origen de la truncación: `scripts/download-ggml-model.sh` (script
  upstream de whisper.cpp) descarga con `curl -L` sin `--fail`, sin
  reintentos y sin verificación; una conexión cortada deja un fichero a
  medias y el script termina con éxito.
- Factor que lo perpetúa: `models_is_downloaded()` solo comprueba
  existencia del fichero, así que el fichero parcial se considera
  descargado para siempre y el error solo aparece al transcribir, con un
  mensaje críptico de tensores.
- Riesgo: medio. Sin pérdida de datos del usuario, pero deja la función
  principal (transcribir con el modelo preciso) rota silenciosamente.

Security impact: NONE. No hay ruta de explotación (el fichero truncado
solo produce un error de carga de whisper.cpp).

## TDD Fix Plan

1. **RED**: test `qa/tests/integration/models/test.c` — el catálogo
   declara `expected_bytes > 0` para los 3 modelos, y
   `models_is_downloaded()` rechaza un fichero con tamaño incorrecto.
   **GREEN**: añadir campo `expected_bytes` a `KnownModel` y comparar el
   tamaño en `models_is_downloaded()`.
   **verify**: `./test.sh --test models_test`
2. **RED**: mismo test — para cada modelo del catálogo cuyo fichero
   exista en `models_get_dir()`: si el tamaño no coincide, fallo con
   mensaje accionable (re-descargar); si coincide, `whisper_init` debe
   cargarlo (detecta tensores corruptos aunque el tamaño sea correcto).
   **GREEN**: ya cubierto por el tamaño en (1); la carga real no requiere
   código nuevo, solo el test.
   **verify**: `./test.sh --test models_test`
3. **RED**: check `qa/checks/` — el script de descarga debe usar
   `curl --fail --retry` / `wget --continue` (grep de banderas).
   **GREEN**: añadir `--fail --retry 3` a curl y `--continue --tries=3`
   a wget en `scripts/download-ggml-model.sh`.
   **verify**: `./test.sh --check validation-download-flags`
4. Reparación del equipo del usuario: borrar el fichero truncado y
   re-descargar `large-v3-turbo` (la app lo hará sola al detectar el
   tamaño incorrecto, o manualmente con el script).

## Acceptance Criteria

- [ ] `models_is_downloaded()` devuelve FALSE para ficheros incompletos
- [ ] El test de integración falla con mensaje claro si un modelo existe
      pero está truncado o no carga
- [ ] El script de descarga no reporta éxito con descarga parcial
- [ ] Los 3 modelos cargan correctamente en la máquina de desarrollo
- [ ] Todos los tests existentes siguen pasando

## Resolution

Corregido el 2026-09-15:
- `KnownModel.expected_bytes` + `models_file_is_valid()`; `models_is_downloaded()`
  y `models_download()` rechazan ficheros truncados (y borran el truncado
  para re-descargar).
- `scripts/download-ggml-model.sh`: curl `--fail --retry 3 --continue-at -`,
  wget/wget2 `--continue --tries=3`.
- Test de integración `qa/tests/integration/models/` (3 subtests).
- Modelo re-descargado: 1 624 555 275 bytes exactos; los 3 modelos cargan
  y `./test.sh` pasa 9/9.
