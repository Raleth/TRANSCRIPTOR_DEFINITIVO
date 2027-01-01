/* [PROYECTO] Ejecutar --auto contra un bus privado sin pantalla. Nunca
 * entrega rutas de prueba a la aplicación de la sesión del usuario. */
#include "app/app_platform.h"

#include <gio/gio.h>
#include <glib/gstdio.h>
#include <string.h>

typedef struct {
    gchar *first;
    gchar *second;
    guint deliveries;
} Delivery;

static void
receive_files (GApplication *app, GFile **files, gint n_files,
               const char *hint, gpointer user_data)
{
    (void) app;
    (void) hint;
    Delivery *delivery = user_data;
    g_assert_cmpint (n_files, ==, 2);
    g_assert_cmpstr (g_file_peek_path (files[0]), ==, delivery->first);
    g_assert_cmpstr (g_file_peek_path (files[1]), ==, delivery->second);
    delivery->deliveries++;
}

static void
sent (GObject *source, GAsyncResult *result, gpointer data)
{
    GError *error = NULL;
    gboolean ok = g_subprocess_wait_check_finish (G_SUBPROCESS (source), result, &error);
    g_assert_no_error (error);
    g_assert_true (ok);
    g_application_release (G_APPLICATION (data));
}

static void
send_files (GApplication *app, gpointer data)
{
    Delivery *delivery = data;
    GError *error = NULL;
    g_assert_false (g_application_get_is_remote (app));
    g_application_hold (app);
    GSubprocess *child = g_subprocess_new (G_SUBPROCESS_FLAGS_NONE, &error,
                                          g_getenv ("ANA_TEST_APP"), "--auto",
                                          delivery->first, delivery->second, NULL);
    g_assert_no_error (error);
    g_subprocess_wait_check_async (child, NULL, sent, app);
    g_object_unref (child);
}

int
main (int argc, char **argv)
{
    GError *error = NULL;
    gchar *root = g_dir_make_tmp ("ana entrega-XXXXXX", &error);
    g_assert_no_error (error);
    Delivery delivery = {
        g_build_filename (root, "audio #1 ñ 東京.wav", NULL),
        g_build_filename (root, "audio %2.wav", NULL), 0
    };
    g_assert_true (g_file_set_contents (delivery.first, "test", -1, NULL));
    g_assert_true (g_file_set_contents (delivery.second, "test", -1, NULL));
    g_setenv ("ANATRANS_CONFIG_DIR", root, TRUE);
    g_setenv ("ANATRANS_DATA_DIR", root, TRUE);
    g_setenv ("WHISPER_MODEL", "/modelo-inexistente.bin", TRUE);
    g_setenv ("OUTPUT_DIR", root, TRUE);
    g_setenv ("TRANSCRIBE_BACKEND", "cpu", TRUE);
    g_unsetenv ("DISPLAY");
    g_unsetenv ("WAYLAND_DISPLAY");
    GTestDBus *bus = g_test_dbus_new (G_TEST_DBUS_NONE);
    g_test_dbus_up (bus);

    /* Sin receptor, el lote llega al motor y falla por el modelo ausente. */
    GSubprocess *local = g_subprocess_new (G_SUBPROCESS_FLAGS_STDOUT_PIPE, &error,
                                          g_getenv ("ANA_TEST_APP"), "--auto",
                                          delivery.first, NULL);
    g_assert_no_error (error);
    gchar *out = NULL;
    g_assert_true (g_subprocess_communicate_utf8 (local, NULL, NULL, &out, NULL, &error));
    g_assert_no_error (error);
    g_assert_cmpint (g_subprocess_get_exit_status (local), ==, 1);
    g_assert_nonnull (strstr (out, "Procesando 1 archivo(s)"));
    g_free (out);
    g_object_unref (local);

    /* Con receptor, GLib debe entregar ambos archivos una sola vez y en orden. */
    GApplication *app = g_application_new (ANA_APPLICATION_ID, G_APPLICATION_HANDLES_OPEN);
    g_signal_connect (app, "activate", G_CALLBACK (send_files), &delivery);
    g_signal_connect (app, "open", G_CALLBACK (receive_files), &delivery);
    g_assert_cmpint (g_application_run (app, argc, argv), ==, 0);
    g_assert_cmpuint (delivery.deliveries, ==, 1);
    g_object_unref (app);
    g_test_dbus_down (bus);
    g_object_unref (bus);
    g_remove (delivery.first);
    g_remove (delivery.second);
    g_free (delivery.first);
    g_free (delivery.second);
    g_assert_cmpint (g_rmdir (root), ==, 0);
    g_free (root);
    return 0;
}
