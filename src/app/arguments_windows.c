#include "arguments_platform.h"

gchar **
app_arguments (char **argv)
{
    /* [PROYECTO] El argv de MSVC ya ha perdido los caracteres ajenos a la
     * página de códigos. GLib lee la línea de comandos Unicode original. */
    (void) argv;
    return g_win32_get_command_line ();
}
