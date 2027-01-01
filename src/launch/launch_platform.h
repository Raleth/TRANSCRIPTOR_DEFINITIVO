#ifndef ANA_LAUNCH_PLATFORM_H
#define ANA_LAUNCH_PLATFORM_H

#include <glib.h>

/* [PROYECTO] argv prestado, terminado en NULL, sin intérprete de comandos.
 * TRUE indica que se esperó al hijo, incluso si devolvió un código no nulo.
 * En éxito, output se libera con g_free y status es el código de salida.
 * Un fallo de ejecución, lectura o espera devuelve FALSE y G_SPAWN_ERROR.
 * El ejecutable ausente se comunica con G_SPAWN_ERROR_NOENT. */
gboolean launch_execute (const char *const *argv, gboolean capture_stdout,
                         gchar **output, gint *status, GError **error);

#endif
