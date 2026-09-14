# e02s03 — Robustez de rutas y lote masivo desde el menú

**Maturity:** 3 — Countable  
**Type:** feat  
**Risk:** P1  
**BCPs:** 5

## 1. Business narrative

El menú contextual puede entregar 200 rutas con espacios, acentos y formats
variados. La entrada al pipeline debe filtrar y rechazar por archivo sin
abortar el lote.

## 2. Problem statement

El lote actual asume rutas ya validadas por la GUI (diálogo de archivos). La
vía del menú entrega rutas arbitrarias del SO: hay que validar formato,
existencia y codificación en el punto de entrada común.

## 3. Actors

- Explorador de archivos del SO (origen de las rutas).
- Punto de entrada común (`main.c` → `process_run_batch` / `controller`).
- `batch.c` (fábrica de lista de archivos).

## 4. User value

Lotes grandes y nombres problemáticos funcionan; un archivo inválido no
arruina los otros 199.

## 5. Main flow

1. En el flujo `--auto` (menú y entrega a primaria), cada ruta pasa un filtro
   de extensión/formato compatible (la lista ya vive en `formats`/`batch`).
2. Rechazos: mensaje de error claro por archivo (stderr o evento de
   notificación existente), el resto del lote continúa.
3. Rutas UTF-8 con espacios, acentos y ñ: pasan intactas (GLib no interpreta
   shell; argv directo).
4. N archivos grandes: una sola pasada de `process_run_batch`/`controller`,
   sin un proceso por archivo (infraestructura `batch.c` existente).

## 6. Alternative and failure flows

- Directorio pasado al menú: se acepta y expande como hoy hace la CLI, o se
  rechaza con aviso — decisión en implementación, preferida la expansión ya
  existente.
- Ruta inexistente: error por archivo, lote continúa.

## 7. Requirements

### ADDED: Validación por archivo en la vía automática

Los archivos con formato no compatible o inexistentes deben rechazarse con
error explícito sin detener el procesamiento del resto del lote.

### ADDED: Lote masivo en una sola invocación

Seleccionar 200 archivos y ejecutar la acción debe encolarlos todos mediante
la infraestructura de lotes existente, sin un proceso por archivo.

## 8. Acceptance criteria

- Fixture de 200 entradas falsas: encolado en una pasada, resumen correcto.
- Rutas con espacios y caracteres especiales se procesan igual que una ruta
  simple.
- Un archivo con extensión no soportada no impide la transcripción del resto.

## 9. Verification

- `./test.sh --test menu_paths_test`
