#ifndef TRANSFER_H
#define TRANSFER_H

#include <glib.h>

/* [PROYECTO] Las rutas son prestadas. Se devuelve FALSE o NULL y un GError
 * en caso de fallo. El llamador libera con g_free la ruta temporal y, si
 * falla cualquier paso antes de instalarla, borra el archivo parcial. */
gboolean transfer_fetch (const char *url, const char *path, GError **error);
gboolean transfer_verify (const char *path, const char *expected, GError **error);
gchar *transfer_temporary (const char *path, GError **error);
gboolean transfer_install (const char *tmp, const char *target, GError **error);

#endif
