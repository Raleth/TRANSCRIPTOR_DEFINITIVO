/* [PROYECTO] Ventana real en un perfil temporal, sin entregar rutas a otras
 * instancias ni descargar modelos. */
#include "app/desktop_platform.h"
#include "backend.h"
#include "config.h"
#include "controller.h"
#include "formats.h"
#include "gui.h"
#include "i18n.h"
#include "launch.h"
#include "models.h"

#include <glib/gstdio.h>
#include <string.h>

typedef struct {
    GtkApplication *app;
    GFile *input[3];
    gboolean checked;
} Session;

static guint
count_rows (GtkWidget *widget)
{
    guint count = g_object_get_data (G_OBJECT (widget), "path") != NULL ||
                  g_object_get_data (G_OBJECT (widget), "url") != NULL;
    for (GtkWidget *child = gtk_widget_get_first_child (widget); child != NULL;
         child = gtk_widget_get_next_sibling (child))
        count += count_rows (child);
    return count;
}

static GtkWidget *
find_url_entry (GtkWidget *widget)
{
    if (GTK_IS_ENTRY (widget) &&
        g_strcmp0 (gtk_entry_get_placeholder_text (GTK_ENTRY (widget)),
                   i18n_t ("URL de un video público (http/https)")) == 0)
        return widget;
    for (GtkWidget *child = gtk_widget_get_first_child (widget); child != NULL;
         child = gtk_widget_get_next_sibling (child)) {
        GtkWidget *entry = find_url_entry (child);
        if (entry != NULL)
            return entry;
    }
    return NULL;
}

static gboolean
finish (gpointer data)
{
    Session *session = data;
    GtkWindow *window = gtk_application_get_active_window (session->app);
    g_assert_true (GTK_IS_WINDOW (window));
    g_assert_cmpuint (count_rows (GTK_WIDGET (window)), ==, 3);
    g_assert_false (controller_is_running ());
    gtk_window_close (window);
    session->checked = TRUE;
    return G_SOURCE_REMOVE;
}

static gboolean
check_queue (gpointer data)
{
    g_print ("Verificando altas, rechazos y duplicados en la ventana principal.\n");
    Session *session = data;
    GtkWindow *window = gtk_application_get_active_window (session->app);
    g_assert_true (GTK_IS_WINDOW (window));
    g_assert_true (gtk_widget_get_visible (GTK_WIDGET (window)));
    g_assert_cmpuint (count_rows (GTK_WIDGET (window)), ==, 0);
    g_application_open (G_APPLICATION (session->app), session->input, 3, "");
    g_application_open (G_APPLICATION (session->app), session->input, 2, "");
    g_assert_cmpuint (count_rows (GTK_WIDGET (window)), ==, 2);
    g_assert_false (controller_is_running ());
    GtkWidget *entry = find_url_entry (GTK_WIDGET (window));
    g_assert_nonnull (entry);
    gtk_editable_set_text (GTK_EDITABLE (entry), "https://example.invalid/pendiente");
    g_signal_emit_by_name (entry, "activate");
    g_assert_cmpuint (count_rows (GTK_WIDGET (window)), ==, 3);
    g_assert_false (controller_is_running ());
    g_print ("Verificando el cambio de idioma y el cierre.\n");
    i18n_set_language ("en");
    g_idle_add (finish, session);
    return G_SOURCE_REMOVE;
}

int
main (int argc, char **argv)
{
    if (!desktop_prepare ()) {
        const char *args[] = { g_getenv ("ANA_TEST_APP"), NULL };
        gchar *diagnostic = NULL;
        gint status;
        GError *error = NULL;
        g_assert_true (launch_tool (args, FALSE, &diagnostic, &status, &error));
        g_assert_no_error (error);
        g_assert_cmpint (status, ==, 1);
        g_assert_nonnull (strstr (diagnostic, "--help"));
        g_free (diagnostic);
        g_print ("Salida sin escritorio verificada. Falta una sesión interactiva para GTK.\n");
        return 77;
    }
    Session session = { 0 };
    gchar *root = g_dir_make_tmp ("ana gtk-XXXXXX", NULL);
    g_assert_nonnull (root);
    g_setenv ("ANATRANS_CONFIG_DIR", root, TRUE);
    g_setenv ("ANATRANS_DATA_DIR", root, TRUE);
    g_setenv ("WHISPER_MODEL", "ausente.bin", TRUE);
    g_setenv ("OUTPUT_DIR", root, TRUE);
    g_setenv ("TRANSCRIPT_UI_LANG", "es", TRUE);
    const char *names[] = { "Voz ñ.wav", "Voz 東京.mp3", "no es audio.txt" };
    for (guint i = 0; i < G_N_ELEMENTS (names); i++) {
        gchar *path = g_build_filename (root, names[i], NULL);
        g_assert_true (g_file_set_contents (path, "test", -1, NULL));
        session.input[i] = g_file_new_for_path (path);
        g_free (path);
    }
    formats_init ();
    config_init ();
    backend_init ();
    controller_init ();
    session.app = gtk_application_new ("org.anatrans.test",
                                        G_APPLICATION_NON_UNIQUE | G_APPLICATION_HANDLES_OPEN);
    g_signal_connect (session.app, "activate", G_CALLBACK (gui_activate), NULL);
    g_signal_connect (session.app, "open", G_CALLBACK (gui_handle_open), NULL);
    g_idle_add (check_queue, &session);
    g_print ("Iniciando GTK con perfil temporal.\n");
    g_assert_cmpint (g_application_run (G_APPLICATION (session.app), argc, argv), ==, 0);
    g_assert_true (session.checked);
    g_assert_null (gtk_application_get_windows (session.app));
    controller_shutdown ();
    backend_shutdown ();
    g_object_unref (session.app);
    for (guint i = 0; i < G_N_ELEMENTS (session.input); i++) {
        g_assert_true (g_file_delete (session.input[i], NULL, NULL));
        g_object_unref (session.input[i]);
    }
    gchar *config = g_build_filename (root, "config.ini", NULL);
    g_remove (config);
    g_free (config);
    g_assert_cmpint (g_rmdir (models_get_dir ()), ==, 0);
    g_assert_cmpint (g_rmdir (root), ==, 0);
    g_free (root);
    return 0;
}
