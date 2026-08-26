#ifndef BACKEND_H
#define BACKEND_H

/* dependencias (GLib) */
#include <glib.h>

G_BEGIN_DECLS

typedef enum {
    TRANSCRIBE_BACKEND_CPU,
    TRANSCRIBE_BACKEND_OPENBLAS,
    TRANSCRIBE_BACKEND_CUDA,
    TRANSCRIBE_BACKEND_VULKAN,
    TRANSCRIBE_BACKEND_AUTO,
} TranscribeBackend;

typedef enum {
    BACKEND_STATUS_AVAILABLE,
    BACKEND_STATUS_NOT_COMPILED,
    BACKEND_STATUS_NO_DEVICE,
    BACKEND_STATUS_RUNTIME_ERROR,
} BackendStatus;

typedef struct {
    TranscribeBackend id;
    const char       *name;
    const char       *description;
    BackendStatus     status;
    gboolean          available;
    char             *reason;
} BackendInfo;

/* Inicializa/detecta los backends compilados y accesibles. */
void backend_init (void);

/* Convierte entre los identificadores persistidos y el enum interno. */
TranscribeBackend backend_from_string (const char *value);
const char       *backend_to_string   (TranscribeBackend backend);
gboolean          backend_string_is_valid (const char *value);

/* Nombre y descripción base para la interfaz. */
const char *backend_name        (TranscribeBackend backend);
const char *backend_description (TranscribeBackend backend);

/* Devuelve información cacheada; el array pertenece al módulo. */
const GPtrArray *backend_list (void);
const BackendInfo *backend_info (TranscribeBackend backend);

/* Selecciona el mejor backend accesible siguiendo la política documentada. */
TranscribeBackend backend_resolve (TranscribeBackend requested);

/* TRUE si el backend solicitado puede inicializarse en este proceso. */
gboolean backend_is_available (TranscribeBackend backend);

/* Motivo legible cuando no está disponible. */
const char *backend_unavailable_reason (TranscribeBackend backend);

/* Libera la información cacheada al apagar la aplicación. */
void backend_shutdown (void);

G_END_DECLS

#endif /* BACKEND_H */