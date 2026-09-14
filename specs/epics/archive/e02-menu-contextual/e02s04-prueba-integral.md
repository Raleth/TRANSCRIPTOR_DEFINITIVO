# e02s04 — Prueba integral: app abierta y cerrada, 200 archivos

**Maturity:** 3 — Countable  
**Type:** test  
**Risk:** P1  
**BCPs:** 3

## 1. Business narrative

Cierre del epic: comprobar el flujo completo del requisito — seleccionar
archivos, clic derecho, transcribir — con la aplicación abierta y cerrada, sin
ninguna interacción con la GUI.

## 2. Problem statement

Las historias anteriores prueban piezas; falta el escenario de extremo a
extremo que invoca la acción del `.desktop` tal como lo haría el explorador.

## 3. Actors

- Acción de escritorio instalada (e02s02).
- Instancia primaria o arranque en frío (e02s01).
- Fixtures de audio falsos y `ffmpeg`/whisper de prueba de `qa/`.

## 4. User value

Confianza verificable en el flujo "seleccionar y transcribir" real.

## 5. Main flow

1. **App cerrada:** `gtk-launch` (o Exec directo) de la acción con N rutas de
   prueba; se verifica que el proceso arranca en modo headless, usa el preset
   predeterminado y produce las transcripciones esperadas.
2. **App abierta:** primaria activa, segunda invocación con más rutas; se
   verifica una sola instancia y encolado incremental.
3. Ambos escenarios automatizados en `qa/tests/integration/menu-e2e`.

## 6. Alternative and failure flows

- Sin sesión DBus disponible en el entorno de test: se prueba la entrega con
  la API de GApplication directamente (`g_application_open` sobre la primaria
  en proceso) y se documenta la limitación.
- Fallo de un archivo del lote: el resumen refleja el fallo y el éxito del
  resto.

## 7. Requirements

### ADDED: Escenario de extremo a extremo del menú contextual

Debe existir una prueba de integración que ejecute la acción del menú
contextual con la app cerrada y abierta, verificando transcripciones con el
preset predeterminado y una única instancia.

## 8. Acceptance criteria

- `menu_e2e_test` verde en `./test.sh`.
- Ningún paso requiere interacción humana.

## 9. Verification

- `./test.sh --test menu_e2e_test`
