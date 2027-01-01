/* [PROYECTO] Transporte HTTP de modelos y herramientas. */
#include "transfer_platform.h"
#include "launch.h"

gboolean
transfer_http (const char *url, const char *path, GError **error)
{
    const char *curl[] = { "curl", "-fsSL", "-o", path, "--", url, NULL };
    const char *wget[] = { "wget", "--tries=1", "-q", "-O", path, "--", url, NULL };
    const char *wget2[] = { "wget2", "--no-config", "--tries=1", "-q", "-O", path, "--", url, NULL };
    const char **tools[] = { curl, wget, wget2 };
    for (guint i = 0; i < G_N_ELEMENTS (tools); i++) {
        int status = 0;
        GError *spawn_error = NULL;
        gchar *output = NULL;
        if (launch_tool (tools[i], TRUE, &output, &status, &spawn_error)) {
            g_free (output);
            if (status == 0)
                return TRUE;
            g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                         "La descarga con %s falló: %s", tools[i][0], url);
            return FALSE;
        }
        if (!g_error_matches (spawn_error, G_SPAWN_ERROR, G_SPAWN_ERROR_NOENT)) {
            g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                         "No se pudo iniciar %s: %s", tools[i][0], spawn_error->message);
            g_error_free (spawn_error);
            return FALSE;
        }
        g_clear_error (&spawn_error);
    }
    g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                 "No se pudo descargar %s con curl, wget o wget2", url);
    return FALSE;
}
