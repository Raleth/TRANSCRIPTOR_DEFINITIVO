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
    gboolean saw_model_phase;
    gboolean saw_failed_download;
} TestState;

static void
on_event (const ControllerEvent *ev, gpointer user_data)
{
    TestState *ts = user_data;

    switch (ev->type) {
    case CONTROLLER_EVENT_DOWNLOAD_PROGRESS:
        ts->download_events++;
        g_assert_cmpint (ev->total, ==, 2);
        if (g_strcmp0 (ev->phase, "descargando") == 0)
            ts->saw_download_phase = TRUE;
        break;
    case CONTROLLER_EVENT_PROGRESS:
        g_assert_true (ts->saw_download_phase);
        g_assert_cmpint (ev->file_percent, >=, 0);
        g_assert_cmpint (ev->file_percent, <=, 100);
        if (g_strcmp0 (ev->phase, "modelo") == 0)
            ts->saw_model_phase = TRUE;
        break;
    case CONTROLLER_EVENT_REPORT:
        ts->report_events++;
        if (g_strcmp0 (ev->phase, "descarga") == 0 && !ev->success)
            ts->saw_failed_download = TRUE;
        break;
    case CONTROLLER_EVENT_FINISHED:
        g_assert_cmpint (ev->total, ==, 2);
        g_assert_cmpint (ev->ok_count, ==, 0);
        g_assert_false (ev->success);
        g_assert_false (controller_is_running ());
        ts->finished_events++;
        g_main_loop_quit (ts->loop);
        break;
    default:
        break;
    }
}

static gboolean
quit_loop (gpointer user_data)
{
    GMainLoop *loop = user_data;
    g_main_loop_quit (loop);
    return G_SOURCE_REMOVE;
}

static void
count_event (const ControllerEvent *event, gpointer data)
{
    (void) event;
    guint *count = data;
    (*count)++;
}

static void
test_folder_without_media (void)
{
    GError *error = NULL;
    gchar *dir = g_dir_make_tmp ("ana carpeta ñ-XXXXXX", &error);
    g_assert_no_error (error);
    gchar *note = g_build_filename (dir, "nota.txt", NULL);
    g_assert_true (g_file_set_contents (note, "no es audio", -1, NULL));
    char *url = "https://example.invalid/pendiente";
    ControllerJob pending = {
        .files = &note, .n_files = 1, .urls = &url, .n_urls = 1,
        .output_dir = dir, .model_path = "ausente.bin"
    };
    guint callbacks = 0;
    g_assert_cmpint (controller_start_folder (dir, &pending, count_event,
                                              &callbacks, &error), ==, 0);
    g_assert_no_error (error);
    g_assert_false (controller_is_running ());
    g_assert_cmpint (g_remove (note), ==, 0);
    g_assert_cmpint (g_rmdir (dir), ==, 0);
    g_assert_cmpint (controller_start_folder (dir, &pending, count_event,
                                              &callbacks, &error), ==, -1);
    g_assert_nonnull (error);
    g_clear_error (&error);
    g_assert_false (controller_is_running ());
    g_assert_cmpuint (callbacks, ==, 0);
    g_free (note);
    g_free (dir);
}

static void
test_shutdown_with_pending_events (void)
{
    gchar *url = "esquema-invalido";
    ControllerJob job = {
        .urls = &url, .n_urls = 1, .download_dir = ".",
        .output_dir = ".", .model_path = "ausente.bin"
    };
    guint callbacks = 0;
    g_assert_true (controller_start (&job, count_event, &callbacks));
    controller_shutdown (); /* el hilo acaba antes de atender sus eventos */
    controller_init ();
    while (g_main_context_iteration (NULL, FALSE))
        ;
    g_assert_cmpuint (callbacks, ==, 0);
    g_assert_false (controller_is_running ());
    controller_shutdown ();
}

static void
test_controller_downloads_before_processing (void)
{
    GError *error = NULL;
    gchar *dir = g_dir_make_tmp ("anatrans-controller-test-XXXXXX", &error);
    g_assert_no_error (error);

    gchar *videos = g_build_filename (dir, "videos", NULL);
    g_assert_cmpint (g_mkdir_with_parents (videos, 0755), ==, 0);
    g_assert_nonnull (g_getenv ("ANATRANS_YTDLP_BIN"));
    g_setenv ("ANATRANS_DOWNLOAD_DIR", videos, TRUE);
    /* modelo inexistente: el lote fallará, pero la descarga va primero */
    g_setenv ("WHISPER_MODEL", "", TRUE);

    controller_init ();

    TestState ts = { 0 };
    ts.loop = g_main_loop_new (NULL, FALSE);

    gchar *urls[] = { "https://example.test/video", "esquema-invalido" };
    ControllerJob job = {
        .files = NULL,
        .n_files = 0,
        .urls = urls,
        .n_urls = 2,
        .download_dir = videos,
        .output_dir = g_build_filename (dir, "out", NULL),
        .model_path = g_build_filename (dir, "no-existe.bin", NULL),
        .language = (char *) "auto",
        .format_id = (char *) "txt",
        .backend_id = (char *) "auto",
    };

    g_assert_true (controller_start (&job, on_event, &ts));
    g_assert_false (controller_start (&job, on_event, &ts));
    guint timeout = g_timeout_add_seconds (30, quit_loop, ts.loop);
    g_main_loop_run (ts.loop);
    g_source_remove (timeout);

    g_assert_cmpint (ts.download_events, >=, 1); /* descarga antes de procesar */
    g_assert_true (ts.saw_download_phase);
    g_assert_true (ts.saw_model_phase);
    g_assert_true (ts.saw_failed_download);
    g_assert_cmpint (ts.report_events, ==, 3);
    g_assert_cmpint (ts.finished_events, ==, 1);

    /* el video del yt-dlp falso quedó conservado */
    gchar *video = g_build_filename (videos, "video.mp4", NULL);
    g_assert_true (g_file_test (video, G_FILE_TEST_IS_REGULAR));

    g_assert_false (controller_is_running ());
    controller_shutdown ();

    g_remove (video);
    g_free (video);
    gchar *args = g_build_filename (videos, "args", NULL);
    g_remove (args);
    g_free (args);
    g_free ((char *) job.model_path);
    g_rmdir (job.output_dir);
    g_free (job.output_dir);
    g_main_loop_unref (ts.loop);
    g_unsetenv ("ANATRANS_DOWNLOAD_DIR");
    g_unsetenv ("WHISPER_MODEL");
    g_rmdir (videos);
    g_rmdir (dir);
    g_free (videos);
    g_free (dir);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    backend_init ();
    g_test_add_func ("/controller/download-before-process",
                     test_controller_downloads_before_processing);
    g_test_add_func ("/controller/shutdown-pending", test_shutdown_with_pending_events);
    g_test_add_func ("/controller/folder-without-media", test_folder_without_media);
    int result = g_test_run ();
    backend_shutdown ();
    return result;
}
