/* ============================================================================
 * qa/tests/integration/models/test.c — integridad y carga de los 3 modelos.
 *
 * Previene regresiones donde el binario compila pero los modelos no cargan:
 *  1) el catálogo declara el tamaño esperado de cada modelo;
 *  2) los ficheros incompletos no cuentan como descargados;
 *  3) cada modelo descargado carga realmente con whisper_init.
 * ========================================================================== */

#include "models.h"

#include <whisper.h>

#include <glib.h>
#include <glib/gstdio.h>
#include <stdio.h>

static void
test_catalog (void)
{
    const KnownModel *models = models_known ();
    guint n = 0;
    for (const KnownModel *m = models; m->id != NULL; m++, n++) {
        g_assert_nonnull (m->filename);
        g_assert_nonnull (m->label);
        g_assert_cmpuint (m->expected_bytes, >, 0);
        g_assert_cmpstr (models_find (m->id)->id, ==, m->id);
    }
    /* los 3 modelos del modo sencillo */
    g_assert_cmpuint (n, ==, 3);
}

static void
test_size_check_rejects_truncated (void)
{
    const KnownModel *m = models_find ("large-v3-turbo");
    g_assert_nonnull (m);

    gchar *dir = g_dir_make_tmp ("anatrans-test-XXXXXX", NULL);
    g_assert_nonnull (dir);
    gchar *path = g_build_filename (dir, m->filename, NULL);

    /* no existe: no válido */
    g_assert_false (models_file_is_valid (path, m));

    /* truncado (como el bug real: 45 % del tamaño) */
    gchar *contenido = g_malloc (1000);
    memset (contenido, 0, 1000);
    g_file_set_contents (path, contenido, 1000, NULL);
    g_free (contenido);
    g_assert_false (models_file_is_valid (path, m));

    /* tamaño exacto: válido (el contenido no se valida aquí, solo tamaño).
     * Fichero disperso: 1 byte en la posición esperada. */
    FILE *big = fopen (path, "wb");
    if (big != NULL && fseek (big, (long) m->expected_bytes - 1, SEEK_SET) == 0 &&
        fputc (0, big) != EOF && fclose (big) == 0)
        g_assert_true (models_file_is_valid (path, m));
    else
        g_test_message ("aviso: no se pudo crear fichero de %"
                        G_GSIZE_FORMAT " bytes", m->expected_bytes);

    g_free (path);
    g_free (dir);
}

static void
test_real_models_load (void)
{
    for (const KnownModel *m = models_known (); m->id != NULL; m++) {
        gchar *path = models_path (m->id);

        if (!g_file_test (path, G_FILE_TEST_IS_REGULAR)) {
            g_test_message ("modelo %s no descargado; se omite", m->id);
            g_free (path);
            continue;
        }

        if (!models_file_is_valid (path, m)) {
            gchar *msg = g_strdup_printf (
                "El modelo %s está descargado pero INCOMPLETO "
                "(%s: esperados %" G_GSIZE_FORMAT " bytes). "
                "Bórralo y deja que Ana-Trans lo re-descargue.",
                m->id, path, m->expected_bytes);
            g_test_message (msg);
            g_test_fail ();
            g_free (msg);
            g_free (path);
            continue;
        }

        /* tamaño correcto: debe cargar de verdad (detecta tensores
         * corruptos aunque el tamaño coincida). CPU para no depender
         * de GPU en el entorno de test. */
        struct whisper_context_params cparams =
            whisper_context_default_params ();
        cparams.use_gpu = FALSE;
        struct whisper_context *ctx =
            whisper_init_from_file_with_params (path, cparams);
        if (ctx == NULL) {
            gchar *msg = g_strdup_printf (
                "El modelo %s (%s) tiene el tamaño correcto pero "
                "whisper no puede cargarlo (corrupto).",
                m->id, path);
            g_test_message (msg);
            g_test_fail ();
            g_free (msg);
        } else {
            whisper_free (ctx);
        }
        g_free (path);
    }
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/models/catalogo", test_catalog);
    g_test_add_func ("/models/tamano-truncado", test_size_check_rejects_truncated);
    g_test_add_func ("/models/carga-real", test_real_models_load);
    return g_test_run ();
}
