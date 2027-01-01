/* [PROYECTO] La ruta del módulo puede contener caracteres ajenos al locale. */
#include "resources_platform.h"

#include <windows.h>

gchar *
resources_executable_path (void)
{
    wchar_t module[32768];
    DWORD len = GetModuleFileNameW (NULL, module, G_N_ELEMENTS (module));
    if (len == 0 || len >= G_N_ELEMENTS (module))
        return NULL;
    return g_utf16_to_utf8 ((const gunichar2 *) module, len, NULL, NULL, NULL);
}
