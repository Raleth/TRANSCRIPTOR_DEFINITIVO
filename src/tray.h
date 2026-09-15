#ifndef TRAY_H
#define TRAY_H

#include <gio/gio.h>

/*
 * [PROYECTO] Bandeja del sistema vía StatusNotifierItem (protocolo estándar
 * de KDE Plasma / freedesktop) implementado sobre GDBus de GLib, que ya es
 * dependencia del proyecto. GTK4 no tiene API de tray y libappindicator/
 * ayatana enlazan GTK3 (no mezclable con GTK4 en el mismo proceso).
 *
 * Estados del icono: idle (gris) → working (rojo, mientras haya trabajo) →
 * done (verde) o error (naranja); done/error vuelven a idle solos tras unos
 * segundos (timer de la GUI). Todo es dirigido por eventos del controller;
 * no hay polling. Si no hay watcher SNI en la sesión, el tray queda
 * desactivado y la aplicación funciona exactamente igual.
 */

typedef enum {
    TRAY_STATE_IDLE,
    TRAY_STATE_WORKING,
    TRAY_STATE_DONE,
    TRAY_STATE_ERROR
} TrayState;

/* Registra el icono si hay bandeja disponible; no bloquea ni falla. */
void tray_init (GApplication *app);

void tray_shutdown (void);

/* Cambia el icono de estado (seguro llamarlo sin bandeja: no-op). */
void tray_set_state (TrayState state);

/* Progreso del trabajo en curso (nombre visible y % global del lote). */
void tray_set_progress (const char *file, int percent);

/* Modelo en uso para el tooltip (ruta o id; se muestra su basename). */
void tray_set_model (const char *model);

#endif /* TRAY_H */
