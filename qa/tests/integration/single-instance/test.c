/*
 * [PROYECTO] e02s01: instancia única y entrega de rutas vía DBus de GLib.
 *
 * Este test hace de "instancia primaria" con el mismo app-id
 * (org.anatrans.transcriptor) y lanza el binario real con `--auto`.
 * Comprueba que el segundo proceso entrega las rutas (incluidas rutas con
 * espacios y caracteres especiales) por la señal "open" y sale 0, sin crear
 * una segunda instancia de procesamiento.
 *
 * Requiere una sesión DBus: si no existe, el test se reejecuta dentro de
 * dbus-run-session; si no está disponible, se salta (exit 77).
 */
#include <glib.h>
#include <glib/gstdio.h>
#include <glib/gspawn.h>
#include <stdlib.h>
#include <unistd.h>
#include <gio/gio.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <string.h>

#ifndef ANATRANS_BIN
#define ANATRANS_BIN "transcriptor"
#endif

typedef struct {
    GPtrArray *paths;      /* rutas recibidas en la señal "open" */
    int child_exit;
    gboolean child_done;
    gboolean opened;
    GMainLoop *loop;
} TestState;

static void
on_open (GApplication *app, GFile **files, gint n_files, const char *hint,
         gpointer user_data)
{
    TestState *ts = user_data;
    (void) app;
    (void) hint;

    ts->opened = TRUE;
    for (gint i = 0; i < n_files; i++) {
        gchar *p = g_file_get_path (files[i]);
        if (p != NULL)
            g_ptr_array_add (ts->paths, p);
    }
    if (ts->child_done)
        g_main_loop_quit (ts->loop);
}

static void
on_child_exit (GPid pid, gint status, gpointer user_data)
{
    TestState *ts = user_data;
    ts->child_exit = status;
    ts->child_done = TRUE;
    g_spawn_close_pid (pid);
    if (ts->opened)
        g_main_loop_quit (ts->loop);
}

static gboolean
on_timeout (gpointer user_data)
{
    TestState *ts = user_data;
    g_main_loop_quit (ts->loop);
    g_test_message ("timeout esperando entrega/child");
    ts->opened = FALSE;
    return G_SOURCE_REMOVE;
}

typedef struct {
    const char *out_path;
    const char *err_path;
} RedirectPaths;

/* Redirige stdout/stderr del hijo a ficheros: los demonios que GTK lanza
 * al iniciar (portales en el bus privado) heredan los descriptores y, si
 * fueran tuberías, el padre esperaría su cierre para siempre. */
static void
child_redirect_stdio (gpointer user_data)
{
    RedirectPaths *p = user_data;
    int out = open (p->out_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    int err = open (p->err_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (out >= 0) {
        dup2 (out, 1);
        close (out);
    }
    if (err >= 0) {
        dup2 (err, 2);
        close (err);
    }
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);

    /* Bus propio SIEMPRE y stdio a fichero (mismo motivo que menu-e2e):
     * sin bus privado el hijo --auto hablaría con la app real del usuario,
     * y los demonios del bus heredan la tubería de ctest sin soltarla. */
    if (g_getenv ("ANATRANS_TEST_DBUS") == NULL) {
        const char *runner = "/usr/bin/dbus-run-session";
        if (!g_file_test (runner, G_FILE_TEST_IS_EXECUTABLE)) {
            g_print ("SKIP: sin dbus-run-session\n");
            return 77;
        }
        gchar *self = g_file_read_link ("/proc/self/exe", NULL);
        g_assert_nonnull (self);
        gchar log_tmpl[] = "/tmp/anatrans-single-instance-XXXXXX";
        int log_fd = g_mkstemp (log_tmpl);
        close (log_fd);

        gchar **envp = g_get_environ ();
        envp = g_environ_setenv (envp, "ANATRANS_TEST_DBUS", "1", TRUE);
        gchar *argv_wrap[] = { (char *) runner, "--", self, NULL };
        int wstatus = 0;
        GError *spawn_err = NULL;
        g_spawn_sync (NULL, argv_wrap, envp, G_SPAWN_DEFAULT,
                      child_redirect_stdio, &log_tmpl,
                      NULL, NULL, &wstatus, &spawn_err);
        g_assert_no_error (spawn_err);

        gchar *contents = NULL;
        if (g_file_get_contents (log_tmpl, &contents, NULL, NULL) &&
            contents != NULL)
            fputs (contents, stdout);
        g_free (contents);
        g_unlink (log_tmpl);
        g_strfreev (envp);
        g_free (self);
        return WIFEXITED (wstatus) ? WEXITSTATUS (wstatus) : 1;
    }

    /* Archivos de prueba: espacios, acentos y eñe. */
    GError *err = NULL;
    gchar *dir = g_dir_make_tmp ("anatrans-single-instance-XXXXXX", &err);
    g_assert_no_error (err);
    gchar *f1 = g_build_filename (dir, "mi grabación ñá.wav", NULL);
    gchar *f2 = g_build_filename (dir, "segundo archivo.mp4", NULL);
    g_assert_true (g_file_set_contents (f1, "fake", -1, NULL));
    g_assert_true (g_file_set_contents (f2, "fake", -1, NULL));

    /* Instancia primaria (mismo app-id que la GUI). */
    TestState ts = { NULL, -1, FALSE, FALSE, NULL };
    ts.paths = g_ptr_array_new_with_free_func (g_free);
    ts.loop = g_main_loop_new (NULL, FALSE);

    GApplication *primary = g_application_new ("org.anatrans.transcriptor",
                                               G_APPLICATION_HANDLES_OPEN);
    g_signal_connect (primary, "open", G_CALLBACK (on_open), &ts);
    g_application_register (primary, NULL, &err);
    g_assert_no_error (err);
    g_application_hold (primary); /* sin ventana: que no salga al idle */

    /* Segundo proceso: el binario real con --auto y las rutas. */
    gchar *argv_child[] = { ANATRANS_BIN, "--auto", f1, f2, NULL };
    GPid pid;
    g_assert_true (g_spawn_async (NULL, argv_child, NULL,
                                  G_SPAWN_DEFAULT | G_SPAWN_DO_NOT_REAP_CHILD,
                                  NULL, NULL, &pid, &err));
    g_assert_no_error (err);
    g_child_watch_add (pid, on_child_exit, &ts);
    g_timeout_add_seconds (30, on_timeout, &ts);

    g_main_loop_run (ts.loop);

    /* Entrega correcta y una sola instancia (el child sale 0). */
    g_assert_true (ts.opened);
    g_assert_cmpuint (ts.paths->len, ==, 2);
    g_assert_cmpstr (g_ptr_array_index (ts.paths, 0), ==, f1);
    g_assert_cmpstr (g_ptr_array_index (ts.paths, 1), ==, f2);
    g_assert_true (WIFEXITED (ts.child_exit));
    g_assert_cmpint (WEXITSTATUS (ts.child_exit), ==, 0);

    g_ptr_array_unref (ts.paths);
    g_main_loop_unref (ts.loop);
    g_object_unref (primary);
    g_free (f1);
    g_free (f2);
    g_rmdir (dir);
    g_free (dir);
    return 0;
}
