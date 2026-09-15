/*
 * [PROYECTO] Notificación de escritorio y sonido de éxito.
 *
 * Notificación: org.freedesktop.Notifications.Notify (estándar de Plasma),
 * llamada asíncrona que se ignora si falla — la transcripción no depende del
 * escritorio. Sonido: paplay con un archivo del tema freedesktop; sin asset
 * propio ni dependencia nueva (libcanberra/libnotify existen en vcpkg, pero
 * GDBus + paplay cubren el caso con 60 líneas).
 */
#include "notify.h"

#include <gio/gio.h>
#include <glib/gstdio.h>

#define APP_TITLE "Ana Transcriptor"
#define NOTIFY_TIMEOUT_MS 5000

static void
on_notify_finished (GObject *source, GAsyncResult *res, gpointer user_data)
{
    GError *err = NULL;
    g_dbus_connection_call_finish (G_DBUS_CONNECTION (source), res, &err);
    if (err != NULL) {
        g_debug ("Notificación no disponible: %s", err->message);
        g_error_free (err);
    }
}

static void
play_success_sound (void)
{
    /* Sonidos estándar del tema freedesktop; el primero que exista. */
    static const char *const candidates[] = {
        "/usr/share/sounds/freedesktop/stereo/complete.oga",
        "/usr/share/sounds/freedesktop/stereo/bell.oga",
    };

    gchar *paplay = g_find_program_in_path ("paplay");
    if (paplay == NULL)
        return; /* sin PulseAudio/pipewire-cli: silencio */

    for (guint i = 0; i < G_N_ELEMENTS (candidates); i++) {
        if (!g_file_test (candidates[i], G_FILE_TEST_EXISTS))
            continue;
        char *argv[] = { paplay, (char *) candidates[i], NULL };
        GError *err = NULL;
        if (!g_spawn_async (NULL, argv, NULL, G_SPAWN_DEFAULT, NULL, NULL,
                            NULL, &err)) {
            g_debug ("No se pudo reproducir el sonido: %s", err->message);
            g_error_free (err);
        }
        break;
    }
    g_free (paplay);
}

void
notify_send (const char *summary, const char *body, gboolean with_sound)
{
    GDBusConnection *bus = g_bus_get_sync (G_BUS_TYPE_SESSION, NULL, NULL);
    if (bus == NULL)
        return; /* sin sesión DBus: sin notificación, sin error */

    g_dbus_connection_call (
        bus, "org.freedesktop.Notifications",
        "/org/freedesktop/Notifications", "org.freedesktop.Notifications",
        "Notify",
        g_variant_new ("(susssasa{sv}i)", APP_TITLE, 0,
                       "anatrans-done", summary,
                       (body != NULL) ? body : "",
                       NULL /* sin acciones */, NULL /* sin hints extra */,
                       NOTIFY_TIMEOUT_MS),
        G_VARIANT_TYPE ("(u)"), G_DBUS_CALL_FLAGS_NONE, -1,
        NULL, on_notify_finished, NULL);
    g_object_unref (bus);

    if (with_sound)
        play_success_sound ();
}
