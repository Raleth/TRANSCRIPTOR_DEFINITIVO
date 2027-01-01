#ifndef ANA_RESOURCES_PLATFORM_H
#define ANA_RESOURCES_PLATFORM_H

#include <glib.h>

/* [PROYECTO] Ruta absoluta del ejecutable en la codificación de GLib.
 * El llamador la libera con g_free. NULL si no se pudo determinar. */
gchar *resources_executable_path (void);

#endif
