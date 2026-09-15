#ifndef NOTIFY_H
#define NOTIFY_H

#include <glib.h>

/*
 * [PROYECTO] Notificación de escritorio (org.freedesktop.Notifications vía
 * GDBus, el estándar de Plasma) y sonido de éxito (paplay + tema freedesktop).
 *
 * Degradación silenciosa: sin sesión DBus o sin paplay, la notificación o el
 * sonido no ocurren y la transcripción no se ve afectada. Nunca lanza errores
 * a la GUI.
 */

void notify_send (const char *summary, const char *body, gboolean with_sound);

#endif /* NOTIFY_H */
