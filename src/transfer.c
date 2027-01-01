/* [PROYECTO] Validación, almacenamiento temporal y publicación. */
#include "transfer.h"
#include "transfer/transfer_platform.h"

#include <gio/gio.h>
#include <glib/gstdio.h>
#include <errno.h>
#include <stdio.h>

gboolean
transfer_fetch (const char *url, const char *path, GError **error)
{
    if (g_str_has_prefix (url, "file://")) {
        GFile *source = g_file_new_for_uri (url);
        GFile *destination = g_file_new_for_path (path);
        gboolean ok = g_file_copy (source, destination, G_FILE_COPY_OVERWRITE,
                                   NULL, NULL, NULL, NULL);
        g_object_unref (destination);
        g_object_unref (source);
        if (!ok)
            g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                         "No se pudo copiar %s", url);
        return ok;
    }
    if (!g_str_has_prefix (url, "https://") && !g_str_has_prefix (url, "http://")) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "Esquema de descarga no válido");
        return FALSE;
    }
    return transfer_http (url, path, error);
}

gboolean
transfer_verify (const char *path, const char *expected, GError **error)
{
    FILE *file = g_fopen (path, "rb");
    if (file == NULL) {
        g_set_error (error, G_FILE_ERROR, g_file_error_from_errno (errno),
                     "No se pudo leer %s", path);
        return FALSE;
    }
    GChecksum *checksum = g_checksum_new (G_CHECKSUM_SHA256);
    guint8 block[65536];
    size_t count;
    while ((count = fread (block, 1, sizeof block, file)) > 0)
        g_checksum_update (checksum, block, count);
    gboolean ok = !ferror (file) &&
                  g_ascii_strcasecmp (g_checksum_get_string (checksum), expected) == 0;
    fclose (file);
    g_checksum_free (checksum);
    if (!ok)
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                     "SHA-256 inválido o lectura incompleta: %s", path);
    return ok;
}

gchar *
transfer_temporary (const char *path, GError **error)
{
    gchar *tmp = g_strconcat (path, ".part.XXXXXX", NULL);
    int fd = g_mkstemp (tmp);
    if (fd < 0) {
        g_set_error (error, G_FILE_ERROR, g_file_error_from_errno (errno),
                     "No se pudo crear %s: %s", tmp, g_strerror (errno));
        g_free (tmp);
        return NULL;
    }
    if (!g_close (fd, error)) {
        g_remove (tmp);
        g_free (tmp);
        return NULL;
    }
    return tmp;
}

gboolean
transfer_install (const char *tmp, const char *target, GError **error)
{
    if (g_rename (tmp, target) == 0)
        return TRUE;
    g_set_error (error, G_FILE_ERROR, g_file_error_from_errno (errno),
                 "No se pudo instalar %s: %s", target, g_strerror (errno));
    return FALSE;
}
