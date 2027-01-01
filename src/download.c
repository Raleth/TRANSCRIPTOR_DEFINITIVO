/* ============================================================================
 * download.c — gestión de yt-dlp standalone y descarga de videos públicos.
 *
 * [PROYECTO]    Ana-Trans: resuelve URL -> ruta local para el pipeline.
 * [DEPENDENCIA] yt-dlp standalone oficial, GLib y transfer.c.
 * ========================================================================== */

#include "download.h"

#include "config.h"
#include "launch.h"
#include "models.h"
#include "transfer.h"

#include <errno.h>
#include <glib/gstdio.h>
#include <stdio.h>
#include <string.h>

/* CMake define YTDLP_ASSET, YTDLP_TOOL_NAME y ANA_TOOL_MODE. */
/* URLs por defecto del canal estable; pueden sobreescribirse con
 * ANATRANS_YTDLP_URL y ANATRANS_YTDLP_SUMS_URL (útil en pruebas con file://). */
#define YTDLP_DOWNLOAD_URL "https://github.com/yt-dlp/yt-dlp/releases/latest/download/" YTDLP_ASSET
#define YTDLP_SUMS_URL "https://github.com/yt-dlp/yt-dlp/releases/latest/download/SHA2-256SUMS"

/* Modelo VAD (Silero) para separar voz de silencios: evita que whisper
 * alucine o se pierda en pausas largas. Solo 885 KB. */
#define VAD_MODEL_NAME "silero-v5.1.2-ggml.bin"
#define VAD_MODEL_URL "https://huggingface.co/ggml-org/whisper-vad/resolve/main/ggml-silero-v5.1.2.bin"
#define VAD_MODEL_SIZE 885098
#define VAD_MODEL_SHA256 "29940d98d42b91fbd05ce489f3ecf7c72f0a42f027e4875919a28fb4c04ea2cf"

/* Indicadores por consola: la salida de yt-dlp (progreso, velocidad, ETA y
 * errores) se hereda del proceso, así que se ve en vivo tanto en CLI como
 * cuando la GUI se lanza desde una terminal. */

static gchar *
run_downloader (const char *const *argv, GError **error)
{
    gchar *stdout_buf = NULL;
    gint exit_status = 0;

    /* stderr NO se captura (NULL = heredar): el progreso de yt-dlp
     * aparece en vivo en la consola del usuario. */
    gboolean ok = launch_tool (argv, TRUE, &stdout_buf, &exit_status, error);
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

gchar *
download_managed_tool_path (void)
{
    return g_build_filename (config_get_data_dir (), "tools",
                             YTDLP_TOOL_NAME, NULL);
}

static const char *
env_or (const char *name, const char *fallback)
{
    const char *value = g_getenv (name);
    return (value != NULL && *value != '\0') ? value : fallback;
}

static gboolean
verify_sha256 (const char *path, const char *sums_path, const char *asset,
               GError **error)
{
    gchar *sums = NULL;
    gsize length = 0;
    if (!g_file_get_contents (sums_path, &sums, &length, error))
        return FALSE;

    gchar **lines = g_strsplit (sums, "\n", -1);
    gchar *expected = NULL;
    for (guint i = 0; lines[i] != NULL; i++) {
        gchar *line = g_strstrip (lines[i]);
        gsize hash_len = strcspn (line, " \t");
        const char *name = line + hash_len;
        name += strspn (name, " \t");
        if (*name == '*')
            name++;
        if (hash_len != 64 || strcmp (name, asset) != 0)
            continue;
        expected = g_strndup (line, hash_len);
        break;
    }
    g_strfreev (lines);
    g_free (sums);

    if (expected == NULL) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                     "SHA2-256SUMS no contiene %s", asset);
        return FALSE;
    }

    gboolean ok = transfer_verify (path, expected, error);
    g_free (expected);
    return ok;
}

gboolean
download_url_is_valid (const char *url)
{
    if (url == NULL || (!g_str_has_prefix (url, "http://") && !g_str_has_prefix (url, "https://")))
        return FALSE;
    GUri *uri = g_uri_parse (url, G_URI_FLAGS_ENCODED, NULL);
    if (uri == NULL)
        return FALSE;
    const char *host = g_uri_get_host (uri);
    gboolean valid = host != NULL && *host != '\0';
    g_uri_unref (uri);
    return valid;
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

    gchar *tool = download_managed_tool_path ();
    if (g_file_test (tool, G_FILE_TEST_IS_REGULAR) &&
        g_file_test (tool, G_FILE_TEST_IS_EXECUTABLE))
        return tool;

    gchar *dir = g_path_get_dirname (tool);
    if (g_mkdir_with_parents (dir, 0755) != 0) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                     "No se pudo crear la carpeta de yt-dlp: %s", dir);
        g_free (dir);
        g_free (tool);
        return NULL;
    }

    gchar *tmp = transfer_temporary (tool, error);
    if (tmp == NULL) {
        g_free (dir);
        g_free (tool);
        return NULL;
    }
    gchar *sums = g_strconcat (tmp, ".sums", NULL);
    g_print ("[anatrans] yt-dlp no está instalado; descargando ejecutable standalone…\n");
    gboolean ok = transfer_fetch (env_or ("ANATRANS_YTDLP_URL", YTDLP_DOWNLOAD_URL), tmp, error) &&
                  transfer_fetch (env_or ("ANATRANS_YTDLP_SUMS_URL", YTDLP_SUMS_URL), sums, error) &&
                  verify_sha256 (tmp, sums, YTDLP_ASSET, error);
    if (ok && g_chmod (tmp, ANA_TOOL_MODE) != 0) {
        g_set_error (error, G_FILE_ERROR, g_file_error_from_errno (errno),
                     "No se pudo preparar los permisos de yt-dlp: %s", g_strerror (errno));
        ok = FALSE;
    }
    if (ok)
        ok = transfer_install (tmp, tool, error);
    if (!ok)
        g_remove (tmp);
    g_remove (sums);
    g_free (tmp);
    g_free (sums);
    g_free (dir);
    if (ok) {
        g_print ("[anatrans] yt-dlp instalado correctamente: %s\n", tool);
        return tool;
    }
    g_free (tool);
    return NULL;
}

gchar *
download_ensure_vad_model (GError **error)
{
    gchar *model = g_build_filename (models_get_dir (), VAD_MODEL_NAME, NULL);
    GStatBuf info;
    if (g_file_test (model, G_FILE_TEST_IS_REGULAR) &&
        g_stat (model, &info) == 0 && info.st_size == VAD_MODEL_SIZE)
        return model;

    gchar *tmp = transfer_temporary (model, error);
    if (tmp != NULL) {
        g_print ("[anatrans] Descargando el modelo VAD (Silero)…\n");
        gboolean ok = transfer_fetch (env_or ("ANATRANS_VAD_URL", VAD_MODEL_URL), tmp, error) &&
                      transfer_verify (tmp, VAD_MODEL_SHA256, error) &&
                      transfer_install (tmp, model, error);
        if (!ok)
            g_remove (tmp);
        g_free (tmp);
        if (ok)
            return model;
    }
    g_free (model);
    return NULL;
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

    /* yt-dlp interpreta los porcentajes como campos de la plantilla. */
    gchar **parts = g_strsplit (output_dir, "%", -1);
    gchar *escaped_dir = g_strjoinv ("%%", parts);
    g_strfreev (parts);
    gchar *template = g_build_filename (escaped_dir,
                                         "%(title).180B [%(id)s].%(ext)s", NULL);
    const char *ffmpeg = config_get_ffmpeg_bin ();
    gchar *ffmpeg_path = g_find_program_in_path (ffmpeg);
    const char *argv[] = {
        tool, "--ignore-config", "--no-playlist", "--no-overwrites", "--newline",
        "--progress", "--encoding", "utf-8",
        "--ffmpeg-location", ffmpeg_path != NULL ? ffmpeg_path : ffmpeg,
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
    g_free (ffmpeg_path);
    g_free (escaped_dir);
    g_free (template);
    g_free (tool);
    return path;
}
