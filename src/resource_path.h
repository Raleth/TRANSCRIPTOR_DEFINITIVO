#ifndef RESOURCE_PATH_H
#define RESOURCE_PATH_H

#include <glib.h>

#ifdef ANATRANS_INSTALL_DATA_FROM_BIN

#ifdef G_OS_WIN32
#include <windows.h>
#endif

/* [PROYECTO] Busca los recursos junto a la build o bajo el prefijo instalado. */
static inline gchar *
resource_path (const char *name)
{
#ifdef G_OS_WIN32
    wchar_t module[32768];
    DWORD len = GetModuleFileNameW (NULL, module, G_N_ELEMENTS (module));
    gchar *executable = (len > 0 && len < G_N_ELEMENTS (module))
        ? g_utf16_to_utf8 ((const gunichar2 *) module, len, NULL, NULL, NULL)
        : NULL;
#else
    gchar *executable = g_file_read_link ("/proc/self/exe", NULL);
#endif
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
#endif

#endif
