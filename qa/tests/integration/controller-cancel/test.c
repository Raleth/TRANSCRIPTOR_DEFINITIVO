/* ============================================================================
 * qa/tests/integration/controller-cancel/test.c — cancelación del lote.
 *
 * e03s02: controller_cancel() debe detener el lote entre archivos: los
 * archivos aún no procesados se omiten y se publica FINISHED anticipado.
 * ========================================================================== */

#include "controller.h"
#include "config.h"

#include <glib.h>
#include <glib/gstdio.h>

typedef struct {
    GMainLoop *loop;
    int report_events;
    int finished_events;
    gboolean cancelled;
} TestState;

static void
on_event (const ControllerEvent *ev, gpointer user_data)
{
    TestState *ts = user_data;

    switch (ev->type) {
    case CONTROLLER_EVENT_REPORT:
        ts->report_events++;
        /* tras el primer archivo fallido, cancelamos el resto */
        if (!ts->cancelled) {
            ts->cancelled = TRUE;
            controller_cancel ();
        }
        break;
    case CONTROLLER_EVENT_FINISHED:
        ts->finished_events++;
        g_main_loop_quit (ts->loop);
        break;
    default:
        break;
    }
}

/* ffmpeg falso: tarda 1 s y falla, para dar ventana a cancelar */
static void
write_fake_ffmpeg (const char *path)
{
    gchar *script = g_strdup_printf (
        "#!/bin/sh\n"
        "sleep 1\n"
        "exit 1\n");
    g_assert_true (g_file_set_contents (path, script, -1, NULL));
    g_assert_cmpint (g_chmod (path, 0755), ==, 0);
    g_free (script);
}

static gboolean
quit_loop (gpointer user_data)
{
    GMainLoop *loop = user_data;
    g_main_loop_quit (loop);
    return G_SOURCE_REMOVE;
}

static void
test_cancel_skips_remaining_files (void)
{
    gchar *dir = g_dir_make_tmp ("anatrans-cancel-test-XXXXXX", NULL);
    g_assert_nonnull (dir);

    gchar *ffmpeg = g_build_filename (dir, "ffmpeg-fake", NULL);
    write_fake_ffmpeg (ffmpeg);
    g_setenv ("FFMPEG_BIN", ffmpeg, TRUE);
    g_setenv ("WHISPER_MODEL", "", TRUE);

    controller_init ();

    enum { N_FILES = 3 };
    char *files[N_FILES];
    for (int i = 0; i < N_FILES; i++)
        files[i] = g_build_filename (dir, "audio.wav", NULL); /* nunca existe */

    TestState ts = { NULL, 0, 0, FALSE };
    ts.loop = g_main_loop_new (NULL, FALSE);

    ControllerJob job = {
        .files = files,
        .n_files = N_FILES,
        .urls = NULL,
        .n_urls = 0,
        .download_dir = (char *) dir,
        .output_dir = g_build_filename (dir, "out", NULL),
        .model_path = (char *) g_build_filename (dir, "no-existe.bin", NULL),
        .language = (char *) "auto",
        .format_id = (char *) "txt",
        .backend_id = (char *) "auto",
    };

    g_assert_true (controller_start (&job, on_event, &ts));

    g_timeout_add_seconds (30, quit_loop, ts.loop);
    g_main_loop_run (ts.loop);

    /* cancelado tras el primer archivo: no se procesaron los 3 */
    g_assert_cmpint (ts.finished_events, ==, 1);
    g_assert_cmpint (ts.report_events, <, N_FILES);

    controller_shutdown ();

    g_free (files[0]);
    g_free (job.output_dir);
    g_free (job.model_path);
    g_free (ffmpeg);
    g_free (dir);
    g_main_loop_unref (ts.loop);
    g_unsetenv ("FFMPEG_BIN");
    g_unsetenv ("WHISPER_MODEL");
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/controller/cancel-entre-archivos",
                     test_cancel_skips_remaining_files);
    return g_test_run ();
}
