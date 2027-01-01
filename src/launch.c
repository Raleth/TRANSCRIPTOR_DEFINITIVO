/* [PROYECTO] Contrato común para el lanzamiento de FFmpeg e yt-dlp. */
#include "launch.h"
#include "launch/launch_platform.h"

gboolean
launch_tool (const char *const *argv, gboolean capture_stdout,
             gchar **output, gint *status, GError **error)
{
    g_return_val_if_fail (output != NULL && status != NULL, FALSE);
    *output = NULL;
    *status = -1;
    if (argv == NULL || argv[0] == NULL || *argv[0] == '\0') {
        g_set_error_literal (error, G_SPAWN_ERROR, G_SPAWN_ERROR_INVAL,
                             "No se indicó el ejecutable");
        return FALSE;
    }
    return launch_execute (argv, capture_stdout, output, status, error);
}
