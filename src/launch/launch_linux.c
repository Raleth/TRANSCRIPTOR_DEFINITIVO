/* [PROYECTO] GLib devuelve el estado de waitpid, no el código de salida. */
#include "launch_platform.h"

#include <sys/wait.h>

gboolean
launch_execute (const char *const *argv, gboolean capture_stdout,
                gchar **output, gint *status, GError **error)
{
    GSpawnFlags flags = G_SPAWN_SEARCH_PATH;
    if (!capture_stdout)
        flags |= G_SPAWN_STDOUT_TO_DEV_NULL;

    gint wait_status;
    if (!g_spawn_sync (NULL, (gchar **) argv, NULL, flags, NULL, NULL,
                       capture_stdout ? output : NULL,
                       capture_stdout ? NULL : output, &wait_status, error))
        return FALSE;

    if (WIFEXITED (wait_status))
        *status = WEXITSTATUS (wait_status);
    else if (WIFSIGNALED (wait_status))
        *status = 128 + WTERMSIG (wait_status);
    else {
        g_clear_pointer (output, g_free);
        g_set_error (error, G_SPAWN_ERROR, G_SPAWN_ERROR_FAILED,
                     "Estado de terminación desconocido para %s", argv[0]);
        return FALSE;
    }
    return TRUE;
}
