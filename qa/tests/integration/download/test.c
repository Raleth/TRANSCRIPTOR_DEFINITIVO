#include "download.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <sys/stat.h>

static void
test_url_validation (void)
{
    g_assert_true (download_url_is_valid ("https://example.test/video"));
    g_assert_true (download_url_is_valid ("http://example.test/video"));
    g_assert_false (download_url_is_valid ("ftp://example.test/video"));
    g_assert_false (download_url_is_valid ("--help"));
    g_assert_false (download_url_is_valid ("https://"));
}

static void
test_download_uses_literal_url (void)
{
    GError *error = NULL;
    gchar *dir = g_dir_make_tmp ("anatrans-download-test-XXXXXX", &error);
    g_assert_no_error (error);
    g_assert_nonnull (dir);

    gchar *url_dir = g_build_filename (dir, "videos", NULL);
    g_assert_cmpint (g_mkdir_with_parents (url_dir, 0755), ==, 0);
    g_assert_nonnull (g_getenv ("ANATRANS_YTDLP_BIN"));

    const char *url = "https://example.test/video?title=$(touch%20pwned)";
    gchar *path = download_video (url, url_dir, &error);
    g_assert_no_error (error);
    g_assert_nonnull (path);
    g_assert_true (g_file_test (path, G_FILE_TEST_IS_REGULAR));

    gchar *args_path = g_build_filename (url_dir, "args", NULL);
    gchar *args = NULL;
    g_assert_true (g_file_get_contents (args_path, &args, NULL, NULL));
    g_assert_cmpstr (args, ==, url);
    gchar *pwned_path = g_build_filename (url_dir, "pwned", NULL);
    g_assert_false (g_file_test (pwned_path, G_FILE_TEST_EXISTS));

    g_free (args);
    g_free (path);
    g_remove (args_path);
    g_free (args_path);
    g_remove (pwned_path);
    g_free (pwned_path);
    gchar *video_path = g_build_filename (url_dir, "video.mp4", NULL);
    g_remove (video_path);
    g_free (video_path);
    g_rmdir (url_dir);
    g_rmdir (dir);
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
