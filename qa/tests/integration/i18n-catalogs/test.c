/* ============================================================================
 * tests/i18n_catalogs.c — coherencia de catálogos y cambio de idioma.
 *
 * El test descubre los idiomas desde po/ y locale/ para que añadir un nuevo
 * .po no requiera modificar este archivo.
 * ========================================================================== */

#include "i18n.h"

#include <glib.h>
#include <locale.h>
#include <string.h>

#ifndef PO_DIR
#define PO_DIR "po"
#endif

#ifndef I18N_LOCALEDIR
#define I18N_LOCALEDIR "locale"
#endif

static guint changed_count = 0;

static void
on_language_changed (gpointer user_data)
{
    guint *count = user_data;
    (*count)++;
    changed_count++;
}

static gboolean
array_contains (GPtrArray *array, const char *value)
{
    for (guint i = 0; i < array->len; i++) {
        if (g_strcmp0 (g_ptr_array_index (array, i), value) == 0)
            return TRUE;
    }
    return FALSE;
}

static gint
compare_languages (gconstpointer a, gconstpointer b)
{
    return g_strcmp0 (*(const char *const *) a, *(const char *const *) b);
}

static GPtrArray *
po_languages (void)
{
    GPtrArray *languages = g_ptr_array_new_with_free_func (g_free);
    GDir *dir = g_dir_open (PO_DIR, 0, NULL);
    g_assert_nonnull (dir);

    const char *name;
    while ((name = g_dir_read_name (dir)) != NULL) {
        if (!g_str_has_suffix (name, ".po"))
            continue;
        g_ptr_array_add (languages, g_strndup (name, strlen (name) - 3));
    }
    g_dir_close (dir);
    g_ptr_array_sort (languages, compare_languages);
    return languages;
}

static void
test_catalog_registration_and_switching (void)
{
    GPtrArray *expected = po_languages ();
    g_assert_cmpuint (expected->len, >, 0);

    GPtrArray *available = i18n_languages ();
    g_assert_cmpuint (available->len, ==, expected->len);

    for (guint i = 0; i < expected->len; i++) {
        const char *lang = g_ptr_array_index (expected, i);
        gchar *catalog = g_build_filename (I18N_LOCALEDIR, lang,
                                           "LC_MESSAGES", "transcriptor.mo", NULL);

        g_assert_true (g_file_test (catalog, G_FILE_TEST_IS_REGULAR));
        g_assert_true (i18n_has_language (lang));
        g_assert_true (array_contains (available, lang));
        gchar *display_name = i18n_language_name (lang);
        g_assert_nonnull (display_name);
        g_assert_cmpstr (display_name, !=, "");
        g_free (display_name);
        g_assert_true (i18n_set_language (lang));
        g_assert_nonnull (i18n_t ("Procesar"));
        g_assert_cmpstr (i18n_t ("Procesar"), !=, "");

        g_free (catalog);
    }

    g_assert_true (i18n_set_language ("sistema"));

    guint callback_count = 0;
    guint callback_id = i18n_add_changed_cb (on_language_changed, &callback_count);
    g_assert_cmpuint (callback_count, ==, 0);

    g_assert_true (i18n_set_language ("es"));
    g_assert_cmpstr (i18n_t ("Procesar"), ==, "Procesar");
    g_assert_cmpuint (callback_count, ==, 1);

    g_assert_true (i18n_set_language ("en"));
    g_assert_cmpstr (i18n_t ("Procesar"), ==, "Process");
    g_assert_cmpuint (callback_count, ==, 2);

    /* Repetir el idioma activo es idempotente y no dispara otro callback. */
    g_assert_true (i18n_set_language ("en"));
    g_assert_cmpuint (callback_count, ==, 2);

    /* Un idioma ausente no debe modificar el idioma que estaba activo. */
    g_assert_false (i18n_set_language ("xx-idioma-inexistente"));
    g_assert_cmpstr (i18n_get_language (), ==, "en");
    g_assert_cmpstr (i18n_t ("Procesar"), ==, "Process");

    g_assert_true (i18n_set_language ("sistema"));
    g_assert_cmpstr (i18n_get_language (), ==, "sistema");
    g_assert_cmpuint (callback_count, ==, 3);
    g_assert_cmpuint (changed_count, ==, callback_count);

    i18n_remove_changed_cb (callback_id);
    g_ptr_array_free (available, TRUE);
    g_ptr_array_free (expected, TRUE);
}

static void
test_system_direction_not_inverted (void)
{
    /* Bug regresivo: "Sistema (idioma del sistema)" con locale español
     * volteaba la interfaz a RTL porque pango_language_includes_script("C")
     * es conservadora y devuelve TRUE para etiquetas desconocidas. La 2ª
     * captura muestra Preferencias totalmente espejada con LC_MESSAGES=es_MX. */

    /* 1) LC_ALL=C: la lista de g_get_language_names termina en "C".
     *    "C" no es un idioma real y no debe activar RTL. */
    g_setenv ("LC_ALL", "C", TRUE);
    g_unsetenv ("LC_MESSAGES");
    g_setenv ("LANG", "C", TRUE);
    g_unsetenv ("LANGUAGE");
    setlocale (LC_ALL, "");
    g_assert_true (i18n_set_language ("sistema"));
    g_assert_false (i18n_language_is_rtl ("sistema"));
    g_assert_false (i18n_is_rtl ());

    /* 2) Sistema con locale español regional: es_MX.UTF-8 -> debe resolver
     *    al catálogo "es" (ltr) y no voltear. Antes el bucle sobre
     *    g_get_language_names() llegaba a "C" y devolvía RTL. */
    g_setenv ("LC_ALL", "", TRUE);
    g_setenv ("LC_MESSAGES", "es_MX.UTF-8", TRUE);
    g_setenv ("LANG", "es_MX.UTF-8", TRUE);
    g_unsetenv ("LANGUAGE");
    setlocale (LC_ALL, "");
    g_assert_true (i18n_set_language ("sistema"));
    g_assert_false (i18n_language_is_rtl ("sistema"));
    g_assert_false (i18n_is_rtl ());

    /* 3) Idiomas explícitos siguen siendo LTR (metadatos direction=ltr). */
    g_assert_false (i18n_language_is_rtl ("es"));
    g_assert_false (i18n_language_is_rtl ("en"));
    g_assert_false (i18n_language_is_rtl ("de"));
    g_assert_false (i18n_language_is_rtl ("fr"));

    /* 4) Alternancia sistema<->explícito no deja RTL pegado. */
    g_assert_true (i18n_set_language ("en"));
    g_assert_false (i18n_language_is_rtl ("en"));
    g_assert_false (i18n_is_rtl ());
    g_assert_true (i18n_set_language ("sistema"));
    g_assert_false (i18n_is_rtl ());
    g_assert_true (i18n_set_language ("es"));
    g_assert_false (i18n_is_rtl ());
    g_assert_true (i18n_set_language ("sistema"));
    g_assert_false (i18n_is_rtl ());
}

int
main (void)
{
    /* LANGUAGE es ignorado por gettext bajo C/C.UTF-8. Fuerza C para
     * verificar que la implementación selecciona un locale real de respaldo
     * y aún permite alternar los catálogos en caliente. */
    g_setenv ("LC_ALL", "C", TRUE);
    g_unsetenv ("LC_MESSAGES");
    g_setenv ("LANG", "C", TRUE);
    g_unsetenv ("LANGUAGE");
    g_unsetenv ("TRANSCRIPT_UI_LANG");

    i18n_init ();
    g_assert_true (i18n_set_language ("en"));
    g_assert_cmpstr (i18n_t ("Procesar"), ==, "Process");
    test_catalog_registration_and_switching ();
    test_system_direction_not_inverted ();
    return 0;
}
