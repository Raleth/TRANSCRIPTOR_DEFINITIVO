# BUG-2026-09-15T164500: "No se dispone de la autorización para ejecutar este archivo" en el menú contextual

## Problem

Al usar "Transcribir" del menú contextual de Dolphin, Plasma rechaza la
acción con "No se dispone de la autorización para ejecutar este
archivo". Lo esperado: lanzar `transcriptor --auto %F` con los archivos
seleccionados.

## Root Cause Analysis

- El journal de Dolphin registra la causa exacta en cada intento:
  `Access to "~/.local/share/kio/servicemenus/anatrans-servicemenu.desktop"
  denied, not owned by root and executable flag not set.`
- Plasma 6 solo lanza .desktop de servicemenus si son de confianza:
  **propietario root O bit de ejecución**. La copia instalada manualmente
  en `~/.local/share/kio/servicemenus/` quedó con 644 (no ejecutable).
- El binario destino sí es ejecutable y el `Exec` usa ruta absoluta;
  el problema es exclusivamente el bit de ejecución del propio
  `.desktop` del servicemenu.
- Factor de perpetuación: la instalación es manual (decisión del epic
  e02s02) y nada verificaba el bit; el archivo fuente del repo también
  estaba con modo 644, así que cualquier recopia hereda el defecto.

Security impact: NONE. Es la protección de Plasma actuando según lo
diseñado; no hay explotación.

## TDD Fix Plan

1. **RED**: extender `qa/checks/46-menu-registration.check.sh` — exigir
   bit de ejecución en `data/anatrans-servicemenu.desktop` y, si existe,
   en la copia de `~/.local/share/kio/servicemenus/`. Falla hoy (RED).
   **GREEN**: `chmod +x` en el archivo del repo (git modo 100755) y en
   la copia instalada.
   **verify**: `./test.sh --check menu-registration`
2. **REFACTOR**: documentar en la cabecera del .desktop que la copia
   manual a `~/.local/share/kio/servicemenus/` requiere `chmod +x`
   (o `install -m 755`), y correr `kbuildsycoca6`.

## Acceptance Criteria

- [ ] El .desktop del servicemenu tiene modo 755 en repo e instalación
- [ ] El check de qa falla si el bit se pierde
- [ ] "Transcribir" del menú contextual lanza la app sin error

## Resolution

Aplicado el 2026-09-15: chmod +x (repo + instalación) y check ampliado.
