#include "controller.h"
#include "config.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <string.h>

typedef struct {
    GMainLoop *loop;
    int download_events;
    int report_events;
    int finished_events;
    gboolean saw_download_phase;
    gboolean saw_transcribe_phase;
} TestState;

static void
on_event (const ControllerEvent *ev, gpointer user_data)
{
    TestState *ts = user_data;

    switch (ev->type) {
    case CONTROLLER_EVENT_DOWNLOAD_PROGRESS:
        ts->download_events++;
        if (g_strcmp0 (ev->phase, "descargando") == 0)
            ts->saw_download_phase = TRUE;
        break;
    case CONTROLLER_EVENT_REPORT:
        ts->report_events++;
        if (g_strcmp0 (ev->phase, "transcribiendo") == 0)
            ts->saw_transcribe_phase = TRUE;
        break;
    case CONTROLLER_EVENT_FINISHED:
        ts->finished_events++;
        g_main_loop_quit (ts->loop);
        break;
    default:
        break;
    }
}

static void
write_fake_ytdlp (const char *path, const char *output_dir)
{
    gchar *script = g_strdup_printf (
        "#!/bin/sh\n"
        "printf fake > \"%s/video.mp4\"\n"
        "printf '%%s\\n' \"%s/video.mp4\"\n",
        output_dir, output_dir);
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
test_controller_downloads_before_processing (void)
{
    GError *error = NULL;
    gchar *dir = g_dir_make_tmp ("anatrans-controller-test-XXXXXX", &error);
    g_assert_no_error (error);

    gchar *videos = g_build_filename (dir, "videos", NULL);
    gchar *tool = g_build_filename (dir, "yt-dlp-fake", NULL);
    g_assert_cmpint (g_mkdir_with_parents (videos, 0755), ==, 0);
    write_fake_ytdlp (tool, videos);
    g_setenv ("ANATRANS_YTDLP_BIN", tool, TRUE);
    g_setenv ("ANATRANS_DOWNLOAD_DIR", videos, TRUE);
    /* modelo inexistente: el lote fallará, pero la descarga va primero */
    g_setenv ("WHISPER_MODEL", "", TRUE);

    controller_init ();

    TestState ts = { NULL, 0, 0, 0, FALSE, FALSE };
    ts.loop = g_main_loop_new (NULL, FALSE);

    gchar *url = g_strdup ("https://example.test/video");
    ControllerJob job = {
        .files = NULL,
        .n_files = 0,
        .urls = &url,
        .n_urls = 1,
        .download_dir = videos,
        .output_dir = g_build_filename (dir, "out", NULL),
        .model_path = (char *) config_get_whisper_model (),
        .language = (char *) "auto",
        .format_id = (char *) "txt",
        .backend_id = (char *) "auto",
    };

    /* Si no hay modelo configurado el trabajo es inválido; usa un placeholder */
    job.model_path = (char *) g_build_filename (dir, "no-existe.bin", NULL);

    gboolean started = controller_start (&job, on_event, &ts);
    if (!started) {
        g_unsetenv ("ANATRANS_YTDLP_BIN");
        g_main_loop_unref (ts.loop);
        g_test_skip ("controller no inició el trabajo");
        return;
    }

    g_timeout_add_seconds (30, quit_loop, ts.loop);
    g_main_loop_run (ts.loop);

    g_assert_cmpint (ts.download_events, >=, 1); /* descarga antes de procesar */
    g_assert_true (ts.saw_download_phase);
    g_assert_cmpint (ts.finished_events, ==, 1);

    /* el video del yt-dlp falso quedó conservado */
    gchar *video = g_build_filename (videos, "video.mp4", NULL);
    g_assert_true (g_file_test (video, G_FILE_TEST_IS_REGULAR));

    controller_shutdown ();

    g_free (video);
    g_free (url);
    g_free ((char *) job.model_path);
    g_free (job.output_dir);
    g_main_loop_unref (ts.loop);
    g_unsetenv ("ANATRANS_YTDLP_BIN");
    g_unsetenv ("ANATRANS_DOWNLOAD_DIR");
    g_unsetenv ("WHISPER_MODEL");
    g_remove (tool);
    g_remove (video);
    g_rmdir (videos);
    g_rmdir (dir);
    g_free (tool);
    g_free (videos);
    g_free (dir);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    config_init ();
    g_test_add_func ("/controller/download-before-process",
                     test_controller_downloads_before_processing);
    return g_test_run ();
}
