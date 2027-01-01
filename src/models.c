/* ============================================================================
 * models.c — catálogo y descarga de los modelos del modo sencillo.
 *
 * [PROYECTO]    Ana-Trans: definición de los 3 modelos, rutas de datos y
 *               verificación e instalación de los archivos descargados.
 * [DEPENDENCIA] GLib y transfer.c.
 * ========================================================================== */

#include "models.h"
#include "config.h"
#include "transfer.h"

/* dependencias (GLib) */
#include <glib/gstdio.h>

/* Los 3 modelos del modo sencillo. */
static const KnownModel k_models[] = {
    { "large-v3-turbo", "ggml-large-v3-turbo.bin", "Preciso",
      "Máxima fidelidad del habla; más lento y ocupa ~1.6 GB.",
      1624555275, "1fc70f774d38eb169993ac391eea357ef47c88757ef72ee5943879b7e8e2bc69" },
    { "medium",         "ggml-medium.bin",         "Equilibrado",
      "Buen balance entre calidad y velocidad; ~1.5 GB.",
      1533763059, "6c14d5adee5f86394037b4e4e8b59f1673b6cee10e3cf0b11bbdbee79c156208" },
    { "small",          "ggml-small.bin",          "Rápido",
      "El más veloz y ligero; algo menos preciso; ~0.5 GB.",
      487601967, "1be3a9b2063867b937e64e2ec7483364a79917e157fa98c5d94b5c1fffea987b" },
    { 0 },
};

static gchar *g_models_dir = NULL;

const KnownModel *
models_known (void)
{
    return k_models;
}

const KnownModel *
models_find (const char *id)
{
    if (id == NULL)
        return NULL;
    for (const KnownModel *m = k_models; m->id != NULL; m++) {
        if (g_ascii_strcasecmp (m->id, id) == 0)
            return m;
    }
    return NULL;
}

const char *
models_get_dir (void)
{
    if (g_models_dir == NULL) {
        g_models_dir = g_build_filename (config_get_data_dir (), "models", NULL);
        g_mkdir_with_parents (g_models_dir, 0755);
    }
    return g_models_dir;
}

gchar *
models_path (const char *id)
{
    const KnownModel *m = models_find (id);
    if (m == NULL)
        return NULL;
    return g_build_filename (models_get_dir (), m->filename, NULL);
}

gboolean
models_is_downloaded (const char *id)
{
    const KnownModel *model = models_find (id);
    if (model == NULL)
        return FALSE;
    gchar *path = models_path (id);
    GStatBuf info;
    gboolean ok = g_file_test (path, G_FILE_TEST_IS_REGULAR) && g_stat (path, &info) == 0 &&
                  (guint64) info.st_size == model->size;
    g_free (path);
    return ok;
}

const KnownModel *
models_first_missing (void)
{
    for (const KnownModel *m = k_models; m->id != NULL; m++) {
        if (!models_is_downloaded (m->id))
            return m;
    }
    return NULL;
}

gboolean
models_download (const char *id, GError **error)
{
    const KnownModel *m = models_find (id);
    if (m == NULL) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                     "Modelo desconocido: %s", id);
        return FALSE;
    }

    if (models_is_downloaded (id))
        return TRUE; /* ya está descargado */

    gchar *path = models_path (id);
    gchar *tmp = transfer_temporary (path, error);
    gboolean ok = FALSE;
    if (tmp != NULL) {
        gchar *url = g_strconcat ("https://huggingface.co/ggerganov/whisper.cpp/resolve/main/",
                                  m->filename, NULL);
        g_print ("[anatrans] Descargando el modelo %s…\n", m->id);
        ok = transfer_fetch (url, tmp, error) &&
             transfer_verify (tmp, m->sha256, error) &&
             transfer_install (tmp, path, error);
        if (!ok)
            g_remove (tmp);
        g_free (url);
        g_free (tmp);
    }
    g_free (path);
    return ok;
}
