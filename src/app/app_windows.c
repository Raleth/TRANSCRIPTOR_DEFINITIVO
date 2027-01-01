/* [PROYECTO] --auto abre un lote local, incluso si la GUI ya está abierta. */
#include "app_platform.h"

const char app_auto_help[] = "procesa rutas locales sin abrir la interfaz";

int
auto_transcribe (GPtrArray *paths, TranscribeBackend backend)
{
    return app_process_local (paths, backend);
}
