/* [PROYECTO] Usar un modelo ausente permite comprobar cuántos archivos
 * llegan al motor real sin instalar modelos ni depender de la red. */
#include "launch.h"

#include <glib/gstdio.h>
#include <string.h>

static void
expect_output (const char *const *args, int expected, const char *text)
{
    gint status;
    GError *error = NULL;
    gchar *output = NULL;
    g_assert_true (launch_tool (args, TRUE, &output, &status, &error));
    g_assert_no_error (error);
    g_assert_cmpint (status, ==, expected);
    g_assert_nonnull (strstr (output, text));
    g_free (output);
}

int
main (void)
{
    gchar *app = g_strdup (g_getenv ("ANA_TEST_APP"));
    g_assert_nonnull (app);
    gchar *root = g_dir_make_tmp ("ana cli ñ 東京-XXXXXX", NULL);
    g_assert_nonnull (root);
    gchar *missing = g_build_filename (root, "modelo ausente.bin", NULL);
    g_setenv ("ANATRANS_CONFIG_DIR", root, TRUE);
    g_setenv ("ANATRANS_DATA_DIR", root, TRUE);
    g_setenv ("WHISPER_MODEL", missing, TRUE);
    g_setenv ("OUTPUT_DIR", root, TRUE);

    const char *help[] = { app, "--help", NULL };
    expect_output (help, 0, "--auto");
    const char *invalid[] = { app, "--backend", "desconocido", root, NULL };
    expect_output (invalid, 2, "");
    const char *folder[] = { app, "--backend", "cpu", root, NULL };
    gchar *paths[4];
    for (guint i = 0; i < G_N_ELEMENTS (paths); i++) {
        paths[i] = g_strdup_printf ("%s%cVoz %u.wav", root, G_DIR_SEPARATOR, i);
        g_assert_true (g_file_set_contents (paths[i], "test", -1, NULL));
        gchar *text = g_strdup_printf ("Procesando %u archivo(s)", i + 1);
        expect_output (folder, 1, text);
        g_free (text);
    }
    for (guint i = 0; i < G_N_ELEMENTS (paths); i++) {
        g_remove (paths[i]);
        g_free (paths[i]);
    }
    g_assert_cmpint (g_rmdir (root), ==, 0);
    g_free (missing);
    g_free (app);
    g_free (root);
    return 0;
}
