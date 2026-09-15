/* ============================================================================
 * qa/tests/integration/auto-tray/test.c — el modo --auto muestra icono.
 *
 * BUG: al transcribir desde el menú contextual con la app cerrada, el lote
 * corría headless sin tray_init ni main loop, así que no aparecía el icono
 * de bandeja. Verificamos el efecto observable: el nombre de bus
 * org.kde.StatusNotifierItem-<pid> debe registrarse en la sesión DBus
 * mientras el lote corre.
 * ========================================================================== */

#include <glib.h>
#include <glib/gstdio.h>
#include <gio/gio.h>

#include <string.h>
#include <sys/types.h>
#include <signal.h>

static void
write_fake_ffmpeg (const char *path)
{
    /* tarda 2 s y falla: ventana para detectar el nombre de bus */
    gchar *script = g_strdup_printf (
        "#!/bin/sh\n"
        "sleep 2\n"
        "exit 1\n");
    g_assert_true (g_file_set_contents (path, script, -1, NULL));
    g_assert_cmpint (g_chmod (path, 0755), ==, 0);
    g_free (script);
}

static gboolean
sni_name_present (void)
{
    GError *err = NULL;
    GDBusConnection *bus = g_bus_get_sync (G_BUS_TYPE_SESSION, NULL, &err);
    if (bus == NULL) {
        g_error_free (err);
        return FALSE;
    }

    GVariant *reply = g_dbus_connection_call_sync (
        bus, "org.freedesktop.DBus", "/org/freedesktop/DBus",
        "org.freedesktop.DBus", "ListNames", NULL,
        G_VARIANT_TYPE ("(as)"), G_DBUS_CALL_FLAGS_NONE, 2000, NULL, &err);
    gboolean found = FALSE;
    if (reply != NULL) {
        const gchar **names;
        g_variant_get (reply, "(^a&s)", &names);
        for (int i = 0; names[i] != NULL; i++) {
            if (g_str_has_prefix (names[i], "org.kde.StatusNotifierItem-")) {
                found = TRUE;
                break;
            }
        }
        g_free (names);
        g_variant_unref (reply);
    } else {
        g_error_free (err);
    }
    g_object_unref (bus);
    return found;
}

static void
test_auto_registers_tray (void)
{
    if (g_getenv ("DBUS_SESSION_BUS_ADDRESS") == NULL)
        g_test_skip ("sin bus de sesión DBus en el entorno de test");

    gchar *dir = g_dir_make_tmp ("anatrans-auto-tray-XXXXXX", NULL);
    g_assert_nonnull (dir);

    gchar *ffmpeg = g_build_filename (dir, "ffmpeg-fake", NULL);
    write_fake_ffmpeg (ffmpeg);

    gchar *wav = g_build_filename (dir, "audio.wav", NULL);
    gchar *nada = g_strdup ("x");
    g_assert_true (g_file_set_contents (wav, nada, 1, NULL));
    g_free (nada);

    const char *bin = TRANSRIPTOR_BIN;
    g_assert_true (g_file_test (bin, G_FILE_TEST_IS_EXECUTABLE));

    gchar *model = g_build_filename (dir, "no-existe.bin", NULL);
    gchar *out_dir = g_build_filename (dir, "out", NULL);
    gchar *cmd = g_strdup_printf (
        "%s --auto %s", bin, wav);
    gchar **env = g_get_environ ();
    env = g_environ_setenv (env, "FFMPEG_BIN", ffmpeg, TRUE);
    env = g_environ_setenv (env, "WHISPER_MODEL", model, TRUE);
    env = g_environ_setenv (env, "OUTPUT_DIR", out_dir, TRUE);
    GError *err = NULL;
    GSubprocess *proc = g_subprocess_newv (
        (const gchar *const *) g_strsplit (cmd, " ", 0),
        G_SUBPROCESS_FLAGS_NONE, &err);
    g_assert_no_error (err);
    g_free (cmd);

    /* mientras el lote corre (ffmpeg falso tarda 2 s), el nombre SNI
     * debe estar registrado en el bus de sesión */
    gboolean visible = FALSE;
    for (int i = 0; i < 50 && !visible; i++) {
        g_usleep (G_USEC_PER_SEC / 5);
        visible = sni_name_present ();
    }
    g_assert_true (visible);

    /* el proceso termina solo al finalizar el lote */
    gint status = 0;
    GTimer *timer = g_timer_new ();
    while (!g_subprocess_get_if_exited (proc)) {
        g_assert_cmpfloat (g_timer_elapsed (timer, NULL), <, 30.0);
        g_usleep (G_USEC_PER_SEC / 10);
    }
    status = g_subprocess_get_exit_status (proc);
    g_assert_cmpint (status, ==, 0 ? 0 : 1); /* el archivo falla con ffmpeg falso */

    g_timer_destroy (timer);
    g_object_unref (proc);
    g_strfreev (env);
    g_free (ffmpeg);
    g_free (wav);
    g_free (model);
    g_free (out_dir);
    g_free (dir);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/auto/tray-registrado", test_auto_registers_tray);
    return g_test_run ();
}
