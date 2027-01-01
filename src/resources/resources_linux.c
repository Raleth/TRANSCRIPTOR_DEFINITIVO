/* [PROYECTO] Resolución independiente del directorio de trabajo. */
#include "resources_platform.h"

gchar *
resources_executable_path (void)
{
    return g_file_read_link ("/proc/self/exe", NULL);
}
