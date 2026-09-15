/*
 * [PROYECTO] e02s03/e02s04: vía "app cerrada" del menú contextual.
 *
 * Lanza el binario real con `--auto` y 200 archivos (180 de medios, varios
 * con espacios y eñes, 20 con formato no soportado). Verifica:
 *   - una sola invocación que encola el lote completo (sin un proceso por
 *     archivo),
 *   - rechazo claro por archivo no compatible sin abortar el lote,
 *   - fallo elegante al no haber modelo (sin red en CI) con resumen final.
 *
 * ponytail: sin modelo whisper real no se puede verificar la transcripción
 * completa offline; el camino ffmpeg+whisper está cubierto por el pipeline
 * de producción y las pruebas de backend. Aquí se valida el punto de
 * entrada del menú: rutas, filtro y lote.
 */
#include "batch.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <glib/gspawn.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <string.h>

#ifndef ANATRANS_BIN
#define ANATRANS_BIN "transcriptor"
#endif

#define N_MEDIA  180
#define N_BAD    20
#define N_TOTAL  (N_MEDIA + N_BAD)

static void
create_fake (const char *path)
{
    g_assert_true (g_file_set_contents (path, "fake", -1, NULL));
}

static void
test_batch_filter_handles_paths (void)
{
    GError *err = NULL;
    gchar *dir = g_dir_make_tmp ("anatrans-menu-paths-XXXXXX", &err);
    g_assert_no_error (err);

    /* Espacios, acentos y eñe pasan intactos; lo inválido se filtra. */
    gchar *p1 = g_build_filename (dir, "mi grabación ñá.wav", NULL);
    gchar *p2 = g_build_filename (dir, "otro video (1).mp4", NULL);
    gchar *p3 = g_build_filename (dir, "notas.txt", NULL);
    create_fake (p1);
    create_fake (p2);
    create_fake (p3);

    char *list[] = { p1, p2, p3, (char *) "/ruta/inexistente/*.mp3" };
    GPtrArray *media = batch_filter_file_list (list, 4);
    g_assert_cmpuint (media->len, ==, 2);
    g_assert_cmpstr (g_ptr_array_index (media, 0), ==, p1);
    g_assert_cmpstr (g_ptr_array_index (media, 1), ==, p2);
    batch_free_file_list (media);

    g_free (p1);
    g_free (p2);
    g_free (p3);
    g_rmdir (dir);
    g_free (dir);
}

typedef struct {
    const char *out_path;
    const char *err_path;
} RedirectPaths;

/* Redirige stdout/stderr del hijo a ficheros: si se usaran tuberías, los
 * procesos que GTK lanza al iniciar (xdg-desktop-portal en el bus privado)
 * las heredan y g_spawn_sync espera su cierre para siempre. */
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

static void
test_auto_closed_app_batch (void)
{
    GError *err = NULL;
    gchar *dir = g_dir_make_tmp ("anatrans-menu-e2e-XXXXXX", &err);
    g_assert_no_error (err);

    /* 200 archivos: 180 medios + 20 no compatibles. */
    char **paths = g_new0 (char *, N_TOTAL + 1);
    for (int i = 0; i < N_TOTAL; i++) {
        if (i < N_MEDIA)
            paths[i] = g_strdup_printf ("%s/audios %d ñ.wav", dir, i);
        else
            paths[i] = g_strdup_printf ("%s/nota %d.txt", dir, i - N_MEDIA);
        create_fake (paths[i]);
    }

    /* argv: transcriptor --auto <rutas...> */
    char **argv = g_new0 (char *, N_TOTAL + 3);
    argv[0] = ANATRANS_BIN;
    argv[1] = "--auto";
    for (int i = 0; i < N_TOTAL; i++)
        argv[i + 2] = paths[i];

    gchar *out_path = g_build_filename (dir, "hijo-stdout.log", NULL);
    gchar *err_path = g_build_filename (dir, "hijo-stderr.log", NULL);
    RedirectPaths redir = { out_path, err_path };

    /* Entorno aislado: config y modelos del usuario real no participan.
     * Sin modelo en modo sencillo, el lote falla de forma limpia (sin red). */
    gchar **envp = g_get_environ ();
    envp = g_environ_setenv (envp, "XDG_CONFIG_HOME", dir, TRUE);
    envp = g_environ_setenv (envp, "XDG_DATA_HOME", dir, TRUE);
    envp = g_environ_setenv (envp, "WHISPER_MODEL", "", TRUE);

    int status = 0;
    /* NULL en stdout/stderr: sin tuberías que los portales hereden. */
    g_spawn_sync (NULL, argv, envp, G_SPAWN_DEFAULT,
                  child_redirect_stdio, &redir,
                  NULL, NULL, &status, &err);
    g_assert_no_error (err);
    g_assert_true (WIFEXITED (status));

    const int exit_code = WEXITSTATUS (status);

    gchar *stdout_s = NULL, *stderr_s = NULL;
    g_file_get_contents (out_path, &stdout_s, NULL, NULL);
    g_file_get_contents (err_path, &stderr_s, NULL, NULL);
    g_assert_nonnull (stdout_s);
    g_assert_nonnull (stderr_s);

    /* Una sola pasada de lote: intenta los 180 y falla por falta de modelo
     * (sin red en CI); los 20 inválidos se rechazan sin abortar el resto. */
    gchar *expected_summary = g_strdup_printf ("0 de %d", N_MEDIA);
    if (strstr (stdout_s, expected_summary) == NULL) {
        g_test_message ("child exit=%d\n--- stdout ---\n%.600s\n--- stderr ---\n%.600s",
                        exit_code, stdout_s, stderr_s);
        g_test_fail ();
        g_free (expected_summary);
        g_free (stdout_s);
        g_free (stderr_s);
        return;
    }
    for (int i = 0; i < N_TOTAL; i++) {
        gchar *name = g_path_get_basename (paths[i]);
        if (i >= N_MEDIA)
            g_assert_nonnull (strstr (stderr_s, name));
        g_free (name);
    }

    /* Sin modelo válido el lote no puede triunfar: código 1 limpio, no crash. */
    g_assert_cmpint (exit_code, ==, 1);

    g_free (expected_summary);
    g_free (stdout_s);
    g_free (stderr_s);
    g_free (out_path);
    g_free (err_path);
    g_strfreev (envp);
    for (int i = 0; i < N_TOTAL; i++)
        g_free (paths[i]);
    g_free (paths);
    g_free (argv);

    /* limpiar los archivos creados */
    GDir *d = g_dir_open (dir, 0, NULL);
    if (d != NULL) {
        const char *name;
        while ((name = g_dir_read_name (d)) != NULL) {
            gchar *p = g_build_filename (dir, name, NULL);
            g_remove (p);
            g_free (p);
        }
        g_dir_close (d);
    }
    g_rmdir (dir);
    g_free (dir);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);

    /* Bus propio SIEMPRE: si la app real del usuario está abierta, un --auto
     * en el bus de sesión le entregaría las rutas a ella. El wrapper corre
     * bajo dbus-run-session con el stdio desviado a un fichero: los demonios
     * del bus privado (dbus-broker, portales) heredan descriptores y, si
     * fuera una tubería (ctest), nunca la sueltan y ctest se cuelga. */
    if (g_getenv ("ANATRANS_TEST_DBUS") == NULL) {
        const char *runner = "/usr/bin/dbus-run-session";
        if (!g_file_test (runner, G_FILE_TEST_IS_EXECUTABLE)) {
            g_print ("SKIP: sin dbus-run-session\n");
            return 77;
        }
        gchar *self = g_file_read_link ("/proc/self/exe", NULL);
        g_assert_nonnull (self);
        gchar log_tmpl[] = "/tmp/anatrans-menu-e2e-XXXXXX";
        int log_fd = g_mkstemp (log_tmpl);
        close (log_fd);

        gchar **envp = g_get_environ ();
        envp = g_environ_setenv (envp, "ANATRANS_TEST_DBUS", "1", TRUE);
        gchar *argv_wrap[] = { (char *) runner, "--", self, NULL };
        RedirectPaths redir = { log_tmpl, log_tmpl };
        int wstatus = 0;
        GError *spawn_err = NULL;
        g_spawn_sync (NULL, argv_wrap, envp, G_SPAWN_DEFAULT,
                      child_redirect_stdio, &redir,
                      NULL, NULL, &wstatus, &spawn_err);
        g_assert_no_error (spawn_err);

        /* Reproducir el TAP del hijo (a nuestro stdout real) y salir con
         * su mismo código. */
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

    g_test_add_func ("/menu/batch-filter-paths", test_batch_filter_handles_paths);
    g_test_add_func ("/menu/auto-closed-app-batch", test_auto_closed_app_batch);
    return g_test_run ();
}
