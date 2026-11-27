/*
 * [PROYECTO] Bandeja del sistema: StatusNotifierItem + DBusMenu sobre GDBus.
 *
 * Implementamos el protocolo estándar que Plasma consume (org.kde.
 * StatusNotifierItem y com.canonical.dbusmenu) como objetos DBus propios;
 * nada de ventanas falsas ni dependencias nuevas (GTK4 no tiene API de tray
 * y los appindicators enlazan GTK3). Si el watcher SNI no está disponible,
 * tray_init() simplemente no registra nada.
 *
 * El objeto vive en el hilo principal (los eventos del controller llegan ya
 * por g_idle_add), así que el estado cambia sin carreras.
 */
#include "tray.h"
#include "gui.h"
#include "controller.h"
#include "models.h"

#include <string.h>
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

#define SNI_PATH   "/StatusNotifierItem"
#define MENU_PATH  "/StatusNotifierMenu"
#define SNI_IFACE  "org.kde.StatusNotifierItem"
#define MENU_IFACE "com.canonical.dbusmenu"
#define APP_TITLE  "Ana Transcriptor"

/* ids de los elementos del menú (plano, sin submenús) */
#define MENU_ABRIR   1
#define MENU_ESTADO  2
#define MENU_PROGRESO 3
#define MENU_SALIR   4
#define MENU_CANCELAR 5

static const char *TRAY_XML =
    "<node>"
    "  <interface name='" SNI_IFACE "'>"
    "    <method name='Activate'>"
    "      <arg name='x' type='i' direction='in'/>"
    "      <arg name='y' type='i' direction='in'/>"
    "    </method>"
    "    <method name='ContextMenu'>"
    "      <arg name='x' type='i' direction='in'/>"
    "      <arg name='y' type='i' direction='in'/>"
    "    </method>"
    "    <method name='SecondaryActivate'>"
    "      <arg name='x' type='i' direction='in'/>"
    "      <arg name='y' type='i' direction='in'/>"
    "    </method>"
    "    <method name='Scroll'>"
    "      <arg name='delta' type='i' direction='in'/>"
    "      <arg name='orientation' type='s' direction='in'/>"
    "    </method>"
    "    <property name='Category' type='s' access='read'/>"
    "    <property name='Id' type='s' access='read'/>"
    "    <property name='Title' type='s' access='read'/>"
    "    <property name='Status' type='s' access='read'/>"
    "    <property name='WindowId' type='i' access='read'/>"
    "    <property name='IconName' type='s' access='read'/>"
    "    <property name='ToolTip' type='(sa(iiay)ss)' access='read'/>"
    "    <property name='Menu' type='o' access='read'/>"
    "    <property name='ItemIsMenu' type='b' access='read'/>"
    "  </interface>"
    "  <interface name='" MENU_IFACE "'>"
    "    <method name='GetLayout'>"
    "      <arg name='parentId' type='i' direction='in'/>"
    "      <arg name='recursionDepth' type='i' direction='in'/>"
    "      <arg name='propertyNames' type='as' direction='in'/>"
    "      <arg name='revision' type='u' direction='out'/>"
    "      <arg name='layout' type='(ia{sv}v)' direction='out'/>"
    "    </method>"
    "    <method name='GetGroupProperties'>"
    "      <arg name='ids' type='ai' direction='in'/>"
    "      <arg name='propertyNames' type='as' direction='in'/>"
    "      <arg name='properties' type='(ua(ia{sv}))' direction='out'/>"
    "    </method>"
    "    <method name='GetProperty'>"
    "      <arg name='id' type='i' direction='in'/>"
    "      <arg name='name' type='s' direction='in'/>"
    "      <arg name='value' type='v' direction='out'/>"
    "    </method>"
    "    <method name='Event'>"
    "      <arg name='id' type='i' direction='in'/>"
    "      <arg name='eventId' type='s' direction='in'/>"
    "      <arg name='data' type='v' direction='in'/>"
    "      <arg name='timestamp' type='u' direction='in'/>"
    "    </method>"
    "    <method name='EventGroup'>"
    "      <arg name='events' type='a(isvu)' direction='in'/>"
    "      <arg name='idErrors' type='ai' direction='out'/>"
    "    </method>"
    "    <method name='AboutToShow'>"
    "      <arg name='id' type='i' direction='in'/>"
    "      <arg name='willShow' type='b' direction='out'/>"
    "    </method>"
    "    <method name='AboutToShowGroup'>"
    "      <arg name='ids' type='ai' direction='in'/>"
    "      <arg name='updates' type='ai' direction='out'/>"
    "      <arg name='idErrors' type='ai' direction='out'/>"
    "    </method>"
    "    <property name='Version' type='u' access='read'/>"
    "    <property name='Status' type='s' access='read'/>"
    "    <signal name='LayoutUpdated'>"
    "      <arg name='revision' type='u'/>"
    "      <arg name='parent' type='i'/>"
    "    </signal>"
    "    <signal name='ItemsPropertiesUpdated'>"
    "      <arg name='updatedProps' type='a(ia{sv})'/>"
    "      <arg name='removedProps' type='a(ias)'/>"
    "    </signal>"
    "  </interface>"
    "</node>";

static GDBusNodeInfo *tray_node = NULL;
static GDBusConnection *tray_bus = NULL;
static guint tray_owner_id = 0;
static guint sni_reg_id = 0;
static guint menu_reg_id = 0;
static gboolean sni_ready = FALSE; /* aceptado por el watcher SNI */
static GApplication *tray_app = NULL;

static TrayState tray_state_val = TRAY_STATE_IDLE;
static gchar *tray_file = NULL; /* basename del archivo en curso */
static int tray_percent = -1;   /* % global del lote; -1 = sin dato */
static gchar *tray_model = NULL; /* basename del modelo en uso (e03s02) */
static guint tray_revision = 1;

static const char *
state_icon (TrayState s)
{
    switch (s) {
    case TRAY_STATE_WORKING: return "anatrans-working";
    case TRAY_STATE_DONE:    return "anatrans-done";
    case TRAY_STATE_ERROR:   return "anatrans-error";
    default:                 return "anatrans-idle";
    }
}

/* Textos del tray sin gettext: integración de escritorio, español nativo
 * del proyecto; evita inflar los catálogos con 5 cadenas técnicas. */
static const char *
state_label (TrayState s)
{
    switch (s) {
    case TRAY_STATE_WORKING: return "Transcribiendo…";
    case TRAY_STATE_DONE:    return "Transcripción terminada";
    case TRAY_STATE_ERROR:   return "Error en la transcripción";
    default:                 return "En espera";
    }
}

/* -----------------------------------------------------------------------
 * DBusMenu: menú plano Abrir / Estado / [Progreso] / Salir
 * ----------------------------------------------------------------------- */

static GVariant *
menu_item (gint id, const char *label, gboolean enabled, gboolean visible)
{
    GVariantBuilder props;
    g_variant_builder_init (&props, G_VARIANT_TYPE ("a{sv}"));
    if (label != NULL)
        g_variant_builder_add (&props, "{sv}", "label",
                               g_variant_new_string (label));
    g_variant_builder_add (&props, "{sv}", "type",
                           g_variant_new_string ("standard"));
    g_variant_builder_add (&props, "{sv}", "enabled",
                           g_variant_new_boolean (enabled));
    g_variant_builder_add (&props, "{sv}", "visible",
                           g_variant_new_boolean (visible));
    return g_variant_new ("(i@a{sv}v)", id,
                          g_variant_builder_end (&props),
                          g_variant_new_int32 (0));
}

/* Tooltip SNI (e03s02): función independiente de build_layout(); compone
 * título y descripción solo desde el estado del tray. */
static GVariant *
build_tooltip (void)
{
    GVariantBuilder icon_pixmap;
    g_variant_builder_init (&icon_pixmap, G_VARIANT_TYPE ("a(iiay)"));

    gchar *desc = NULL;
    if (tray_state_val == TRAY_STATE_WORKING) {
        const char *modelo = (tray_model != NULL) ? tray_model : "?";
        if (tray_file != NULL && tray_percent >= 0)
            desc = g_strdup_printf ("Transcribiendo… %s (%d%%) — Modelo: %s",
                                    tray_file, tray_percent, modelo);
        else if (tray_file != NULL)
            desc = g_strdup_printf ("Transcribiendo… %s — Modelo: %s",
                                    tray_file, modelo);
        else
            desc = g_strdup_printf ("Transcribiendo… — Modelo: %s", modelo);
    } else {
        desc = g_strdup (state_label (tray_state_val));
    }

    GVariant *tip = g_variant_new ("(sa(iiay)ss)", "", &icon_pixmap,
                                   APP_TITLE, desc);
    g_free (desc);
    return tip;
}

static GVariant *
build_layout (void)
{
    gchar *prog = NULL;
    if (tray_state_val == TRAY_STATE_WORKING) {
        if (tray_file != NULL && tray_percent >= 0)
            prog = g_strdup_printf ("Transcribiendo… %s (%d%%)",
                                    tray_file, tray_percent);
        else if (tray_file != NULL)
            prog = g_strdup_printf ("Transcribiendo… %s", tray_file);
        else
            prog = g_strdup ("Transcribiendo…");
    }

    GVariantBuilder kids;
    g_variant_builder_init (&kids, G_VARIANT_TYPE ("a(ia{sv}v)"));
    g_variant_builder_add_value (&kids,
        menu_item (MENU_ABRIR, "Abrir Ana Transcriptor", TRUE, TRUE));
    g_variant_builder_add_value (&kids,
        menu_item (MENU_ESTADO, state_label (tray_state_val), FALSE, TRUE));
    if (prog != NULL)
        g_variant_builder_add_value (&kids,
            menu_item (MENU_PROGRESO, prog, FALSE, TRUE));
    /* e03s02: cancelar solo activa mientras hay transcripción */
    g_variant_builder_add_value (&kids,
        menu_item (MENU_CANCELAR, "Cancelar transcripción",
                   tray_state_val == TRAY_STATE_WORKING, TRUE));
    g_variant_builder_add_value (&kids,
        menu_item (MENU_SALIR, "Salir", TRUE, TRUE));
    g_free (prog);

    GVariantBuilder root_props;
    g_variant_builder_init (&root_props, G_VARIANT_TYPE ("a{sv}"));

    return g_variant_new ("(i@a{sv}@v)", 0,
                          g_variant_builder_end (&root_props),
                          g_variant_new_variant (g_variant_builder_end (&kids)));
}

static GVariant *
item_props (const char *label, gboolean enabled)
{
    /* propiedades estándar de un item dbusmenu (GetGroupProperties) */
    GVariantBuilder props;
    g_variant_builder_init (&props, G_VARIANT_TYPE ("a{sv}"));
    if (label != NULL)
        g_variant_builder_add (&props, "{sv}", "label",
                               g_variant_new_string (label));
    g_variant_builder_add (&props, "{sv}", "type",
                           g_variant_new_string ("standard"));
    g_variant_builder_add (&props, "{sv}", "enabled",
                           g_variant_new_boolean (enabled));
    g_variant_builder_add (&props, "{sv}", "visible",
                           g_variant_new_boolean (TRUE));
    return g_variant_builder_end (&props);
}

/* Etiqueta y estado habilitado actuales de un id del menú. */
static const char *
menu_label (gint id, gboolean *enabled)
{
    *enabled = FALSE;
    switch (id) {
    case MENU_ABRIR:
        *enabled = TRUE;
        return "Abrir Ana Transcriptor";
    case MENU_ESTADO:
        return state_label (tray_state_val);
    case MENU_CANCELAR:
        *enabled = (tray_state_val == TRAY_STATE_WORKING);
        return "Cancelar transcripción";
    case MENU_SALIR:
        *enabled = TRUE;
        return "Salir";
    default:
        return NULL;
    }
}

static void
handle_menu_click (gint id)
{
    switch (id) {
    case MENU_ABRIR:
        gui_present (tray_app);
        break;
    case MENU_CANCELAR:
        /* e03s02: caso propio, sin tocar abrir/salir */
        controller_cancel ();
        break;
    case MENU_SALIR:
        g_application_quit (tray_app);
        break;
    default:
        break;
    }
}

static void
tray_emit (const char *signal_name)
{
    if (!sni_ready || tray_bus == NULL)
        return;
    g_dbus_connection_emit_signal (tray_bus, NULL, SNI_PATH, SNI_IFACE,
                                   signal_name, NULL, NULL);
}

static void
tray_bump_menu (void)
{
    tray_revision++;
    if (!sni_ready || tray_bus == NULL)
        return;
    g_dbus_connection_emit_signal (tray_bus, NULL, MENU_PATH, MENU_IFACE,
                                   "LayoutUpdated",
                                   g_variant_new ("(ui)", tray_revision, 0),
                                   NULL);
}

/* -----------------------------------------------------------------------
 * Vtable de ambos interfaces (SNI y DBusMenu comparten objeto/vtable)
 * ----------------------------------------------------------------------- */

static GVariant *
sni_property (const char *name)
{
    if (g_strcmp0 (name, "Category") == 0)
        return g_variant_new_string ("ApplicationStatus");
    if (g_strcmp0 (name, "Id") == 0 || g_strcmp0 (name, "Title") == 0)
        return g_variant_new_string (APP_TITLE);
    if (g_strcmp0 (name, "Status") == 0)
        return g_variant_new_string ("Active"); /* siempre visible */
    if (g_strcmp0 (name, "WindowId") == 0)
        return g_variant_new_int32 (0);
    if (g_strcmp0 (name, "IconName") == 0)
        return g_variant_new_string (state_icon (tray_state_val));
    if (g_strcmp0 (name, "ToolTip") == 0)
        return build_tooltip ();
    if (g_strcmp0 (name, "Menu") == 0)
        return g_variant_new_object_path (MENU_PATH);
    if (g_strcmp0 (name, "ItemIsMenu") == 0)
        return g_variant_new_boolean (TRUE);
    return NULL;
}

static GVariant *
menu_property (const char *name)
{
    if (g_strcmp0 (name, "Version") == 0)
        return g_variant_new_uint32 (3);
    if (g_strcmp0 (name, "Status") == 0)
        return g_variant_new_string ("normal");
    return NULL;
}

static GVariant *
tray_get_property (GDBusConnection *connection,
                   const char *sender,
                   const char *object_path,
                   const char *interface_name,
                   const char *property_name,
                   GError **error,
                   gpointer user_data)
{
    (void) connection; (void) sender; (void) object_path; (void) user_data;

    GVariant *v = NULL;
    if (g_strcmp0 (interface_name, SNI_IFACE) == 0)
        v = sni_property (property_name);
    else
        v = menu_property (property_name);
    if (v == NULL)
        g_set_error (error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_PROPERTY,
                     "Propiedad desconocida: %s", property_name);
    return v;
}

static void
tray_method_call (GDBusConnection *connection,
                  const char *sender,
                  const char *object_path,
                  const char *interface_name,
                  const char *method_name,
                  GVariant *parameters,
                  GDBusMethodInvocation *invocation,
                  gpointer user_data)
{
    (void) connection; (void) sender; (void) object_path; (void) user_data;

    if (g_strcmp0 (interface_name, SNI_IFACE) == 0) {
        /* Activate/SecondaryActivate: clic izquierdo → abrir la ventana. */
        if (g_strcmp0 (method_name, "Activate") == 0 ||
            g_strcmp0 (method_name, "SecondaryActivate") == 0)
            gui_present (tray_app);
        g_dbus_method_invocation_return_value (invocation, NULL);
        return;
    }

    /* com.canonical.dbusmenu */
    if (g_strcmp0 (method_name, "GetLayout") == 0) {
        gint parent = 0;
        g_variant_get_child (parameters, 0, "i", &parent);
        GVariant *layout;
        if (parent == 0) {
            layout = build_layout ();
        } else {
            layout = menu_item (parent, NULL, TRUE, TRUE);
        }
        g_dbus_method_invocation_return_value (
            invocation, g_variant_new ("(u@(ia{sv}v))", tray_revision, layout));
        return;
    }
    if (g_strcmp0 (method_name, "Event") == 0) {
        gint id = 0;
        const gchar *event_id = NULL;
        g_variant_get_child (parameters, 0, "i", &id);
        g_variant_get_child (parameters, 1, "&s", &event_id);
        if (g_strcmp0 (event_id, "clicked") == 0)
            handle_menu_click (id);
        g_dbus_method_invocation_return_value (invocation, NULL);
        return;
    }
    if (g_strcmp0 (method_name, "AboutToShow") == 0) {
        /* TRUE: el cliente vuelve a pedir el layout (estado fresco). */
        g_dbus_method_invocation_return_value (
            invocation, g_variant_new ("(b)", TRUE));
        return;
    }
    if (g_strcmp0 (method_name, "GetGroupProperties") == 0) {
        /* el cliente de Plasma pide las propiedades por lote: devolver las
         * reales, no un array vacío (si no, el menú sale vacío) */
        GVariantBuilder ids;
        g_variant_builder_init (&ids, G_VARIANT_TYPE ("a(ia{sv})"));
        GVariant *pedidos = g_variant_get_child_value (parameters, 0);
        GVariantIter it;
        g_variant_iter_init (&it, pedidos);
        gint32 id;
        while (g_variant_iter_next (&it, "i", &id)) {
            gboolean enabled = FALSE;
            const char *label = menu_label (id, &enabled);
            gchar *prog = NULL;
            if (id == MENU_PROGRESO && tray_state_val == TRAY_STATE_WORKING) {
                if (tray_file != NULL && tray_percent >= 0)
                    prog = g_strdup_printf ("Transcribiendo… %s (%d%%)",
                                            tray_file, tray_percent);
                else if (tray_file != NULL)
                    prog = g_strdup_printf ("Transcribiendo… %s", tray_file);
                else
                    prog = g_strdup ("Transcribiendo…");
                label = prog;
            }
            if (label != NULL)
                g_variant_builder_add (&ids, "(i@a{sv})", id,
                                       item_props (label, enabled));
            g_free (prog);
        }
        g_variant_unref (pedidos);
        /* un único out arg que ya es tupla → doble envoltura */
        g_dbus_method_invocation_return_value (
            invocation,
            g_variant_new ("((u@a(ia{sv})))", tray_revision,
                           g_variant_builder_end (&ids)));
        return;
    }
    if (g_strcmp0 (method_name, "EventGroup") == 0 ||
        g_strcmp0 (method_name, "AboutToShowGroup") == 0) {
        GVariantBuilder empty, empty2;
        g_variant_builder_init (&empty, G_VARIANT_TYPE ("ai"));
        g_variant_builder_init (&empty2, G_VARIANT_TYPE ("ai"));
        if (g_strcmp0 (method_name, "EventGroup") == 0)
            g_dbus_method_invocation_return_value (
                invocation, g_variant_new ("(@ai)",
                    g_variant_builder_end (&empty)));
        else
            g_dbus_method_invocation_return_value (
                invocation, g_variant_new ("(@ai@ai)",
                    g_variant_builder_end (&empty),
                    g_variant_builder_end (&empty2)));
        return;
    }
    if (g_strcmp0 (method_name, "GetProperty") == 0) {
        gint id = 0;
        const gchar *name = NULL;
        g_variant_get_child (parameters, 0, "i", &id);
        g_variant_get_child (parameters, 1, "&s", &name);
        GVariant *inner = NULL;
        if (id == MENU_ESTADO)
            inner = g_variant_new_string (state_label (tray_state_val));
        else if (g_strcmp0 (name, "enabled") == 0)
            inner = g_variant_new_boolean (
                id == MENU_ABRIR || id == MENU_SALIR ||
                (id == MENU_CANCELAR &&
                 tray_state_val == TRAY_STATE_WORKING));
        else
            inner = g_variant_new_string ("");
        g_dbus_method_invocation_return_value (
            invocation, g_variant_new ("(@v)",
                g_variant_new_variant (inner)));
        return;
    }

    g_dbus_method_invocation_return_error (
        invocation, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD,
        "Método desconocido: %s", method_name);
}

static const GDBusInterfaceVTable tray_vtable = {
    tray_method_call,
    tray_get_property,
    NULL, /* set_property: nada es escribible */
};

/* -----------------------------------------------------------------------
 * Registro ante el watcher SNI de la sesión
 * ----------------------------------------------------------------------- */

static void
on_register_finished (GObject *source, GAsyncResult *res, gpointer user_data)
{
    (void) user_data;
    GError *err = NULL;
    g_dbus_connection_call_finish (G_DBUS_CONNECTION (source), res, &err);
    if (err != NULL) {
        /* Sin bandeja disponible: la app sigue igual, sin icono. */
        g_debug ("Sin bandeja del sistema (SNI): %s", err->message);
        g_error_free (err);
        return;
    }
    sni_ready = TRUE;
    tray_emit ("NewIcon");
    tray_bump_menu ();
}

static void
on_bus_acquired (GDBusConnection *connection, const char *name,
                 gpointer user_data)
{
    (void) name; (void) user_data;

    GError *err = NULL;
    tray_bus = g_object_ref (connection);
    sni_reg_id = g_dbus_connection_register_object (
        connection, SNI_PATH, tray_node->interfaces[0], &tray_vtable,
        NULL, NULL, &err);
    if (sni_reg_id == 0) {
        g_debug ("No se pudo registrar el SNI: %s", err->message);
        g_clear_error (&err);
        return;
    }
    menu_reg_id = g_dbus_connection_register_object (
        connection, MENU_PATH, tray_node->interfaces[1], &tray_vtable,
        NULL, NULL, &err);
    if (menu_reg_id == 0) {
        g_debug ("No se pudo registrar el menú: %s", err->message);
        g_clear_error (&err);
        return;
    }

    g_dbus_connection_call (
        connection, "org.kde.StatusNotifierWatcher",
        "/StatusNotifierWatcher", "org.kde.StatusNotifierWatcher",
        "RegisterStatusNotifierItem",
        g_variant_new ("(s)", g_dbus_connection_get_unique_name (connection)),
        NULL, G_DBUS_CALL_FLAGS_NONE, -1, NULL, on_register_finished, NULL);
}

static void
on_name_acquired (GDBusConnection *connection, const char *name,
                  gpointer user_data)
{
    (void) connection; (void) user_data;
}

static void
on_name_lost (GDBusConnection *connection, const char *name,
              gpointer user_data)
{
    (void) connection; (void) name; (void) user_data;
    sni_ready = FALSE;
}

/* -----------------------------------------------------------------------
 * API pública
 * ----------------------------------------------------------------------- */

void
tray_init (GApplication *app)
{
    tray_app = app;

    if (tray_node == NULL) {
        GError *err = NULL;
        tray_node = g_dbus_node_info_new_for_xml (TRAY_XML, &err);
        if (err != NULL) {
            g_debug ("XML del tray inválido: %s", err->message);
            g_error_free (err);
            return;
        }
    }

    /* Nombre único por instancia, convención SNI (PID). */
    gchar *own_name = g_strdup_printf ("org.kde.StatusNotifierItem-%d-1",
#ifdef _WIN32
                                       (int) _getpid ());
#else
                                       (int) getpid ());
#endif
    tray_owner_id = g_bus_own_name (G_BUS_TYPE_SESSION, own_name,
                                    G_BUS_NAME_OWNER_FLAGS_NONE,
                                    on_bus_acquired, on_name_acquired,
                                    on_name_lost,
                                    NULL, NULL);
    g_free (own_name);
}

void
tray_shutdown (void)
{
    if (tray_bus != NULL && sni_reg_id != 0)
        g_dbus_connection_unregister_object (tray_bus, sni_reg_id);
    if (tray_bus != NULL && menu_reg_id != 0)
        g_dbus_connection_unregister_object (tray_bus, menu_reg_id);
    sni_reg_id = menu_reg_id = 0;
    if (tray_owner_id != 0) {
        g_bus_unown_name (tray_owner_id);
        tray_owner_id = 0;
    }
    g_clear_object (&tray_bus);
    sni_ready = FALSE;
    g_clear_pointer (&tray_file, g_free);
    g_clear_pointer (&tray_model, g_free);
}

void
tray_set_state (TrayState state)
{
    if (state != TRAY_STATE_WORKING) {
        g_clear_pointer (&tray_file, g_free);
        tray_percent = -1;
    }
    if (tray_state_val == state)
        return;
    tray_state_val = state;

    if (sni_ready) {
        tray_emit ("NewIcon");
        tray_emit ("NewStatus");
        tray_emit ("NewToolTip");
    }
    tray_bump_menu ();
}

void
tray_set_progress (const char *file, int percent)
{
    g_free (tray_file);
    tray_file = (file != NULL) ? g_path_get_basename (file) : NULL;
    tray_percent = percent;
    if (sni_ready)
        tray_emit ("NewToolTip");
    tray_bump_menu ();
}

/* Nombre visible del modelo para el tooltip: si es uno del catálogo
 * (id directo o ruta "ggml-<id>.bin") devuelve su etiqueta de la GUI
 * (Preciso / Equilibrado / Rápido); si es personalizado, el basename. */
static gchar *
model_display_name (const char *input)
{
    if (input == NULL || *input == '\0')
        return NULL;
    const KnownModel *m = models_find (input);
    if (m != NULL)
        return g_strdup (m->label);
    gchar *base = g_path_get_basename (input);
    if (g_str_has_prefix (base, "ggml-") && g_str_has_suffix (base, ".bin")) {
        gchar *id = g_strndup (base + 5, strlen (base) - 5 - 4);
        m = models_find (id);
        g_free (id);
        if (m != NULL) {
            g_free (base);
            return g_strdup (m->label);
        }
    }
    return base;
}

/* e03s02: modelo en uso para el tooltip (etiqueta del catálogo o nombre
 * de archivo si es personalizado). */
void
tray_set_model (const char *model)
{
    g_free (tray_model);
    tray_model = model_display_name (model);
    if (sni_ready)
        tray_emit ("NewToolTip");
}

