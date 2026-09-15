# BUG-2026-09-15T171500: el icono de bandeja no aparece al transcribir desde el menú contextual

## Problem

Al usar "Transcribir" del menú contextual con la app cerrada, el lote
corría pero el icono de bandeja (estado, progreso, cancelación) nunca
aparecía en la barra. Lo esperado: icono visible durante el trabajo, con
tooltip y menú de cancelación (e03s02).

## Root Cause Analysis

Dos capas, verificadas con instrumentación y dbus-monitor:

1. **Capa principal**: la rama headless de `--auto` llamaba
   `cli_process()` (síncrono, sin main loop ni `tray_init()`), así que
   nunca se registraba el StatusNotifierItem. El icono solo existía en el
   flujo GUI.
2. **Capa oculta (descubierta al arreglar la 1)**: al reintentar el
   arranque con `tray_init()` + `g_application_run()`, la app seguía
   muriendo al instante: **GtkApplication sale del main loop cuando no
   tiene ventanas**. Sin `g_application_hold()`, `run()` retornaba en
   ~100 ms (antes de que la respuesta de RequestName se despachara), el
   nombre quedaba concedido y liberado en el bus, y el lote moría sin
   icono. El retraso de la señal `open` y el `hold` resuelven esto.

Hallazgos de diagnóstico (descartados como causa, útiles como referencia):
la concesión del nombre SNI en el daemon es instantánea; lo que fallaba
era la vida del main loop, no GDBus.

Security impact: NONE. Sin ruta de explotación.

## TDD Fix Plan

1. **RED**: `qa/tests/integration/auto-tray/test.c` — lanza el binario
   real con `--auto`, ffmpeg falso (3 s) y modelo real; sondea el bus de
   sesión esperando el nombre `org.kde.StatusNotifierItem-<pid>-1` y
   verifica salida limpia. Falla sin el fix.
   **GREEN**: reestructurar `auto_transcribe` (src/main.c):
   - sin `g_application_register()` manual; las rutas pasan por
     `g_application_run(argv)` y GApplication entrega la señal `open`
     solo en la instancia primaria;
   - `auto_open()`: `tray_init()` + `controller_start()` +
     **`g_application_hold()`** (mantiene el loop sin ventanas);
   - `auto_on_event()`: PROGRESS/REPORT → tray + consola; FINISHED →
     `tray_set_state` + `g_application_release` + `quit`;
   - instancia remota (GUI abierta): `run()` reenvía a esa instancia y
     retorna; exit 0 sin correr lote local.
   **verify**: `./test.sh --test auto_tray_test`

## Acceptance Criteria

- [ ] `--auto` con app cerrada: icono en bandeja durante el lote, con
      tooltip (archivo, modelo, %) y cancelación
- [ ] `--auto` con GUI abierta: rutas entregadas a la instancia en
      marcha (regresión cubierta por single_instance_test)
- [ ] Los tests existentes siguen pasando (10/10)

## Resolution

Aplicado el 2026-09-15. Verificado con auto_tray_test (GREEN) y
single_instance_test (regresión detectada y corregida: exit 0 en
entrega remota).
