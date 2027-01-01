/* [PROYECTO] Mismo diseño de recursos en compilación e instalación. */
#include "resource_path.h"
#include "resources/resources_platform.h"

gchar *
resource_path (const char *name)
{
    gchar *executable = resources_executable_path ();
    if (executable == NULL)
        return NULL;

    gchar *bin_dir = g_path_get_dirname (executable);
    gchar *path = g_build_filename (bin_dir, "share", "transcriptor", name, NULL);
    if (!g_file_test (path, G_FILE_TEST_EXISTS)) {
        g_free (path);
        path = g_build_filename (bin_dir, ANATRANS_INSTALL_DATA_FROM_BIN, name, NULL);
    }

    g_free (bin_dir);
    g_free (executable);
    return path;
}
