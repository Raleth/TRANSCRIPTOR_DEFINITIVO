/* [PROYECTO] Sustituto de yt-dlp para probar argv sin intérprete de comandos. */
#include "app/arguments_platform.h"
#include <stdio.h>
#include <string.h>

int
main (int argc, char **argv)
{
    argv = app_arguments (argv);
    argc = (int) g_strv_length (argv);
    const char *output = NULL;
    for (int i = 1; i + 1 < argc; i++) {
        if (strcmp (argv[i], "-o") == 0)
            output = argv[i + 1];
    }
    if (output == NULL || argc < 3 || strcmp (argv[argc - 2], "--") != 0) {
        g_strfreev (argv);
        return 1;
    }

    gchar *dir = g_path_get_dirname (output);
    gchar *video = g_build_filename (dir, "video.mp4", NULL);
    gchar *args = g_build_filename (dir, "args", NULL);
    gboolean ok = g_file_set_contents (args, argv[argc - 1], -1, NULL) &&
                  g_file_set_contents (video, "fake", -1, NULL);
    if (ok)
        ok = printf ("%s\n", video) >= 0 && fflush (stdout) == 0;
    g_free (args);
    g_free (video);
    g_free (dir);
    g_strfreev (argv);
    return ok ? 0 : 1;
}
