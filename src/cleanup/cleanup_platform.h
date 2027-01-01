#ifndef ANA_CLEANUP_PLATFORM_H
#define ANA_CLEANUP_PLATFORM_H

#include <glib.h>

/* [PROYECTO] Bloqueo exclusivo sin espera sobre el marcador del lote.
 * create exige un archivo nuevo. Sin create jamás se crea un marcador.
 * NULL si está ocupado, no existe o no es seguro abrirlo. No se hereda
 * al lanzar herramientas. Liberar una vez con cleanup_unlock. */
typedef struct CleanupLock CleanupLock;

CleanupLock *cleanup_try_lock (const char *marker, gboolean create);
void cleanup_unlock (CleanupLock *lock);

/* Un único lote por proceso. Rutas prestadas, en codificación GLib.
 * Se instalan todos los manejadores o ninguno. El llamador mantiene el
 * bloqueo y las rutas hasta cleanup_unwatch, y el WAV hasta la siguiente
 * actualización. NULL desactiva la limpieza del WAV. Solo el hilo del lote
 * actualiza estas rutas y restaura los manejadores previos. */
gboolean cleanup_watch (CleanupLock *lock, const char *dir,
                        const char *marker, const char *document);
void cleanup_watch_file (const char *wav);
void cleanup_unwatch (void);

#endif
