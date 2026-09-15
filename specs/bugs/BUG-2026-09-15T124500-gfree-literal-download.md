# BUG-2026-09-15T124500: g_free sobre un literal provoca warnings -Wdiscarded-qualifiers en download.c

## Problem

Cada build emite 2 warnings por cada unidad que compila `download.c`
(4 unidades: transcriptor + 3 tests) en `verify_sha256()`:

```
warning: el paso del argumento 1 de 'g_free_sized' descarta el calificador
'const' del tipo del destino del puntero [-Wdiscarded-qualifiers]
  g_free (base);
```

## Root Cause Analysis

- `base` es `const char *` que apunta al parámetro `asset`, y el único
  llamador pasa la macro `YTDLP_ASSET`, que es un **literal de cadena**
  (`"yt-dlp_linux"`).
- Desde GLib 2.76+, `g_free` se expande como macro hacia `g_free_sized`,
  cuyo parámetro es `gpointer` (no const): de ahí los warnings de
  calificador descartado en cada compilación.
- El problema real no es el warning: `g_free (base)` **libera memoria
  que esta función no asignó** — un literal. Es comportamiento
  indefinido (normalmente abort de glibc o corrupción silenciosa).
  `verify_sha256` debe copiar con `g_strndup` lo que necesite retener y
  liberar solo eso; `base` es solo lectura y no se libera.

Security impact: LOW. Liberar un literal es UB, pero no hay entrada del
usuario en `asset` (solo la macro interna); no constituye una vía de
explotación realista.

## Opciones de corrección

1. **Eliminar la línea `g_free (base);`** — recomendada. `base` no es
   propiedad de la función; el único g_free legítimo de esa línea es
   ninguno. Quita el warning y el UB en un diff de 1 línea.
2. *Cast* `(gpointer) base` — silencia el warning pero conserva el
   free de memoria ajena. Descartada.
3. Declarar `base` como `gchar *` — no compila sin cast (asset es
   const) y conserva el UB. Descartada.

## TDD Fix Plan

1. **RED**: check `qa/checks/` (grep) que falle si `download.c` llama
   `g_free` sobre `base`/literales, o más simple: assert de que el build
   no emite `-Wdiscarded-qualifiers` en download.c.
   **GREEN**: eliminar `g_free (base);` en `verify_sha256`.
   **verify**: `./build.sh linux` (0 warnings) + `./test.sh`
