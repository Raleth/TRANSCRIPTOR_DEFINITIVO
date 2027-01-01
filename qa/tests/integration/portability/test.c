/* [PROYECTO] Rutas UTF-8, preferencias y salidas sin red ni modelo real. */
#include "batch.h"
#include "config.h"
#include "formats.h"
#include "models.h"

#include <glib/gstdio.h>
#include <string.h>

static void
test_preferences (const char *dir)
{
    g_setenv ("ANATRANS_CONFIG_DIR", dir, TRUE);
    g_setenv ("ANATRANS_DATA_DIR", dir, TRUE);
    g_unsetenv ("WHISPER_MODEL");
    g_unsetenv ("OUTPUT_DIR");
    config_init ();
    g_assert_cmpstr (config_get_model_mode (), ==, "easy");
    g_assert_cmpstr (config_get_easy_model (), ==, "large-v3-turbo");
    g_assert_cmpstr (config_get_output_dir (), ==, "transcripciones");

    config_set_model_mode ("custom");
    config_set_whisper_model ("Modelo 東京.bin");
    config_set_output_dir ("Salida ñ");
    config_set_download_dir ("Vídeos");
    config_set_transcript_lang ("es");
    config_set_transcript_format ("pdf");
    config_set_transcription_backend ("cpu");
    config_set_ui_language ("en");
    config_set_easy_model ("small");
    g_assert_true (config_save ());

    GKeyFile *saved = g_key_file_new ();
    g_assert_true (g_key_file_load_from_file (saved, config_get_config_file (),
                                              G_KEY_FILE_NONE, NULL));
    gchar *model = g_key_file_get_string (saved, "preferences", "whisper-model", NULL);
    g_assert_cmpstr (model, ==, config_get_whisper_model ());
    g_free (model);
    g_key_file_free (saved);
    g_setenv ("OUTPUT_DIR", "Otra ruta", TRUE);
    g_assert_cmpstr (config_get_output_dir (), ==, "Otra ruta");
    g_unsetenv ("OUTPUT_DIR");
    g_assert_cmpstr (config_get_output_dir (), ==, "Salida ñ");
    g_assert_cmpstr (config_get_download_dir (), ==, "Vídeos");
    g_assert_cmpstr (config_get_transcript_format (), ==, "pdf");
    g_assert_cmpstr (config_get_transcript_lang (), ==, "es");
    g_assert_cmpstr (config_get_ui_language (), ==, "en");
    g_assert_cmpstr (config_get_transcription_backend (), ==, "cpu");
    g_remove (config_get_config_file ());

    config_set_model_mode ("easy");
    gchar *path = models_path ("small");
    g_assert_cmpstr (config_get_whisper_model (), ==, path);
    g_assert_true (g_file_set_contents (path, "modelo truncado", -1, NULL));
    g_assert_false (models_is_downloaded ("small"));
    g_assert_nonnull (models_first_missing ());
    g_remove (path);
    g_free (path);
    g_rmdir (models_get_dir ());
}

static void
test_batch (const char *dir)
{
    gchar *media = g_build_filename (dir, "Grabación 東京.WAV", NULL);
    gchar *hidden = g_build_filename (dir, ".oculto.mp3", NULL);
    g_assert_true (g_file_set_contents (media, "audio", -1, NULL));
    g_assert_true (g_file_set_contents (hidden, "audio", -1, NULL));
    GPtrArray *files = batch_scan_folder (dir, NULL);
    g_assert_cmpuint (files->len, ==, 1);
    g_assert_cmpstr (g_ptr_array_index (files, 0), ==, media);
    batch_free_file_list (files);

    gchar *paths[] = { media, media, NULL };
    files = batch_filter_file_list (paths, G_N_ELEMENTS (paths));
    g_assert_cmpuint (files->len, ==, 1);
    batch_free_file_list (files);
    g_remove (media);
    g_remove (hidden);
    g_free (media);
    g_free (hidden);
}

static void
test_formats (const char *dir)
{
    TranscriptSegment segment = { .text = "España y 東京 & <texto>" };
    TranscriptDocument doc = { .segments = &segment, .n_segments = 1,
                               .source_name = "Grabación ñ.wav" };
    const GPtrArray *writers = formats_list ();
    g_assert_cmpstr (formats_get_default ()->id, ==, "docx");
    for (guint i = 0; i < writers->len; i++) {
        const FormatWriter *writer = g_ptr_array_index (writers, i);
        gchar *name = g_strdup_printf ("Salida 東京.%s", writer->extension);
        gchar *path = g_build_filename (dir, name, NULL);
        GError *error = NULL;
        g_assert_true (writer->write (&doc, path, &error));
        g_assert_no_error (error);
        gchar *data = NULL;
        gsize size = 0;
        g_assert_true (g_file_get_contents (path, &data, &size, NULL));
        g_assert_cmpuint (size, >, 4);
        if (strcmp (writer->id, "pdf") == 0)
            g_assert_true (g_str_has_prefix (data, "%PDF"));
        else if (strcmp (writer->id, "docx") == 0)
            g_assert_true (g_str_has_prefix (data, "PK"));
        else
            g_assert_nonnull (strstr (data, "España y 東京"));
        g_free (data);
        g_remove (path);
        g_free (path);
        g_free (name);

        g_assert_false (writer->write (&doc, dir, &error));
        g_assert_nonnull (error);
        g_clear_error (&error);
    }
}

int
main (void)
{
    gchar *root = g_dir_make_tmp ("anatrans-prueba-XXXXXX", NULL);
    g_assert_nonnull (root);
    gchar *dir = g_build_filename (root, "Rutas ñ 東京", NULL);
    g_assert_cmpint (g_mkdir (dir, 0700), ==, 0);
    test_preferences (dir);
    test_batch (dir);
    test_formats (dir);
    g_assert_cmpint (g_rmdir (dir), ==, 0);
    g_assert_cmpint (g_rmdir (root), ==, 0);
    g_free (dir);
    g_free (root);
    return 0;
}
