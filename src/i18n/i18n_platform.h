#ifndef ANA_I18N_PLATFORM_H
#define ANA_I18N_PLATFORM_H

#include <glib.h>

/* [PROYECTO] Solo en el hilo principal. lang es prestado, NULL restaura la
 * selección del sistema. La política de catálogos pertenece a i18n.c. */
void set_gettext_language (const char *lang);
gboolean i18n_is_c_locale (const char *locale_name);

#endif
