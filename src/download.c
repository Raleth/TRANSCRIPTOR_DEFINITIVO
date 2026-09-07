/* ============================================================================
 * download.c — gestión de yt-dlp standalone y descarga de videos públicos.
 *
 * [PROYECTO]    Ana-Trans: resuelve URL -> ruta local para el pipeline.
 * [DEPENDENCIA] yt-dlp standalone oficial, GLib, curl o wget.
 * ========================================================================== */

#include "download.h"

#include "config.h"

#include <errno.h>
#include <glib/gstdio.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define YTDLP_ASSET "yt-dlp_linux"
/* URLs por defecto del canal estable; pueden sobreescribirse con
 * ANATRANS_YTDLP_URL y ANATRANS_YTDLP_SUMS_URL (útil en pruebas con file://). */
#define YTDLP_DOWNLOAD_URL "https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp_linux"
#define YTDLP_SUMS_URL "https://github.com/yt-dlp/yt-dlp/releases/latest/download/SHA2-256SUMS"
#define YTDLP_TOOL_NAME "yt-dlp"

/* Modelo VAD (Silero) para separar voz de silencios: evita que whisper
 * alucine o se pierda en pausas largas. Solo 885 KB. */
#define VAD_MODEL_NAME "silero-v5.1.2-ggml.bin"
#define VAD_MODEL_URL "https://huggingface.co/ggml-org/whisper-vad/resolve/main/ggml-silero-v5.1.2.bin"
#define VAD_MODEL_SHA256 "29940d98d42b91fbd05ce489f3ecf7c72f0a42f027e4875919a28fb4c04ea2cf"

/* Indicadores por consola: la salida de yt-dlp (progreso, velocidad, ETA y
 * errores) se hereda del proceso, así que se ve en vivo tanto en CLI como
 * cuando la GUI se lanza desde una terminal. */

static gchar *
run_capture (const char *const *argv, int *status, GError **error)
{
    gchar *stdout_buf = NULL;
    gchar *stderr_buf = NULL;
    gboolean ok = g_spawn_sync (NULL, (gchar **) argv, NULL,
                                G_SPAWN_SEARCH_PATH,
                                NULL, NULL, &stdout_buf, &stderr_buf,
                                status, error);
    if (!ok) {
        g_free (stdout_buf);
        g_free (stderr_buf);
        return NULL;
    }
    if (*status != 0) {
        gchar *detail = stderr_buf != NULL ? g_strstrip (stderr_buf) : NULL;
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                     "Falló %s%s%s", argv[0],
                     detail != NULL && *detail != '\0' ? ": " : "",
                     detail != NULL ? detail : "");
        g_free (stdout_buf);
        g_free (stderr_buf);
        return NULL;
    }
    g_free (stderr_buf);
    return stdout_buf;
}

static gchar *
run_downloader (const char *const *argv, GError **error)
{
    gchar *stdout_buf = NULL;
    gint exit_status = 0;

    /* stderr NO se captura (NULL = heredar): el progreso de yt-dlp
     * aparece en vivo en la consola del usuario. */
    gboolean ok = g_spawn_sync (NULL, (gchar **) argv, NULL,
                                G_SPAWN_SEARCH_PATH,
                                NULL, NULL, &stdout_buf, NULL,
                                &exit_status, error);
    if (!ok) {
        g_free (stdout_buf);
        return NULL;
    }
    if (exit_status != 0) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                     "yt-dlp terminó con error (código %d); revisa el detalle en la consola",
                     exit_status);
        g_free (stdout_buf);
        return NULL;
    }

    /* La ruta final llega por --print after_move:filepath; tomar la última
     * línea no vacía por robustez ante cualquier línea adicional. */
    gchar **lines = g_strsplit (stdout_buf, "\n", -1);
    gchar *path = NULL;
    for (gint i = (gint) g_strv_length (lines) - 1; i >= 0; i--) {
        gchar *candidate = g_strstrip (lines[i]);
        if (*candidate != '\0') {
            path = g_strdup (candidate);
            break;
        }
    }
    g_strfreev (lines);
    g_free (stdout_buf);

    if (path == NULL)
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                     "yt-dlp no informó la ruta descargada");
    return path;
}

static gchar *
managed_tool_path (void)
{
    return g_build_filename (g_get_user_data_dir (), "anatrans", "tools",
                             YTDLP_TOOL_NAME, NULL);
}

static const char *
env_or (const char *name, const char *fallback)
{
    const char *value = g_getenv (name);
    return (value != NULL && *value != '\0') ? value : fallback;
}

static gboolean
run_success (const char *const *argv, GError **error)
{
    gchar *output = NULL;
    int status = 0;
    output = run_capture (argv, &status, error);
    g_free (output);
    return output != NULL || status == 0;
}

static gboolean
fetch_file (const char *url, const char *target, GError **error)
{
    const char *curl_argv[] = { "curl", "-fsSL", "-o", target, "--", url, NULL };
    if (run_success (curl_argv, error))
        return TRUE;

    g_clear_error (error);
    const char *wget_argv[] = { "wget", "-q", "-O", target, "--", url, NULL };
    return run_success (wget_argv, error);
}

static gboolean
verify_sha256 (const char *path, const char *sums_path, const char *asset,
               GError **error)
{
    gchar *sums = NULL;
    gsize length = 0;
    if (!g_file_get_contents (sums_path, &sums, &length, error))
        return FALSE;

    const char *base = asset;
    gchar **lines = g_strsplit (sums, "\n", -1);
    gchar *expected = NULL;
    for (guint i = 0; lines[i] != NULL; i++) {
        gchar *line = g_strstrip (lines[i]);
        if (!g_str_has_suffix (line, base))
            continue;
        gsize hash_len = strcspn (line, " \t");
        if (hash_len > 0)
            expected = g_strndup (line, hash_len);
        break;
    }
    g_strfreev (lines);
    g_free (sums);

    if (expected == NULL) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                     "SHA2-256SUMS no contiene %s", base);
        return FALSE;
    }

    const char *argv[] = { "sha256sum", path, NULL };
    int status = 0;
    gchar *actual_line = run_capture (argv, &status, error);
    if (actual_line == NULL) {
        g_free (expected);
        g_free (base);
        return FALSE;
    }
    gchar *actual = g_strndup (actual_line, strcspn (actual_line, " \t\n"));
    gboolean ok = g_ascii_strcasecmp (expected, actual) == 0;
    if (!ok)
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                     "Checksum SHA-256 inválido para %s", base);
    g_free (actual_line);
    g_free (actual);
    g_free (expected);
    return ok;
}

gboolean
download_url_is_valid (const char *url)
{
    return url != NULL &&
           (g_str_has_prefix (url, "http://") ||
            g_str_has_prefix (url, "https://"));
}

gchar *
download_default_dir (void)
{
    const char *configured = config_get_download_dir ();
    return g_strdup (configured);
}

gchar *
download_ensure_ytdlp (GError **error)
{
    const char *override = g_getenv ("ANATRANS_YTDLP_BIN");
    if (override != NULL && *override != '\0')
        return g_strdup (override);

    gchar *tool = managed_tool_path ();
    if (g_file_test (tool, G_FILE_TEST_IS_EXECUTABLE))
        return tool;

    gchar *dir = g_path_get_dirname (tool);
    if (g_mkdir_with_parents (dir, 0755) != 0) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                     "No se pudo crear la carpeta de yt-dlp: %s", dir);
        g_free (dir);
        g_free (tool);
        return NULL;
    }

    gchar *tmp = g_strdup_printf ("%s.part", tool);
    gchar *sums = g_strdup_printf ("%s.sums", tmp);
    g_print ("[anatrans] yt-dlp no está instalado; descargando ejecutable standalone…\n");
    if (!fetch_file (env_or ("ANATRANS_YTDLP_URL", YTDLP_DOWNLOAD_URL), tmp, error) ||
        !fetch_file (env_or ("ANATRANS_YTDLP_SUMS_URL", YTDLP_SUMS_URL), sums, error) ||
        !verify_sha256 (tmp, sums, YTDLP_ASSET, error)) {
        g_remove (tmp);
        g_remove (sums);
        g_free (tmp);
        g_free (sums);
        g_free (dir);
        g_free (tool);
        return NULL;
    }

    if (chmod (tmp, 0755) != 0 || g_rename (tmp, tool) != 0) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                     "No se pudo instalar yt-dlp: %s", g_strerror (errno));
        g_remove (tmp);
        g_remove (sums);
        g_free (tmp);
        g_free (sums);
        g_free (dir);
        g_free (tool);
        return NULL;
    }
    g_remove (sums);
    g_free (tmp);
    g_free (sums);
    g_free (dir);
    g_print ("[anatrans] yt-dlp instalado correctamente: %s\n", tool);
    return tool;
}

gchar *
download_ensure_vad_model (GError **error)
{
    gchar *dir = g_build_filename (g_get_user_data_dir (), "anatrans",
                                   "models", NULL);
    gchar *model = g_build_filename (dir, VAD_MODEL_NAME, NULL);

    if (g_file_test (model, G_FILE_TEST_IS_REGULAR)) {
        g_free (dir);
        return model;
    }

    g_mkdir_with_parents (dir, 0755);
    gchar *tmp = g_strdup_printf ("%s.part", model);
    g_print ("[anatrans] descargando modelo VAD (Silero, %s) para manejar silencios…\n",
             "885 KB");
    if (!fetch_file (env_or ("ANATRANS_VAD_URL", VAD_MODEL_URL), tmp, error)) {
        g_remove (tmp);
        g_free (tmp);
        g_free (model);
        g_free (dir);
        return NULL;
    }

    /* Verificación contra el SHA-256 fijado del modelo oficial. */
    const char *argv[] = { "sha256sum", tmp, NULL };
    int status = 0;
    gchar *actual_line = run_capture (argv, &status, error);
    if (actual_line == NULL) {
        g_remove (tmp);
        g_free (actual_line);
        g_free (tmp);
        g_free (model);
        g_free (dir);
        return NULL;
    }
    gchar *actual = g_strndup (actual_line, strcspn (actual_line, " \t\n"));
    gboolean ok = g_ascii_strcasecmp (VAD_MODEL_SHA256, actual) == 0;
    g_free (actual_line);
    g_free (actual);
    if (!ok) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                     "Checksum SHA-256 inválido para el modelo VAD");
        g_remove (tmp);
        g_free (tmp);
        g_free (model);
        g_free (dir);
        return NULL;
    }

    if (g_rename (tmp, model) != 0) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                     "No se pudo instalar el modelo VAD: %s", g_strerror (errno));
        g_remove (tmp);
        g_free (tmp);
        g_free (model);
        g_free (dir);
        return NULL;
    }
    g_free (tmp);
    g_free (dir);
    g_print ("[anatrans] modelo VAD instalado: %s\n", model);
    return model;
}

gchar *
download_video (const char *url, const char *output_dir, GError **error)
{
    if (!download_url_is_valid (url)) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                     "Solo se aceptan URLs HTTP o HTTPS");
        return NULL;
    }
    if (output_dir == NULL || *output_dir == '\0') {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                     "No se indicó la carpeta de descarga");
        return NULL;
    }
    if (g_mkdir_with_parents (output_dir, 0755) != 0) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                     "No se pudo crear la carpeta de descarga: %s", output_dir);
        return NULL;
    }

    gchar *tool = download_ensure_ytdlp (error);
    if (tool == NULL)
        return NULL;

    gchar *template = g_build_filename (output_dir,
                                         "%(title).180B [%(id)s].%(ext)s", NULL);
    const char *argv[] = {
        tool, "--no-playlist", "--no-overwrites", "--newline",
        "--progress",
        "--print", "after_move:filepath",
        "-f", "bestvideo[ext=mp4]+bestaudio[ext=m4a]/best[ext=mp4]/best",
        "--merge-output-format", "mp4", "-o", template, "--", url, NULL,
    };
    g_print ("[anatrans] yt-dlp: iniciando descarga de %s\n", url);
    gchar *path = run_downloader (argv, error);
    if (path != NULL && !g_file_test (path, G_FILE_TEST_IS_REGULAR)) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_NOENT,
                     "yt-dlp informó un archivo inexistente: %s", path);
        g_free (path);
        path = NULL;
    }
    g_free (template);
    g_free (tool);
    return path;
}
