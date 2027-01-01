#ifndef RESOURCE_PATH_H
#define RESOURCE_PATH_H

#include <glib.h>

/* Recurso relativo a la build o instalación. Liberar con g_free.
 * Puede no existir. NULL si no se encuentra el ejecutable. */
gchar *resource_path (const char *name);

#endif
