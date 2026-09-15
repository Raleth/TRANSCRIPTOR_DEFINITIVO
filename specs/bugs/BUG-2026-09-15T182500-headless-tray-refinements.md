# BUG-2026-09-15T182500: modo headless — menú vacío, modelo "?" en tooltip, sin sonido, iconos inconsistentes

## Problem

En el icono de bandeja generado por `--auto` (menú contextual):
1. El tooltip muestra el modelo como "?" (no se informaba al tray).
2. El menú del icono aparece sin opciones: `GetGroupProperties` devolvía
   un array vacío ignorando los ids pedidos, y el cliente de Plasma pinta
   el menú con esas propiedades.
3. Sin notificación ni sonido al terminar (el notify solo estaba cableado
   en gui.c).
4. Los iconos de estado tenían formas distintas (check/X/micrófono) y el
   error era naranja; el usuario pide misma forma (bola + micrófono) con
   bola roja trabajando, verde terminado, amarillo error.
5. El menú contextual de Dolphin no mostraba icono: no existía el icono
   de aplicación "transcriptor" en hicolor.

## Root Cause Analysis

- `tray_set_model()` solo se llamaba en gui.c; la vía headless nunca
  informaba el modelo.
- `GetGroupProperties` del servicio DBusMenu devolvía `a(ia{sv})` vacío:
  el spec permite apoyarse en GetLayout, pero el cliente de Plasma usa
  GetGroupProperties para propiedades por item.
- La notificación de fin vivía en el manejador de eventos de la GUI.
- SVGs de estado con glifos distintos; sin icono de app `transcriptor`.

Security impact: NONE.

## Fix

- src/main.c: `tray_set_model()` en `auto_open()` y `notify_send()` en
  FINISHED (éxito con sonido, error sin sonido, igual que la GUI).
- src/tray.c: `GetGroupProperties` real — `menu_label()` + `item_props()`
  por id pedido, incluyendo la etiqueta dinámica de progreso.
- Iconos: anatrans-{working,done,error,idle}.svg unificados (bola +
  micrófono; rojo/verde/amarillo/gris-azulado) y nuevo transcriptor.svg
  (micrófono) instalado en hicolor; copia local refrescada.
- qa/checks/47-tray-icons: exige los 5 SVG y la forma común (círculo +
  micrófono).

## Verificación

- gdbus contra una instancia `--auto` viva: GetGroupProperties devuelve
  los 5 ítems con labels y enabled correctos; ToolTip incluye
  "Modelo: ggml-small.bin"; 0 warnings GLib.
- ./test.sh: 10/10 PASS.

## Resolution

Corregido el 2026-09-15.
