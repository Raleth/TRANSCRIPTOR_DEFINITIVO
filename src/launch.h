#ifndef LAUNCH_H
#define LAUNCH_H

#include <glib.h>

/* Captura stdout para yt-dlp o stderr para FFmpeg. El llamador libera output
 * con g_free. TRUE incluye salidas no nulas (status, o 128 + señal).
 * FALSE deja output en NULL y status en -1 e informa G_SPAWN_ERROR. */
gboolean launch_tool (const char *const *argv, gboolean capture_stdout,
                      gchar **output, gint *status, GError **error);

#endif
