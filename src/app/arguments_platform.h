#ifndef ANA_ARGUMENTS_PLATFORM_H
#define ANA_ARGUMENTS_PLATFORM_H

#include <glib.h>

/* [PROYECTO] Vector terminado en NULL, apto para las API de GLib.
 * argv es prestado. La copia devuelta se libera con g_strfreev. */
gchar **app_arguments (char **argv);

#endif
