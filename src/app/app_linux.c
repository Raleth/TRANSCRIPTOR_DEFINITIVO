/* [PROYECTO] Entrega a la GUI por el bus de sesión. */
#include "app_platform.h"

#include <gio/gio.h>

const char app_auto_help[] = "entrega a la instancia activa o procesa el lote sin GUI";

int
auto_transcribe (GPtrArray *paths, TranscribeBackend backend)
{
    /* Open con NO_AUTO_START evita abrir una ventana o apropiarse del nombre
     * de la GUI mientras un lote sin interfaz está trabajando. */
    GDBusConnection *bus = g_bus_get_sync (G_BUS_TYPE_SESSION, NULL, NULL);
    if (bus == NULL)
        return app_process_local (paths, backend);

    GVariantBuilder uris;
    g_variant_builder_init (&uris, G_VARIANT_TYPE ("as"));
    for (guint i = 0; i < paths->len; i++) {
        GFile *file = g_file_new_for_commandline_arg (g_ptr_array_index (paths, i));
        gchar *uri = g_file_get_uri (file);
        g_variant_builder_add (&uris, "s", uri);
        g_free (uri);
        g_object_unref (file);
    }

    GError *error = NULL;
    GVariant *reply = g_dbus_connection_call_sync (
        bus, ANA_APPLICATION_ID, "/org/anatrans/transcriptor",
        "org.freedesktop.Application", "Open",
        g_variant_new ("(asa{sv})", &uris, NULL), G_VARIANT_TYPE_UNIT,
        G_DBUS_CALL_FLAGS_NO_AUTO_START, -1, NULL, &error);
    g_object_unref (bus);

    if (reply != NULL) {
        g_variant_unref (reply);
        g_print ("Rutas entregadas a la instancia en ejecución.\n");
        return 0;
    }

    if (g_error_matches (error, G_DBUS_ERROR, G_DBUS_ERROR_SERVICE_UNKNOWN) ||
        g_error_matches (error, G_DBUS_ERROR, G_DBUS_ERROR_NAME_HAS_NO_OWNER)) {
        g_error_free (error);
        return app_process_local (paths, backend);
    }

    /* Tras una entrega incierta no iniciar un segundo lote por duplicado. */
    g_printerr ("No se pudo entregar el lote: %s\n", error->message);
    g_error_free (error);
    return 1;
}
