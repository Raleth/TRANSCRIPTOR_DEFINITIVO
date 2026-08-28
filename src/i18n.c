/* ============================================================================
 * i18n.c — internacionalización con gettext y cambio de idioma en caliente.
 *
 * [PROYECTO]    Ana-Trans: idioma activo, idiomas disponibles, callbacks de
 *               re-render y detección RTL.
 * [DEPENDENCIA] gettext (libintl), GLib (rutas, g_setenv, GDir).
 * ========================================================================== */

#include "i18n.h"

/* dependencias (libintl / libc, GLib) */
#include <libintl.h>
#include <locale.h>
#include <string.h>

#include <glib.h>

#ifndef I18N_LOCALEDIR
#define I18N_LOCALEDIR "locale"
#endif

#define I18N_PACKAGE "transcriptor"
#define I18N_METADATA_FILE  "transcriptor.lang"
#define I18N_METADATA_GROUP "language"

static const char *
locale_dir (void)
{
    const char *override = g_getenv ("TRANSCRIPTOR_LOCALEDIR");
    if (override != NULL && *override != '\0')
        return override;

#ifdef I18N_INSTALL_LOCALEDIR
    /* En desarrollo se priorizan los catálogos del árbol fuente; tras
     * instalar la aplicación se usa el directorio de datos del sistema. */
    if (!g_file_test (I18N_LOCALEDIR, G_FILE_TEST_IS_DIR))
        return I18N_INSTALL_LOCALEDIR;
#endif
    return I18N_LOCALEDIR;
}

static gboolean g_init = FALSE;
static gchar *g_lang = NULL; /* "sistema" o código activo */

typedef struct {
    I18nChangedCb cb;
    gpointer      user_data;
    guint         id;
} I18nCbEntry;

static GPtrArray *g_cbs = NULL;
static guint g_next_cb_id = 1;

static gint
compare_str (gconstpointer a, gconstpointer b)
{
    return g_strcmp0 (*(const char *const *) a, *(const char *const *) b);
}

static gchar *
metadata_value (const char *lang, const char *key)
{
    if (lang == NULL || *lang == '\0' || key == NULL || *key == '\0')
        return NULL;

    gchar *path = g_build_filename (locale_dir (), lang,
                                    I18N_METADATA_FILE, NULL);
    GKeyFile *file = g_key_file_new ();
    GError *error = NULL;
    gchar *value = NULL;

    if (g_key_file_load_from_file (file, path, G_KEY_FILE_NONE, &error))
        value = g_key_file_get_string (file, I18N_METADATA_GROUP, key, NULL);

    if (error != NULL)
        g_error_free (error);
    g_key_file_free (file);
    g_free (path);
    return value;
}

static gchar *
catalog_path (const char *lang)
{
    return g_build_filename (locale_dir (), lang, "LC_MESSAGES",
                             I18N_PACKAGE ".mo", NULL);
}

static gboolean
has_catalog (const char *lang)
{
    if (lang == NULL || *lang == '\0')
        return FALSE;
    gchar *path = catalog_path (lang);
    gboolean ok = g_file_test (path, G_FILE_TEST_IS_REGULAR);
    g_free (path);
    return ok;
}

static gboolean
is_c_locale (const char *locale_name)
{
    return locale_name != NULL &&
           (g_ascii_strcasecmp (locale_name, "C") == 0 ||
            g_ascii_strcasecmp (locale_name, "POSIX") == 0 ||
            g_ascii_strncasecmp (locale_name, "C.", 2) == 0);
}

/* LANGUAGE solo funciona si LC_MESSAGES no es un locale de tipo C. Busca
 * un locale real para que gettext pueda aplicar el catálogo seleccionado,
 * sin cambiar las demás categorías del locale del proceso. */
static gboolean
use_non_c_messages_locale (void)
{
    const char *current = setlocale (LC_MESSAGES, NULL);
    if (!is_c_locale (current))
        return TRUE;

    /* Si LC_ALL era C, LANG puede seguir apuntando al locale del usuario. */
    const char *env_names[] = {
        g_getenv ("LC_MESSAGES"),
        g_getenv ("LANG"),
    };
    for (guint i = 0; i < G_N_ELEMENTS (env_names); i++) {
        const char *candidate = env_names[i];
        if (candidate == NULL || *candidate == '\0' || is_c_locale (candidate))
            continue;
        if (setlocale (LC_MESSAGES, candidate) != NULL &&
            !is_c_locale (setlocale (LC_MESSAGES, NULL)))
            return TRUE;
    }

    /* Nombres habituales en Linux. C.UTF-8 no sirve: gettext también lo
     * trata como locale C e ignora LANGUAGE. */
    static const char *const candidates[] = {
        "en_US.UTF-8", "en_US.utf8",
        "en_GB.UTF-8", "en_GB.utf8",
        "es_ES.UTF-8", "es_ES.utf8",
        "es_MX.UTF-8", "es_MX.utf8",
    };
    for (guint i = 0; i < G_N_ELEMENTS (candidates); i++) {
        if (setlocale (LC_MESSAGES, candidates[i]) != NULL &&
            !is_c_locale (setlocale (LC_MESSAGES, NULL)))
            return TRUE;
    }
    return FALSE;
}

void
i18n_init (void)
{
    if (g_init)
        return;
    g_init = TRUE;

    setlocale (LC_ALL, "");
    bindtextdomain (I18N_PACKAGE, locale_dir ());
    bind_textdomain_codeset (I18N_PACKAGE, "UTF-8");
    textdomain (I18N_PACKAGE);

    /* Idioma pedido: por env (override) o por defecto "sistema". La GUI
     * completa la preferencia guardada en config. */
    const char *env = g_getenv ("TRANSCRIPT_UI_LANG");
    if (env != NULL && *env != '\0') {
        if (!i18n_set_language (env))
            g_warning ("No se pudo activar el idioma de interfaz '%s'", env);
    } else {
        g_free (g_lang);
        g_lang = g_strdup ("sistema");
    }
}

const char *
i18n_t (const char *msgid)
{
    return (msgid != NULL) ? gettext (msgid) : "";
}

gboolean
i18n_has_language (const char *lang)
{
    if (lang == NULL)
        return FALSE;
    if (g_strcmp0 (lang, "sistema") == 0)
        return TRUE;
    return has_catalog (lang);
}

gchar *
i18n_language_name (const char *lang)
{
    if (g_strcmp0 (lang, "sistema") == 0)
        return g_strdup (i18n_t ("Sistema (idioma del sistema)"));

    gchar *name = metadata_value (lang, "name");
    if (name != NULL && *name != '\0')
        return name;

    g_free (name);
    return g_strdup ((lang != NULL && *lang != '\0') ? lang : "?");
}

/* Normaliza "es_MX.UTF-8" -> "es_MX", "sr@latin" -> "sr". */
static gchar *
normalize_locale (const char *locale)
{
    if (locale == NULL || *locale == '\0')
        return NULL;
    gsize len = strcspn (locale, ".@");
    if (len == 0)
        return NULL;
    return g_strndup (locale, len);
}

/* Busca el primer catálogo instalado que coincida con la lista de locales
 * del sistema (LC_MESSAGES). Respeta el orden de preferencia y evita el
 * falso positivo de "C" que con Pango se clasificaba como RTL. */
static gchar *
system_locale_matching_catalog (void)
{
    const char *const *names = g_get_language_names_with_category ("LC_MESSAGES");
    if (names == NULL || names[0] == NULL)
        names = g_get_language_names ();

    for (guint i = 0; names != NULL && names[i] != NULL; i++) {
        const char *candidate = names[i];
        if (is_c_locale (candidate))
            continue;

        gchar *norm = normalize_locale (candidate);
        if (norm == NULL)
            continue;

        /* Intento directo: es_MX, pt_BR, zh_CN ... */
        if (has_catalog (norm)) {
            return norm; /* caller frees */
        }

        /* Fallback a lengua base: es_MX -> es */
        gchar *sep = strchr (norm, '_');
        if (sep != NULL) {
            *sep = '\0';
            if (has_catalog (norm)) {
                return norm;
            }
        }

        g_free (norm);
    }
    return NULL;
}

gboolean
i18n_language_is_rtl (const char *lang)
{
    if (g_strcmp0 (lang, "sistema") == 0) {
        gchar *matched = system_locale_matching_catalog ();
        if (matched != NULL) {
            gchar *direction = metadata_value (matched, "direction");
            gboolean rtl = direction != NULL &&
                           g_ascii_strcasecmp (direction, "rtl") == 0;
            g_free (direction);
            g_free (matched);
            return rtl;
        }
        /* Sin catálogo coincidente el fallback es el idioma base (español, LTR). */
        return FALSE;
    }

    gchar *direction = metadata_value (lang, "direction");
    gboolean rtl = direction != NULL &&
                   g_ascii_strcasecmp (direction, "rtl") == 0;
    g_free (direction);
    return rtl;
}

gboolean
i18n_set_language (const char *lang)
{
    i18n_init ();

    const char *wanted = (lang != NULL && *lang != '\0') ? lang : "sistema";

    if (g_strcmp0 (wanted, i18n_get_language ()) == 0)
        return TRUE; /* ya está activo (idempotente) */

    if (g_strcmp0 (wanted, "sistema") == 0) {
        g_unsetenv ("LANGUAGE");
        if (setlocale (LC_MESSAGES, "") == NULL)
            return FALSE;
        g_free (g_lang);
        g_lang = g_strdup ("sistema");
    } else {
        if (!has_catalog (wanted))
            return FALSE;

        /* `en`/`es` son códigos de catálogo, no necesariamente nombres de
         * locales instalados. gettext selecciona el catálogo con LANGUAGE;
         * no se debe hacer fallar el cambio por setlocale("en"). */
        const char *previous_locale = setlocale (LC_MESSAGES, NULL);
        g_setenv ("LANGUAGE", wanted, TRUE);

        /* LANGUAGE es ignorado por gettext cuando LC_MESSAGES es C, POSIX o
         * una variante C.UTF-8. Hay que usar un locale regional real; C.UTF-8
         * no es suficiente aunque sea válido para setlocale(). */
        if (is_c_locale (previous_locale)) {
            if (!use_non_c_messages_locale ()) {
                if (g_lang != NULL && g_strcmp0 (g_lang, "sistema") != 0)
                    g_setenv ("LANGUAGE", g_lang, TRUE);
                else
                    g_unsetenv ("LANGUAGE");
                return FALSE;
            }
        }
        /* Cuando el locale previo no es de tipo C no hace falta reinvocar
         * setlocale(): LANGUAGE basta y la invalidación real ocurre más abajo,
         * incrementando _nl_msg_cat_cntr a mano. */

        g_free (g_lang);
        g_lang = g_strdup (wanted);
    }

    /* gettext() cachea las traducciones ya resueltas y solo las recalcula
     * cuando detecta que cambió su contador interno _nl_msg_cat_cntr. Ese
     * contador NO se incrementa solo por tocar la variable de entorno
     * LANGUAGE ni por llamar textdomain(); hay que incrementarlo a mano.
     * Esta es la técnica documentada por el manual de GNU gettext para
     * cambiar de idioma en caliente sin reiniciar el proceso. */
    {
        extern int _nl_msg_cat_cntr;
        ++_nl_msg_cat_cntr;
    }
    textdomain (I18N_PACKAGE);

    /* Notificar a la GUI para que re-pinte los textos. */
    if (g_cbs != NULL) {
        for (guint i = 0; i < g_cbs->len; i++) {
            const I18nCbEntry *e = g_ptr_array_index (g_cbs, i);
            if (e->cb != NULL)
                e->cb (e->user_data);
        }
    }
    return TRUE;
}

const char *
i18n_get_language (void)
{
    return (g_lang != NULL) ? g_lang : "sistema";
}

gboolean
i18n_is_rtl (void)
{
    return i18n_language_is_rtl (i18n_get_language ());
}

GPtrArray *
i18n_languages (void)
{
    GPtrArray *out = g_ptr_array_new_with_free_func (g_free);

    GDir *d = g_dir_open (locale_dir (), 0, NULL);
    if (d == NULL)
        return out;

    const char *name;
    while ((name = g_dir_read_name (d)) != NULL) {
        /* Ignorar entradas ocultas; también se aceptan códigos regionales
         * como pt_BR o zh_CN si tienen un catálogo compilado. */
        if (name[0] == '.')
            continue;
        if (!has_catalog (name))
            continue;
        g_ptr_array_add (out, g_strdup (name));
    }
    g_dir_close (d);

    g_ptr_array_sort (out, compare_str);
    return out;
}

void
i18n_free_languages (GPtrArray *list)
{
    if (list != NULL)
        g_ptr_array_free (list, TRUE);
}

guint
i18n_add_changed_cb (I18nChangedCb cb, gpointer user_data)
{
    i18n_init ();

    if (g_cbs == NULL)
        g_cbs = g_ptr_array_new_with_free_func (g_free);

    I18nCbEntry *e = g_new (I18nCbEntry, 1);
    e->cb        = cb;
    e->user_data = user_data;
    e->id        = g_next_cb_id++;
    g_ptr_array_add (g_cbs, e);
    return e->id;
}

void
i18n_remove_changed_cb (guint id)
{
    if (g_cbs == NULL)
        return;

    for (guint i = 0; i < g_cbs->len; i++) {
        I18nCbEntry *e = g_ptr_array_index (g_cbs, i);
        if (e->id == id) {
            g_ptr_array_remove_index (g_cbs, i);
            return;
        }
    }
}
