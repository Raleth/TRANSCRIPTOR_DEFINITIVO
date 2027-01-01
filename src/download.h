#ifndef DOWNLOAD_H
#define DOWNLOAD_H

#include <glib.h>

G_BEGIN_DECLS

/*
 * Descarga y gestión del ejecutable standalone de yt-dlp y de videos remotos.
 * Este módulo no depende de GTK ni del pipeline de transcripción.
 */

/* Comprueba que la URL tenga esquema HTTP o HTTPS y servidor. */
gboolean download_url_is_valid (const char *url);

/* Directorio de videos por defecto o configurado por el llamador. */
gchar *download_default_dir (void);

/* Ruta del ejecutable gestionado, sin iniciar descargas. */
gchar *download_managed_tool_path (void);

/* Asegura el ejecutable gestionado y devuelve una ruta recién asignada. */
gchar *download_ensure_ytdlp (GError **error);

/* Asegura el modelo VAD (Silero) y devuelve una ruta recién asignada. */
gchar *download_ensure_vad_model (GError **error);

/* Descarga una URL pública y devuelve la ruta final creada por yt-dlp. */
gchar *download_video (const char *url, const char *output_dir,
                       GError **error);

G_END_DECLS

#endif /* DOWNLOAD_H */
