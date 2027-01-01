#ifndef ANA_TRANSFER_PLATFORM_H
#define ANA_TRANSFER_PLATFORM_H

#include <glib.h>

/* [PROYECTO] GET HTTP(S) síncrono. El llamador es dueño de url y path,
 * verifica el archivo y elimina los parciales. FALSE indica G_FILE_ERROR. */
gboolean transfer_http (const char *url, const char *path, GError **error);

#endif
