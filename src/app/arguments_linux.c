#include "arguments_platform.h"

gchar **
app_arguments (char **argv)
{
    /* [PROYECTO] En Linux se conservan los bytes de las rutas originales. */
    return g_strdupv (argv);
}
