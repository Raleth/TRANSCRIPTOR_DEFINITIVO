#include "desktop_platform.h"

gboolean
desktop_prepare (void)
{
    /* [PROYECTO] El port GTK de vcpkg solo incluye X11. Bajo Wayland usa
     * XWayland. La conexión con el servidor la verifica GTK. */
    const char *display = g_getenv ("DISPLAY");
    return display != NULL && *display != '\0' && g_setenv ("GDK_BACKEND", "x11", TRUE);
}
