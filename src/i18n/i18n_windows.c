/* [PROYECTO] Entorno de la biblioteca gettext de la plataforma. */
#include "i18n_platform.h"
#include <stdlib.h>

void
set_gettext_language (const char *lang)
{
    /* libintl consulta el entorno de la biblioteca C de MSVC. */
    _putenv_s ("LANGUAGE", lang != NULL ? lang : "");

    /* En Windows, gettext consulta LC_ALL, LC_MESSAGES y LANG directamente.
     * Un valor C tiene prioridad sobre LANGUAGE incluso tras setlocale(). */
    static const char *override_name = NULL;
    static gchar *original = NULL;
    if (lang == NULL && override_name != NULL) {
        _putenv_s (override_name, original);
        g_clear_pointer (&original, g_free);
        override_name = NULL;
    } else if (lang != NULL && override_name == NULL) {
        const char *names[] = { "LC_ALL", "LC_MESSAGES", "LANG" };
        for (gsize i = 0; i < G_N_ELEMENTS (names); i++) {
            const char *value = getenv (names[i]);
            if (value == NULL || *value == '\0')
                continue;
            if (i18n_is_c_locale (value)) {
                override_name = names[i];
                original = g_strdup (value);
                _putenv_s (override_name, "en_US.UTF-8");
            }
            break;
        }
    }
}
