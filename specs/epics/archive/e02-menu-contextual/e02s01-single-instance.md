# e02s01 — Instancia única: segundo lanzamiento entrega archivos a la primaria

**Maturity:** 3 — Countable  
**Type:** feat  
**Risk:** P0  
**BCPs:** 8

## 1. Business narrative

El menú contextual del SO lanza el binario con las rutas seleccionadas. Si la
aplicación ya está abierta, debe ser una sola instancia: el segundo proceso
entrega las rutas a la primaria y sale; la primaria las encola y transcribe.

## 2. Problem statement

Hoy `main.c` crea el `GtkApplication` con `G_APPLICATION_DEFAULT_FLAGS`
(no único, sin señal `open`): un segundo lanzamiento abre una ventana
duplicada e ignora las rutas pasadas a `g_application_run`.

## 3. Actors

- Usuario con la app abierta que lanza la acción del menú contextual.
- Instancia primaria de Ana-Trans (`org.anatrans.transcriptor`).
- GLib GApplication (registro DBus interno, sin shell).

## 4. User value

Los archivos seleccionados desde el explorador se suman a la cola existente
sin abrir una segunda ventana ni repetir configuración.

## 5. Main flow

1. `main.c` crea el `GApplication` con `G_APPLICATION_HANDLES_OPEN` antes de
   decidir el modo (GUI, CLI o entrega a instancia remota).
2. Nuevo flag `--auto` (usado por el menú contextual): el proceso se registra;
   si `g_application_get_is_remote()` es TRUE, llama
   `g_application_open()` con los GFiles y sale 0 — GLib entrega las rutas por
   DBus a la primaria, sin shell.
3. La primaria recibe la señal `open` (`open(GApplication*, GFile**, gint,
   const gchar*)`) en el hilo principal, convierte los GFiles a rutas y las
   encola en `controller` con el preset predeterminado de `config.c`.
4. Si no hay instancia primaria, `--auto` ejecuta el lote headless existente
   (`cli_process`) con el preset predeterminado, sin abrir GUI.
5. El lanzamiento normal sin argumentos sigue abriendo la GUI como hoy.

## 6. Alternative and failure flows

- Ruta inexistente en la señal `open`: se reporta por archivo y el resto del
  lote continúa.
- Fallo del registro DBus (sin sesión): `--auto` cae al lote headless local y
  avisa por stderr.
- La primaria recibe archivos mientras transcribe: se añaden a la cola actual
  del `controller` sin interrumpir el trabajo en curso.

## 7. Requirements

### MODIFIED: Lanzamiento con argumentos de ruta

**Before:** `argc > 1` con rutas ejecuta siempre un lote CLI independiente; un
segundo lanzamiento con la GUI abierta crea otra instancia con
`G_APPLICATION_DEFAULT_FLAGS`.

**After:** con `--auto`, si existe instancia primaria las rutas se entregan a
ella vía `g_application_open` (DBus de GLib) y el proceso sale; si no existe,
se ejecuta el lote headless con el preset predeterminado. Sin `--auto`, el
comportamiento CLI actual no cambia.

### ADDED: Señal open de la instancia primaria

La aplicación debe manejar `G_APPLICATION_HANDLES_OPEN` y, al recibir la señal
`open`, encolar las rutas en el `controller` con el preset predeterminado y
actualizar la GUI visible.

## 8. Acceptance criteria

- Segundo `--auto` con la app abierta: el segundo proceso sale 0, queda un
  solo proceso `transcriptor` y las rutas aparecen en la cola de la primaria.
- `--auto` sin app abierta: lote headless con el preset predeterminado.
- Sin argumentos: GUI idéntica a la actual.

## 9. Verification

- `./test.sh --test single_instance_test` (integración con primaria headless).
- `./build.sh linux` compila sin avisos nuevos.
