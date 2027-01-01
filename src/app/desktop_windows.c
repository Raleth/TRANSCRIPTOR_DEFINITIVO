#include "desktop_platform.h"

#include <windows.h>

gboolean
desktop_prepare (void)
{
    /* [PROYECTO] En la estación de servicio de OpenSSH no hay escritorio
     * interactivo. GTK intenta consultar el método de entrada incluso si
     * Windows no pudo inicializarlo. La estación pertenece al proceso. */
    HWINSTA station = GetProcessWindowStation ();
    USEROBJECTFLAGS flags;
    return station != NULL &&
           GetUserObjectInformationW (station, UOI_FLAGS, &flags, sizeof flags, NULL) &&
           (flags.dwFlags & WSF_VISIBLE) != 0;
}
