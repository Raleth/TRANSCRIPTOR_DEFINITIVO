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

    gchar *stdout_s = NULL, *stderr_s = NULL;
    int status = 0;

    /* Entorno aislado: config y modelos del usuario real no participan.
     * Sin modelo en modo sencillo, el lote falla de forma limpia (sin red). */
    gchar **envp = g_get_environ ();
    envp = g_environ_setenv (envp, "XDG_CONFIG_HOME", dir, TRUE);
    envp = g_environ_setenv (envp, "XDG_DATA_HOME", dir, TRUE);
    envp = g_environ_setenv (envp, "WHISPER_MODEL", "", TRUE);

    g_spawn_sync (NULL, argv, envp, G_SPAWN_DEFAULT, NULL, NULL,
                  &stdout_s, &stderr_s, &status, &err);
    g_assert_no_error (err);
    g_assert_true (WIFEXITED (status));

    const int exit_code = WEXITSTATUS (status);

    /* Una sola pasada de lote: intenta los 180 y falla por falta de modelo
     * (sin red en CI); los 20 inválidos se rechazan sin abortar el resto. */
    gchar *expected_summary = g_strdup_printf ("0 de %d", N_MEDIA);
    g_assert_nonnull (strstr (stdout_s, expected_summary));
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
    g_test_add_func ("/menu/batch-filter-paths", test_batch_filter_handles_paths);
    g_test_add_func ("/menu/auto-closed-app-batch", test_auto_closed_app_batch);
    return g_test_run ();
}
