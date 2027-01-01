#ifndef ANA_DESKTOP_PLATFORM_H
#define ANA_DESKTOP_PLATFORM_H

#include <glib.h>

/* [PROYECTO] Comprobar y preparar el entorno de una ventana antes de GTK
 * y de crear hilos. FALSE si la sesión no dispone de escritorio. No abre
 * ventanas, no transfiere recursos y no se necesita para la CLI. */
gboolean desktop_prepare (void);

#endif
