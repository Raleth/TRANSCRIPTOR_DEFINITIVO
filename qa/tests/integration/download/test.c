#include "download.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <sys/stat.h>

static void
write_fake_ytdlp (const char *path, const char *output_dir)
{
    gchar *script = g_strdup_printf (
        "#!/bin/sh\n"
        "printf '%%s\\n' \"$@\" > \"%s/args\"\n"
        "printf fake > \"%s/video.mp4\"\n"
        "printf '%%s\\n' \"%s/video.mp4\"\n",
        output_dir, output_dir, output_dir);
    g_assert_true (g_file_set_contents (path, script, -1, NULL));
    g_assert_cmpint (g_chmod (path, 0755), ==, 0);
    g_free (script);
}

static void
test_url_validation (void)
{
    g_assert_true (download_url_is_valid ("https://example.test/video"));
    g_assert_true (download_url_is_valid ("http://example.test/video"));
    g_assert_false (download_url_is_valid ("ftp://example.test/video"));
    g_assert_false (download_url_is_valid ("--help"));
}

static void
test_download_uses_literal_url (void)
{
    GError *error = NULL;
    gchar *dir = g_dir_make_tmp ("anatrans-download-test-XXXXXX", &error);
    g_assert_no_error (error);
    g_assert_nonnull (dir);

    gchar *tool = g_build_filename (dir, "yt-dlp-fake", NULL);
    gchar *url_dir = g_build_filename (dir, "videos", NULL);
    g_assert_cmpint (g_mkdir_with_parents (url_dir, 0755), ==, 0);
    write_fake_ytdlp (tool, url_dir);
    g_setenv ("ANATRANS_YTDLP_BIN", tool, TRUE);

    const char *url = "https://example.test/video?title=$(touch%20pwned)";
    gchar *path = download_video (url, url_dir, &error);
    g_assert_no_error (error);
    g_assert_nonnull (path);
    g_assert_true (g_file_test (path, G_FILE_TEST_IS_REGULAR));

    gchar *args_path = g_build_filename (url_dir, "args", NULL);
    gchar *args = NULL;
    g_assert_true (g_file_get_contents (args_path, &args, NULL, NULL));
    g_assert_nonnull (g_strstr_len (args, -1, url));
    gchar *pwned_path = g_build_filename (url_dir, "pwned", NULL);
    g_assert_false (g_file_test (pwned_path, G_FILE_TEST_EXISTS));

    g_free (args);
    g_free (path);
    g_unsetenv ("ANATRANS_YTDLP_BIN");
    g_remove (tool);
    g_remove (args_path);
    g_free (args_path);
    g_remove (pwned_path);
    g_free (pwned_path);
    gchar *video_path = g_build_filename (url_dir, "video.mp4", NULL);
    g_remove (video_path);
    g_free (video_path);
    g_rmdir (url_dir);
    g_rmdir (dir);
    g_free (tool);
    g_free (url_dir);
    g_free (dir);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/download/url-validation", test_url_validation);
    g_test_add_func ("/download/literal-url", test_download_uses_literal_url);
    return g_test_run ();
}
