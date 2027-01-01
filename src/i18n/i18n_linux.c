/* [PROYECTO] Entorno de la biblioteca gettext de la plataforma. */
#include "i18n_platform.h"

void
set_gettext_language (const char *lang)
{
    if (lang != NULL)
        g_setenv ("LANGUAGE", lang, TRUE);
    else
        g_unsetenv ("LANGUAGE");
}
