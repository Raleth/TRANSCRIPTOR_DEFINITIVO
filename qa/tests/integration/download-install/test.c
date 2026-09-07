/*
 * Tests de instalación gestionada del ejecutable standalone de yt-dlp:
 * instalación válida, checksum inválido y preservación del binario anterior.
 * Usa URLs file:// locales vía ANATRANS_YTDLP_URL / ANATRANS_YTDLP_SUMS_URL,
 * y XDG_DATA_HOME aislado: sin red y sin tocar la instalación del usuario.
 */

#include "download.h"

#include <gio/gio.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <sys/stat.h>

static gchar *g_xdg_data = NULL;   /* XDG_DATA_HOME aislado */
static gchar *g_fixture_dir = NULL;
static gchar *g_tool_path = NULL;  /* ruta del binario gestionado */

static gchar *
make_fixture (const char *content, const char *sums_name)
{
    gchar *bin = g_build_filename (g_fixture_dir, "yt-dlp_linux", NULL);
    g_assert_true (g_file_set_contents (bin, content, -1, NULL));

    GSubprocess *p = g_subprocess_new (G_SUBPROCESS_FLAGS_STDOUT_PIPE, NULL,
                                       "sha256sum", bin, NULL);
    g_assert_nonnull (p);
    gchar *stdout_buf = NULL;
    g_assert_true (g_subprocess_communicate_utf8 (p, NULL, NULL,
                                                  &stdout_buf, NULL, NULL));
    gchar *hash = g_strndup (stdout_buf, strcspn (stdout_buf, " \t\n"));

    gchar *sums = g_build_filename (g_fixture_dir, sums_name, NULL);
    gchar *sums_content = g_strdup_printf ("%s  yt-dlp_linux\n", hash);
    g_assert_true (g_file_set_contents (sums, sums_content, -1, NULL));

    g_free (hash);
    g_free (sums_content);
    g_free (sums);
    return bin;
}

static void
set_urls (const char *bin, const char *sums_name)
{
    gchar *sums = g_build_filename (g_fixture_dir, sums_name, NULL);
    gchar *bin_url = g_strdup_printf ("file://%s", bin);
    gchar *sums_url = g_strdup_printf ("file://%s", sums);
    g_setenv ("ANATRANS_YTDLP_URL", bin_url, TRUE);
    g_setenv ("ANATRANS_YTDLP_SUMS_URL", sums_url, TRUE);
    g_free (bin_url);
    g_free (sums_url);
    g_free (sums);
}

static void
reset_tool_dir (void)
{
    g_mkdir_with_parents (g_path_get_dirname (g_tool_path), 0755);
    g_remove (g_tool_path);
    gchar *part = g_strdup_printf ("%s.part", g_tool_path);
    gchar *sums = g_strdup_printf ("%s.part.sums", g_tool_path);
    g_remove (part);
    g_remove (sums);
    g_free (part);
    g_free (sums);
}

/* Tras una instalación correcta solo el binario existe: sin residuos. */
static void
assert_no_leftovers (void)
{
    gchar *part = g_strdup_printf ("%s.part", g_tool_path);
    gchar *sums = g_strdup_printf ("%s.part.sums", g_tool_path);
    g_assert_false (g_file_test (part, G_FILE_TEST_EXISTS));
    g_assert_false (g_file_test (sums, G_FILE_TEST_EXISTS));
    g_free (part);
    g_free (sums);
}

static void
assert_not_installed (void)
{
    g_assert_false (g_file_test (g_tool_path, G_FILE_TEST_EXISTS));
    assert_no_leftovers ();
}

static void
test_install_valid_checksum (void)
{
    GError *error = NULL;
    reset_tool_dir ();
    gchar *bin = make_fixture ("#!/bin/sh\nexit 0\n", "valid.sums");
    set_urls (bin, "valid.sums");

    gchar *tool = download_ensure_ytdlp (&error);
    g_assert_no_error (error);
    g_assert_nonnull (tool);
    g_assert_true (g_file_test (tool, G_FILE_TEST_IS_EXECUTABLE));
    g_assert_cmpstr (tool, ==, g_tool_path);
    assert_no_leftovers (); /* no quedó ni .part ni .sums residuales */

    g_unsetenv ("ANATRANS_YTDLP_URL");
    g_unsetenv ("ANATRANS_YTDLP_SUMS_URL");
    g_free (tool);
    g_free (bin);
}

static void
test_install_corrupt_checksum (void)
{
    /* contenido distinto al que resume el fichero de sums */
    reset_tool_dir ();
    gchar *bin = make_fixture ("contenido A\n", "corrupt.sums");
    gchar *other = g_build_filename (g_fixture_dir, "otro", NULL);
    g_assert_true (g_file_set_contents (other, "contenido B\n", -1, NULL));

    GSubprocess *p = g_subprocess_new (G_SUBPROCESS_FLAGS_STDOUT_PIPE, NULL,
                                       "sha256sum", other, NULL);
    gchar *stdout_buf = NULL;
    g_assert_true (g_subprocess_communicate_utf8 (p, NULL, NULL,
                                                  &stdout_buf, NULL, NULL));
    gchar *hash = g_strndup (stdout_buf, strcspn (stdout_buf, " \t\n"));
    gchar *sums = g_build_filename (g_fixture_dir, "corrupt.sums", NULL);
    gchar *content = g_strdup_printf ("%s  yt-dlp_linux\n", hash);
    g_assert_true (g_file_set_contents (sums, content, -1, NULL));
    set_urls (bin, "corrupt.sums");

    GError *error = NULL;
    gchar *tool = download_ensure_ytdlp (&error);
    g_assert_error (error, G_FILE_ERROR, G_FILE_ERROR_INVAL);
    g_assert_null (tool);
    g_error_free (error);
    assert_not_installed (); /* nada parcial queda instalado */

    g_free (hash);
    g_free (content);
    g_free (sums);
    g_free (other);
    g_free (bin);
}

static void
test_download_failure_installs_nothing (void)
{
    /* Si no hay binario y la descarga falla (URLs inaccesibles), el error es
     * limpio y no se instala nada parcial. Además, por diseño el binario
     * existente siempre se reutiliza: una descarga corrupta nunca puede
     * reemplazar una herramienta que ya funciona. */
    reset_tool_dir ();
    g_setenv ("ANATRANS_YTDLP_URL", "file:///no-existe/binario", TRUE);
    g_setenv ("ANATRANS_YTDLP_SUMS_URL", "file:///no-existe/sums", TRUE);

    GError *error = NULL;
    gchar *tool = download_ensure_ytdlp (&error);
    g_assert_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED);
    g_assert_null (tool);
    g_error_free (error);
    assert_not_installed ();
}

static void
test_existing_binary_reused_without_download (void)
{
    reset_tool_dir ();
    g_assert_true (g_file_set_contents (g_tool_path, "#!/bin/sh\nexit 0\n", -1, NULL));
    g_assert_cmpint (g_chmod (g_tool_path, 0755), ==, 0);

    /* URLs imposibles: si intentara descargar, fallaría */
    g_setenv ("ANATRANS_YTDLP_URL", "file:///no-existe/binario", TRUE);
    g_setenv ("ANATRANS_YTDLP_SUMS_URL", "file:///no-existe/sums", TRUE);

    GError *error = NULL;
    gchar *tool = download_ensure_ytdlp (&error);
    g_assert_no_error (error);
    g_assert_nonnull (tool);
    g_assert_cmpstr (tool, ==, g_tool_path);

    g_free (tool);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);

    GError *error = NULL;
    g_xdg_data = g_dir_make_tmp ("anatrans-install-test-XXXXXX", &error);
    g_assert_no_error (error);
    g_setenv ("XDG_DATA_HOME", g_xdg_data, TRUE);

    g_fixture_dir = g_dir_make_tmp ("anatrans-install-fixture-XXXXXX", &error);
    g_assert_no_error (error);

    g_tool_path = g_build_filename (g_get_user_data_dir (), "anatrans",
                                    "tools", "yt-dlp", NULL);

    g_test_add_func ("/download-install/valid-checksum",
                     test_install_valid_checksum);
    g_test_add_func ("/download-install/corrupt-checksum",
                     test_install_corrupt_checksum);
    g_test_add_func ("/download-install/download-failure-installs-nothing",
                     test_download_failure_installs_nothing);
    g_test_add_func ("/download-install/reuses-existing-binary",
                     test_existing_binary_reused_without_download);

    int status = g_test_run ();

    g_unsetenv ("ANATRANS_YTDLP_URL");
    g_unsetenv ("ANATRANS_YTDLP_SUMS_URL");
    g_unsetenv ("XDG_DATA_HOME");
    g_free (g_tool_path);
    g_free (g_fixture_dir);
    g_free (g_xdg_data);
    return status;
}
