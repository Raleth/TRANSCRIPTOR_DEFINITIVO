/* [PROYECTO] El propio ejecutable hace de hijo real. Se comprueba desde
 * fuera el contrato de argumentos, tuberías, salida y limpieza de temporales. */
#include "app/arguments_platform.h"
#include "cleanup.h"
#include "cleanup/cleanup_platform.h"
#include "launch.h"
#include "resources/resources_platform.h"

#include <gio/gio.h>
#include <glib/gstdio.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define LITERAL "Carpeta ñ 東京/\\\"dato\" con espacios\\"

static int
child (int argc, char **argv)
{
    if (g_str_equal (argv[1], "--echo")) {
        g_assert_cmpint (argc, ==, 4);
        g_assert_cmpstr (argv[2], ==, LITERAL);
        g_assert_cmpstr (argv[3], ==, "");
        /* El código 23 acredita que el hijo escribió y entregó ambos
         * flujos. No confundir un fallo de escritura con uno de captura. */
        if (fputs ("salida", stdout) == EOF || fflush (stdout) == EOF)
            return 24;
        if (fputs ("diagnostico", stderr) == EOF || fflush (stderr) == EOF)
            return 25;
        return 23;
    }

    g_assert_true (signal (SIGINT, SIG_IGN) != SIG_ERR);
    g_assert_true (cleanup_begin ());
    const char *dir = cleanup_get_wav_dir ();
    g_assert_true (cleanup_begin ());
    g_assert_cmpstr (dir, ==, cleanup_get_wav_dir ());
    gchar *wav = g_build_filename (dir, "Grabación 東京_audio.wav", NULL);
    cleanup_set_current_wav (wav);
    g_assert_true (g_file_set_contents (wav, "test", -1, NULL));
    g_assert_true (g_file_set_contents (cleanup_get_document_path (), "test", -1, NULL));
    g_free (wav);
    if (g_str_equal (argv[1], "--interrupt")) {
        raise (SIGINT);
        g_assert_not_reached ();
    }
    if (g_str_equal (argv[1], "--terminate")) {
        raise (SIGTERM);
        g_assert_not_reached ();
    }
    if (g_str_equal (argv[1], "--exit"))
        return 0; /* atexit */
    g_assert_true (g_str_equal (argv[1], "--finish"));
    cleanup_finish ();
    cleanup_finish ();
    g_assert_true (signal (SIGINT, SIG_DFL) == SIG_IGN);
    g_assert_null (cleanup_get_wav_dir ());
    g_assert_null (cleanup_get_document_path ());
    return 0;
}

static void
test_launch (void)
{
    gchar *exe = resources_executable_path ();
    g_assert_nonnull (exe);
    g_assert_true (g_path_is_absolute (exe));
    const char *argv[] = { exe, "--echo", LITERAL, "", NULL };
    for (int capture = 0; capture <= 1; capture++) {
        gchar *output = NULL;
        gint code = 0;
        GError *error = NULL;
        g_assert_true (launch_tool (argv, capture, &output, &code, &error));
        g_assert_no_error (error);
        g_assert_cmpint (code, ==, 23);
        g_assert_cmpstr (output, ==, capture ? "salida" : "diagnostico");
        g_free (output);
    }

    gchar *missing = g_strconcat (exe, ".ausente", NULL);
    argv[0] = missing;
    GError *error = NULL;
    gchar *output = NULL;
    gint code = 0;
    g_assert_false (launch_tool (argv, TRUE, &output, &code, &error));
    g_assert_error (error, G_SPAWN_ERROR, G_SPAWN_ERROR_NOENT);
    g_assert_null (output);
    g_assert_cmpint (code, ==, -1);
    g_error_free (error);
    g_free (missing);
    g_free (exe);
}

static void
run_child (const char *mode, gint expected)
{
    gchar *exe = resources_executable_path ();
    const char *argv[] = { exe, mode, NULL };
    gchar *output = NULL;
    gint code = 0;
    GError *error = NULL;
    g_assert_true (launch_tool (argv, FALSE, &output, &code, &error));
    g_assert_no_error (error);
    if (code != expected)
        g_test_message ("%s: %s", mode, output);
    g_assert_cmpint (code, ==, expected);
    g_free (output);
    g_free (exe);
}

static void
test_cleanup (void)
{
    /* Los hijos calculan su carpeta temporal al arrancar. No se utiliza
     * el directorio de trabajo de ninguna otra instancia. */
    gchar *root = g_dir_make_tmp ("ana control ñ 東京-XXXXXX", NULL);
    g_assert_nonnull (root);
    g_setenv ("TMPDIR", root, TRUE);
    g_setenv ("TEMP", root, TRUE);
    g_setenv ("TMP", root, TRUE);

    gchar *dir = g_build_filename (root, "anatrans-lote01", NULL);
    g_assert_cmpint (g_mkdir (dir, 0700), ==, 0);
    gchar *marker = g_build_filename (dir, ".anatrans-owner", NULL);
    gchar *wav = g_build_filename (dir, "largo_audio.wav", NULL);
    CleanupLock *lock = cleanup_try_lock (marker, TRUE);
    g_assert_nonnull (lock);
    g_assert_true (g_file_set_contents (wav, "audio", -1, NULL));
    GFile *folder = g_file_new_for_path (dir);
    g_assert_true (g_file_set_attribute_uint64 (folder, G_FILE_ATTRIBUTE_TIME_MODIFIED,
                                                 time (NULL) - 7200, G_FILE_QUERY_INFO_NONE,
                                                 NULL, NULL));
    g_object_unref (folder);
    run_child ("--finish", 0);
    g_assert_true (g_file_test (wav, G_FILE_TEST_IS_REGULAR));
    cleanup_unlock (lock);
    run_child ("--exit", 0);
    g_assert_false (g_file_test (dir, G_FILE_TEST_EXISTS));
    run_child ("--interrupt", 128 + SIGINT);
    run_child ("--terminate", 128 + SIGTERM);
    g_assert_cmpint (g_rmdir (root), ==, 0);
    g_free (wav);
    g_free (marker);
    g_free (dir);
    g_free (root);
}

int
main (int argc, char **argv)
{
    if (argc > 1 && (strcmp (argv[1], "--echo") == 0 ||
                     strcmp (argv[1], "--interrupt") == 0 ||
                     strcmp (argv[1], "--terminate") == 0 ||
                     strcmp (argv[1], "--exit") == 0 ||
                     strcmp (argv[1], "--finish") == 0)) {
        gchar **args = app_arguments (argv);
        int rc = child ((int) g_strv_length (args), args);
        g_strfreev (args);
        return rc;
    }

    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/platform/launch", test_launch);
    g_test_add_func ("/platform/cleanup", test_cleanup);
    return g_test_run ();
}
