/* [PROYECTO] Un directorio de trabajo por lote. La antigüedad por sí
 * sola no demuestra que el proceso que lo creó haya terminado. */
#include "cleanup.h"
#include "cleanup/cleanup_platform.h"

#include <glib/gstdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define TEMP_PREFIX "anatrans-XXXXXX"
#define OWNER_FILE ".anatrans-owner"
#define CLEANUP_DOCUMENT "transcripcion.tmp"
#define STALE_AGE_SECS 3600

static gchar *g_wav_dir;
static gchar *g_document;
static gchar *g_current_wav;
static gchar *g_marker;
static CleanupLock *g_lock;
static gboolean exit_registered;

/* El llamador conserva el bloqueo hasta terminar el barrido. Nunca entrar
 * en subdirectorios ni tocar archivos ajenos a la conversión y al documento temporal. */
static void
remove_batch_files (const char *dir)
{
    GDir *d = g_dir_open (dir, 0, NULL);
    if (d == NULL)
        return;

    const char *name;
    while ((name = g_dir_read_name (d)) != NULL) {
        if (!g_str_has_suffix (name, "_audio.wav") && strcmp (name, CLEANUP_DOCUMENT) != 0)
            continue;
        gchar *path = g_build_filename (dir, name, NULL);
        if (!g_file_test (path, G_FILE_TEST_IS_SYMLINK) &&
            g_file_test (path, G_FILE_TEST_IS_REGULAR))
            g_remove (path);
        g_free (path);
    }
    g_dir_close (d);
}

static void
release_dir (const char *dir, const char *marker, CleanupLock *lock)
{
    remove_batch_files (dir);
    cleanup_unlock (lock);
    g_remove (marker);
    g_rmdir (dir);
}

static void
sweep_stale_dirs (void)
{
    const char *tmp = g_get_tmp_dir ();
    GDir *d = g_dir_open (tmp, 0, NULL);
    if (d == NULL)
        return;

    time_t now = time (NULL);
    const char *name;
    while ((name = g_dir_read_name (d)) != NULL) {
        if (!g_str_has_prefix (name, "anatrans-") || strlen (name) != strlen (TEMP_PREFIX))
            continue;

        gchar *path = g_build_filename (tmp, name, NULL);
        GStatBuf st;
        if (g_strcmp0 (path, g_wav_dir) != 0 &&
            !g_file_test (path, G_FILE_TEST_IS_SYMLINK) &&
            g_file_test (path, G_FILE_TEST_IS_DIR) && g_stat (path, &st) == 0 &&
            difftime (now, st.st_mtime) > STALE_AGE_SECS) {
            gchar *marker = g_build_filename (path, OWNER_FILE, NULL);
            CleanupLock *lock = cleanup_try_lock (marker, FALSE);
            if (lock != NULL)
                release_dir (path, marker, lock);
            g_free (marker);
        }
        g_free (path);
    }
    g_dir_close (d);
}

gboolean
cleanup_begin (void)
{
    if (g_wav_dir != NULL)
        return TRUE;
    if (!exit_registered) {
        if (atexit (cleanup_finish) != 0)
            return FALSE;
        exit_registered = TRUE;
    }

    GError *err = NULL;
    gchar *dir = g_dir_make_tmp (TEMP_PREFIX, &err);
    if (dir == NULL) {
        g_warning ("No se pudo crear la carpeta temporal: %s", err->message);
        g_error_free (err);
        return FALSE;
    }
    gchar *marker = g_build_filename (dir, OWNER_FILE, NULL);
    gchar *document = g_build_filename (dir, CLEANUP_DOCUMENT, NULL);
    CleanupLock *lock = cleanup_try_lock (marker, TRUE);
    if (lock == NULL || !cleanup_watch (lock, dir, marker, document)) {
        if (lock != NULL) {
            cleanup_unlock (lock);
            g_remove (marker);
        }
        g_rmdir (dir);
        g_free (document);
        g_free (marker);
        g_free (dir);
        return FALSE;
    }

    g_wav_dir = dir;
    g_document = document;
    g_marker = marker;
    g_lock = lock;
    sweep_stale_dirs ();
    return TRUE;
}

const char *
cleanup_get_wav_dir (void)
{
    return g_wav_dir;
}

const char *
cleanup_get_document_path (void)
{
    return g_document;
}

void
cleanup_set_current_wav (const char *path)
{
    if (g_wav_dir == NULL)
        return;
    gchar *copy = g_strdup (path);
    cleanup_watch_file (copy);
    g_free (g_current_wav);
    g_current_wav = copy;
}

void
cleanup_clear_current_wav (void)
{
    cleanup_set_current_wav (NULL);
}

void
cleanup_finish (void)
{
    if (g_wav_dir == NULL)
        return;
    cleanup_unwatch ();
    if (g_current_wav != NULL && *g_current_wav != '\0')
        g_remove (g_current_wav);
    release_dir (g_wav_dir, g_marker, g_lock);
    g_lock = NULL;
    g_clear_pointer (&g_current_wav, g_free);
    g_clear_pointer (&g_marker, g_free);
    g_clear_pointer (&g_document, g_free);
    g_clear_pointer (&g_wav_dir, g_free);
}
