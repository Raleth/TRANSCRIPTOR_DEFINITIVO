#ifndef ANA_APP_PLATFORM_H
#define ANA_APP_PLATFORM_H

#include "backend.h"

#define ANA_APPLICATION_ID "org.anatrans.transcriptor"

/* [PROYECTO] Texto estático del modo automático que ofrece el destino. */
extern const char app_auto_help[];

/* Entrega a la instancia activa cuando corresponda o ejecuta el lote aquí.
 * Las rutas son prestadas. Resultado de CLI, 0 en éxito. */
int auto_transcribe (GPtrArray *paths, TranscribeBackend backend);

/* Punto de entrada común del lote local, implementado en main.c. */
int app_process_local (GPtrArray *paths, TranscribeBackend backend);

#endif
