/* [PROYECTO] Lote real con un fallo recuperable y dos entradas homónimas.
 * Los archivos del usuario se leen sin modificarlos. Todo se escribe en
 * una carpeta temporal, incluidos la caché del VAD y el documento previo. */
#include "cleanup.h"
#include "config.h"
#include "controller.h"
#include "models.h"

#include <gio/gio.h>
#include <glib/gstdio.h>

typedef struct {
    GMainLoop *loop;
    GThread *main_thread;
    int models;
    int conversions;
    int progress;
    int completed;
    int reports;
} Batch;

static void
receive (const ControllerEvent *event, gpointer data)
{
    Batch *batch = data;
    g_assert_true (g_thread_self () == batch->main_thread);
    g_assert_cmpint (event->total, ==, 3);
    switch (event->type) {
    case CONTROLLER_EVENT_PROGRESS:
        g_assert_cmpint (event->file_percent, >=, 0);
        g_assert_cmpint (event->file_percent, <=, 100);
        if (g_str_equal (event->phase, "modelo"))
            batch->models++;
        if (g_str_equal (event->phase, "convirtiendo"))
            batch->conversions++;
        if (g_str_equal (event->phase, "transcribiendo"))
            batch->progress++;
        if (g_str_equal (event->phase, "listo")) {
            batch->completed++;
            g_assert_cmpint (event->done, ==, batch->completed);
            g_assert_cmpint (event->file_percent, ==, 100);
        }
        break;
    case CONTROLLER_EVENT_REPORT:
        batch->reports++;
        g_assert_nonnull (event->message);
        g_assert_cmpint (event->done, ==, batch->reports);
        g_assert_cmpint (event->success, ==, event->done != 2);
        break;
    case CONTROLLER_EVENT_FINISHED:
        g_assert_cmpint (event->ok_count, ==, 2);
        g_assert_false (event->success);
        g_assert_false (controller_is_running ());
        g_assert_null (cleanup_get_wav_dir ());
        g_main_loop_quit (batch->loop);
        break;
    default:
        g_assert_not_reached ();
    }
}

int
main (void)
{
    gchar *root = g_dir_make_tmp ("ana voz ñ 東京-XXXXXX", NULL);
    g_assert_nonnull (root);
    gchar *model = g_strdup (g_getenv ("ANA_TEST_MODEL"));
    GFile *sample = g_file_new_for_path (g_getenv ("ANA_TEST_AUDIO"));
    const char *vad = g_getenv ("ANA_TEST_VAD");
    gchar *uri = vad != NULL && *vad != '\0' ? g_filename_to_uri (vad, NULL, NULL) : NULL;
    g_setenv ("ANATRANS_VAD_URL", uri != NULL ? uri : "file:///sin-vad.bin", TRUE);
    g_setenv ("ANATRANS_CONFIG_DIR", root, TRUE);
    g_setenv ("ANATRANS_DATA_DIR", root, TRUE);
    gchar *other = g_build_filename (root, "Otra ruta", NULL);
    g_assert_cmpint (g_mkdir (other, 0700), ==, 0);
    gchar *paths[] = {
        g_build_filename (root, "Voz ñ.wav", NULL),
        g_build_filename (root, "dañado.wav", NULL),
        g_build_filename (other, "Voz ñ.wav", NULL)
    };
    for (int i = 0; i < 3; i += 2) {
        GFile *target = g_file_new_for_path (paths[i]);
        g_assert_true (g_file_copy (sample, target, G_FILE_COPY_NONE, NULL, NULL, NULL, NULL));
        g_object_unref (target);
    }
    g_object_unref (sample);
    g_assert_true (g_file_set_contents (paths[1], "error", -1, NULL));
    gchar *out[] = {
        g_build_filename (root, "Voz ñ_transcripcion.txt", NULL),
        g_build_filename (root, "Voz ñ_transcripcion_2.txt", NULL),
        g_build_filename (root, "Voz ñ_transcripcion_3.txt", NULL)
    };
    g_assert_true (g_file_set_contents (out[0], "anterior", -1, NULL));
    config_init ();
    backend_init ();
    controller_init ();
    Batch batch = { .loop = g_main_loop_new (NULL, FALSE), .main_thread = g_thread_self () };
    ControllerJob job = {
        .files = paths, .n_files = 3, .output_dir = root, .download_dir = root,
        .model_path = model, .language = "auto", .format_id = "txt", .backend_id = "auto"
    };
    g_assert_true (controller_start (&job, receive, &batch));
    g_assert_false (controller_start (&job, receive, &batch));
    g_main_loop_run (batch.loop);
    g_assert_cmpint (batch.models, ==, 1);
    g_assert_cmpint (batch.conversions, ==, 3);
    g_assert_cmpint (batch.progress, >, 0);
    g_assert_cmpint (batch.completed, ==, 3);
    g_assert_cmpint (batch.reports, ==, 3);

    /* Misma voz de prueba, ahora desde una carpeta confirmada. Hay dos
     * audios válidos, uno dañado y un tercero válido en otra subcarpeta.
     * El archivo manual y la URL pendiente deben quedar fuera del lote. */
    gchar *extra = g_build_filename (root, "otra.WAV", NULL);
    GFile *src = g_file_new_for_path (paths[0]);
    GFile *dst = g_file_new_for_path (extra);
    g_assert_true (g_file_copy (src, dst, G_FILE_COPY_NONE, NULL, NULL, NULL, NULL));
    g_object_unref (src);
    g_object_unref (dst);
    char *url = "esquema-invalido";
    job.files = &paths[2];
    job.n_files = 1;
    job.urls = &url;
    job.n_urls = 1;
    Batch folder = { .loop = batch.loop, .main_thread = batch.main_thread };
    GError *error = NULL;
    g_assert_cmpint (controller_start_folder (root, &job, receive, &folder, &error), ==, 3);
    g_assert_no_error (error);
    g_assert_true (controller_is_running ());
    g_assert_cmpint (controller_start_folder (root, &job, receive, &folder, &error), ==, -1);
    g_assert_error (error, G_FILE_ERROR, G_FILE_ERROR_AGAIN);
    g_clear_error (&error);
    g_main_loop_run (folder.loop);
    g_assert_cmpint (folder.models, ==, 1);
    g_assert_cmpint (folder.completed, ==, 3);
    g_assert_cmpint (folder.reports, ==, 3);
    g_assert_true (job.files == &paths[2] && job.urls == &url);
    g_assert_cmpint (job.n_files, ==, 1);
    g_assert_cmpint (job.n_urls, ==, 1);
    const char *outputs[] = { "Voz ñ_transcripcion_4.txt", "otra_transcripcion.txt" };
    for (guint i = 0; i < G_N_ELEMENTS (outputs); i++) {
        gchar *path = g_build_filename (root, outputs[i], NULL);
        gchar *text = NULL;
        g_assert_true (g_file_get_contents (path, &text, NULL, NULL));
        g_assert_cmpstr (g_strstrip (text), !=, "");
        g_free (text);
        g_assert_cmpint (g_remove (path), ==, 0);
        g_free (path);
    }
    g_assert_cmpint (g_remove (extra), ==, 0);
    g_free (extra);
    controller_shutdown ();
    backend_shutdown ();
    g_main_loop_unref (batch.loop);
    for (guint i = 0; i < G_N_ELEMENTS (out); i++) {
        gchar *text = NULL;
        g_assert_true (g_file_get_contents (out[i], &text, NULL, NULL));
        if (i == 0)
            g_assert_cmpstr (text, ==, "anterior");
        else
            g_assert_cmpstr (g_strstrip (text), !=, "");
        g_free (text);
        g_assert_cmpint (g_remove (out[i]), ==, 0);
        g_assert_cmpint (g_remove (paths[i]), ==, 0);
        g_free (out[i]);
        g_free (paths[i]);
    }
    gchar *cached = g_build_filename (models_get_dir (), "silero-v5.1.2-ggml.bin", NULL);
    if (uri != NULL)
        g_assert_cmpint (g_remove (cached), ==, 0);
    g_assert_cmpint (g_rmdir (models_get_dir ()), ==, 0);
    g_assert_cmpint (g_rmdir (other), ==, 0);
    g_assert_cmpint (g_rmdir (root), ==, 0);
    g_free (cached);
    g_free (model);
    g_free (other);
    g_free (root);
    g_free (uri);
    return 0;
}
