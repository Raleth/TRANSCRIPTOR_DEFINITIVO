/* módulos del proyecto */
#include "batch.h"
#include "config.h"
#include "controller.h"
#include "download.h"
#include "notify.h"
#include "gui.h"
#include "tray.h"
#include "process.h"
#include "formats.h"
#include "transcribe.h"
#include "backend.h"

/* dependencias (GLib / GTK) */
#include <glib/gstdio.h>
#include <gtk/gtk.h>
#include <stdio.h>
#include <string.h>

/*
 * main.c — punto de entrada de Ana-Trans.
 *
 *   ./transcriptor                      -> abre la GUI GTK
 *   ./transcriptor /ruta/carpeta        -> convierte y transcribe los audio/video
 *   ./transcriptor a.mp4 b.mkv          -> idem con archivos sueltos
 *
 * Opciones (variables de entorno):
 *   WHISPER_MODEL       -> ruta al modelo .bin de whisper (modo personalizado)
 *   OUTPUT_DIR          -> carpeta de salida
 *   TRANSCRIPT_LANG     -> "auto", "es", "en", ... (por defecto "auto")
 *   TRANSCRIPT_FORMAT   -> "txt", "markdown", "latex", "docx", "pdf"
 *                          (por defecto "docx")
 *   TRANSCRIBE_BACKEND  -> "auto", "cpu", "openblas", "cuda" o "vulkan"
 *
 * URLs públicas:
 *   --url URL            descarga una URL compatible con yt-dlp
 *   --download-dir DIR   carpeta donde conservar los videos descargados
 *
 * [PROYECTO]    arranque y despacho CLI/GUI.
 * [DEPENDENCIA] GTK 4 (g_application_run), GLib.
 */

static void
cli_report (const ProcessReport *r, gpointer user_data)
{
    g_print ("  [%d/%d] %s -> %s\n", r->done, r->total, r->file,
             r->success ? "OK" : "ERROR");
    if (!r->success && r->message != NULL)
        g_print ("           %s\n", r->message);
}

static void
cli_print_help (const char *program)
{
    g_print ("Uso: %s [opciones] <archivo|carpeta>...\n\n", program);
    g_print ("Opciones:\n");
    g_print ("  --url URL           descarga y transcribe una URL pública\n");
    g_print ("  --download-dir DIR  carpeta para conservar videos descargados\n");
    g_print ("  --auto              menú contextual: entrega a la instancia en\n");
    g_print ("                      marcha o lote headless con preset por defecto\n");
    g_print ("  --backend <id>    auto, cpu, openblas, cuda o vulkan\n");
    g_print ("  --list-backends   muestra backends compilados y accesibles\n");
    g_print ("  --help            muestra esta ayuda\n\n");
    g_print ("También puede usarse TRANSCRIBE_BACKEND o config.ini.\n");
}

static void
cli_list_backends (void)
{
    g_print ("Backends de transcripción:\n");

    const GPtrArray *list = backend_list ();
    for (guint i = 0; list != NULL && i < list->len; i++) {
        const BackendInfo *info = g_ptr_array_index (list, i);
        g_print ("  %-10s %s", backend_to_string (info->id),
                 info->available ? "disponible" : "no disponible");
        if (info->reason != NULL)
            g_print (": %s", info->reason);
        g_print ("\n");
    }
}

static int
cli_process (const char *const *paths, int n_paths,
             const char *const *urls, int n_urls,
             const char *download_dir_override,
             TranscribeBackend requested_backend)
{
    GPtrArray *all = g_ptr_array_new_with_free_func (g_free);

    for (int i = 0; i < n_paths; i++) {
        const char *p = paths[i];

        if (g_file_test (p, G_FILE_TEST_IS_DIR)) {
            GError *err = NULL;
            GPtrArray *files = batch_scan_folder (p, &err);
            if (err != NULL) {
                g_printerr ("Error al escanear %s: %s\n", p, err->message);
                g_error_free (err);
                continue;
            }
            for (guint j = 0; j < files->len; j++)
                g_ptr_array_add (all, g_ptr_array_steal_index (files, j));
            g_ptr_array_free (files, TRUE);
        }
        else if (batch_is_media_path (p)) {
            g_ptr_array_add (all, g_strdup (p));
        }
        else {
            g_printerr ("No es carpeta ni archivo de audio/video: %s\n", p);
        }
    }

    /* Carpeta de salida: $OUTPUT_DIR, o <carpeta>/transcripciones, o "transcripciones". */
    gchar *out;
    const char *out_env = g_getenv ("OUTPUT_DIR");
    if (out_env != NULL && *out_env != '\0') {
        out = g_strdup (out_env);
    } else if (n_paths == 1 && g_file_test (paths[0], G_FILE_TEST_IS_DIR)) {
        out = g_build_filename (paths[0], config_get_output_dir (), NULL);
    } else {
        out = g_strdup (config_get_output_dir ());
    }

    const char *download_dir = (download_dir_override != NULL)
                                   ? download_dir_override
                                   : config_get_download_dir ();
    for (int i = 0; i < n_urls; i++) {
        g_print ("Descargando: %s\n", urls[i]);
        GError *err = NULL;
        gchar *local = download_video (urls[i], download_dir, &err);
        if (local == NULL) {
            g_printerr ("Error al descargar %s: %s\n", urls[i],
                        err != NULL ? err->message : "error desconocido");
            if (err != NULL)
                g_error_free (err);
            continue;
        }
        g_ptr_array_add (all, local);
        g_print ("  Video: %s\n", local);
    }

    if (all->len == 0) {
        g_ptr_array_free (all, TRUE);
        g_printerr ("No hay archivos de audio/video para procesar.\n");
        return 1;
    }

    /* Configuración de la transcripción. */
    const char *model = config_get_whisper_model ();
    if (model == NULL || *model == '\0') {
        g_printerr ("Falta el modelo de whisper. Define WHISPER_MODEL con la ruta al .bin.\n");
        g_free (out);
        batch_free_file_list (all);
        return 1;
    }

    const char *lang   = config_get_transcript_lang ();
    const char *fmt    = config_get_transcript_format ();
    const FormatWriter *writer = formats_from_string (fmt);
    TranscribeBackend effective_backend = backend_resolve (requested_backend);

    if (requested_backend != TRANSCRIBE_BACKEND_AUTO &&
        !backend_is_available (requested_backend)) {
        g_printerr ("El backend '%s' no está disponible: %s\n",
                    backend_to_string (requested_backend),
                    backend_unavailable_reason (requested_backend));
        g_free (out);
        batch_free_file_list (all);
        return 1;
    }

    g_print ("Procesando %u archivo(s) (ffmpeg -> whisper):\n", all->len);
    g_print ("  Modelo : %s\n", model);
    g_print ("  Idioma : %s\n", lang);
    g_print ("  Formato: %s\n", fmt);
    g_print ("  Backend solicitado: %s\n", backend_to_string (requested_backend));
    g_print ("  Backend efectivo  : %s\n", backend_to_string (effective_backend));
    g_print ("  Salida : %s\n", out);

    guint total = all->len;
    int ok = process_run_batch ((const char *const *) all->pdata,
                                 (int) total, out, model,
                                 effective_backend,
                                 lang, writer,
                                 NULL, /* sin barra de progreso en CLI */
                                 cli_report, NULL,
                                 NULL); /* CLI sin cancelación */

    g_print ("Resumen: %d de %u procesados correctamente.\n", ok, total);

    g_free (out);
    batch_free_file_list (all);
    return (ok == (int) total) ? 0 : 1;
}

/*
 * [PROYECTO] Entrada del menú contextual (e02): "Transcribir automáticamente".
 *
 * Si ya hay una instancia primaria de org.anatrans.transcriptor, entrega las
 * rutas vía DBus de GLib (g_application_open, argv sin shell) y sale. Si no
 * la hay, procesa en headless con el preset predeterminado (config.ini y
 * valores por defecto, igual que la CLI).
 */
/*
 * [PROYECTO] Modo --auto headless con icono de bandeja.
 *
 * El lote corre vía controller (progreso por eventos) con tray_init() y
 * el main loop de GLib, así que el icono SNI aparece en la bandeja con
 * archivo, progreso y cancelación (BUG: antes corría sin icono). "Abrir"
 * del tray materializa la GUI (gui_present -> gui_activate).
 */
typedef struct {
    GApplication *app;
    ControllerJob *job;
    int           ok;
    gboolean      ran; /* TRUE si el lote corrió en esta instancia */
} AutoCtx;

static void
auto_on_event (const ControllerEvent *ev, gpointer user_data)
{
    AutoCtx *ctx = user_data;

    switch (ev->type) {
    case CONTROLLER_EVENT_PROGRESS:
    case CONTROLLER_EVENT_DOWNLOAD_PROGRESS:
        tray_set_state (TRAY_STATE_WORKING);
        tray_set_progress (ev->file, ev->file_percent);
        break;
    case CONTROLLER_EVENT_REPORT:
        g_print ("  %s -> %s\n", (ev->file != NULL) ? ev->file : "?",
                 ev->success ? "OK" : "ERROR");
        if (ev->success)
            ctx->ok++;
        break;
    case CONTROLLER_EVENT_FINISHED:
        tray_set_state ((ctx->ok > 0) ? TRAY_STATE_DONE : TRAY_STATE_ERROR);
        /* notificación + sonido igual que la GUI: éxito con sonido */
        if (ctx->ok > 0)
            notify_send ("Ana Transcriptor",
                         "Transcripción terminada", TRUE);
        else
            notify_send ("Ana Transcriptor",
                         "No se pudo completar la transcripción", FALSE);
        g_application_release (ctx->app);
        g_application_quit (ctx->app);
        break;
    default:
        break;
    }
}

static void
auto_open (GApplication *app, GFile **files, gint n_files,
           const gchar *hint, gpointer user_data)
{
    (void) hint;
    AutoCtx *ctx = user_data;

    tray_init (app); /* no-op si no hay watcher SNI */
    controller_init ();
    if (!controller_start (ctx->job, auto_on_event, ctx)) {
        g_printerr ("No se pudo iniciar el procesamiento.\n");
        g_application_quit (app);
        return;
    }
    ctx->ran = TRUE;
    /* tooltip del tray: modelo en uso (catálogo o personalizado) */
    tray_set_model (ctx->job->model_path);
    /* GtkApplication: sin ventanas, run() saldría al instante y el lote
     * moriría sin icono. hold() mantiene el main loop hasta FINISHED. */
    g_application_hold (app);
}

/*
 * Lote headless con icono de bandeja: los archivos llegan por la senal
 * "open" de GApplication (solo en la instancia primaria); si hay una GUI
 * en marcha, run() reenvia los archivos a esa instancia y retorna.
 */
static int
auto_headless (GApplication *app, GPtrArray *paths,
               TranscribeBackend requested_backend, int argc, char **argv)
{
    GPtrArray *all = g_ptr_array_new_with_free_func (g_free);

    for (guint i = 0; i < paths->len; i++) {
        const char *p = g_ptr_array_index (paths, i);

        if (g_file_test (p, G_FILE_TEST_IS_DIR)) {
            GError *err = NULL;
            GPtrArray *files = batch_scan_folder (p, &err);
            if (err != NULL) {
                g_printerr ("Error al escanear %s: %s\n", p, err->message);
                g_error_free (err);
                continue;
            }
            for (guint j = 0; j < files->len; j++)
                g_ptr_array_add (all, g_ptr_array_steal_index (files, j));
            g_ptr_array_free (files, TRUE);
        }
        else if (batch_is_media_path (p)) {
            g_ptr_array_add (all, g_strdup (p));
        }
        else {
            g_printerr ("No es carpeta ni archivo de audio/video: %s\n", p);
        }
    }

    if (all->len == 0) {
        g_printerr ("No hay archivos de audio/video para procesar.\n");
        g_ptr_array_free (all, TRUE);
        return 1;
    }

    const char *model = config_get_whisper_model ();
    if (model == NULL || *model == '\0') {
        g_printerr ("Falta el modelo de whisper. Define WHISPER_MODEL con la ruta al .bin.\n");
        g_ptr_array_free (all, TRUE);
        return 1;
    }

    const char *out_env = g_getenv ("OUTPUT_DIR");
    gchar *out = (out_env != NULL && *out_env != '\0')
                     ? g_strdup (out_env)
                     : g_strdup (config_get_output_dir ());
    TranscribeBackend effective = backend_resolve (requested_backend);

    ControllerJob job = {
        .files       = (char **) all->pdata,
        .n_files     = (int) all->len,
        .urls        = NULL,
        .n_urls      = 0,
        .download_dir = NULL, /* config_get_download_dir() por defecto */
        .output_dir  = out,
        .model_path  = (char *) model,
        .language    = (char *) config_get_transcript_lang (),
        .format_id   = (char *) config_get_transcript_format (),
        .backend_id  = (char *) backend_to_string (effective),
    };

    AutoCtx ctx = { app, &job, 0, FALSE };

    g_print ("Procesando %u archivo(s) en segundo plano (icono en la bandeja):\n",
             all->len);
    g_print ("  Modelo : %s\n", model);
    g_print ("  Salida : %s\n", out);

    /* En primaria (sin GUI abierta): "open" dispara el lote con tray.
     * En remota (GUI ya abierta): run() reenvia a esa instancia y retorna;
     * "open" nunca se dispara aqui y el icono ya lo pinta la GUI. */
    g_signal_connect (app, "open", G_CALLBACK (auto_open), &ctx);
    g_application_run (app, argc, argv);

    g_print ("Resumen: %d de %u procesados correctamente.\n", ctx.ok, all->len);

    tray_shutdown ();
    controller_shutdown ();
    g_ptr_array_free (all, TRUE);
    g_free (out);
    /* instancia remota: entregado a la GUI en marcha; el lote corre allá */
    if (!ctx.ran)
        return 0;
    return (ctx.ok == (int) all->len) ? 0 : 1;
}

static int
auto_transcribe (GPtrArray *paths, TranscribeBackend requested_backend)
{
    /* GApplication decide solo: si hay GUI abierta, reenvía las rutas a esa
     * instancia vía DBus; si no, esta instancia es primaria y la señal
     * "open" lanza el lote headless con icono de bandeja (auto_headless). */
    GApplication *app = G_APPLICATION (gtk_application_new (
        "org.anatrans.transcriptor",
        G_APPLICATION_HANDLES_OPEN)); /* única por defecto en GLib >= 2.74 */

    /* argv para run(): el nombre del programa + las rutas a procesar. */
    int argc = (int) paths->len + 1;
    char **argv = g_new (char *, argc + 1);
    argv[0] = (char *) "transcriptor";
    for (guint i = 0; i < paths->len; i++)
        argv[i + 1] = (char *) g_ptr_array_index (paths, i);
    argv[argc] = NULL;

    int status = auto_headless (app, paths, requested_backend, argc, argv);

    g_free (argv);
    g_object_unref (app);
    return status;
}

int
main (int argc, char **argv)
{
#ifdef __linux__
    /*
     * El GTK instalado por vcpkg se compila solo con backend X11
     * (gtk4.pc: targets=x11; sin símbolos wayland). Las sesiones Wayland
     * exportan GDK_BACKEND=wayland y, al estar forzado a ese backend
     * inexistente, GDK no cae a X11 y falla con "Failed to open display".
     * Forzamos X11 para que la app use siempre el backend disponible.
     *
     * Nota: si algún día se reconstruye GTK con la feature "wayland",
     * esta línea debería eliminarse o hacerse condicional.
     */
    g_setenv ("GDK_BACKEND", "x11", TRUE);
#endif

    formats_init (); /* registro de formatos de salida */
    config_init ();  /* preferencias del usuario */
    backend_init ();  /* detección de CPU/OpenBLAS/CUDA/Vulkan */

    /* Con argumentos de ruta: modo CLI headless (sin GUI). */
    if (argc > 1) {
        GPtrArray *paths = g_ptr_array_new ();
        GPtrArray *urls = g_ptr_array_new ();
        const char *backend_arg = NULL;
        const char *download_dir = NULL;
        gboolean list_backends = FALSE;
        gboolean help = FALSE;
        gboolean auto_mode = FALSE;

        for (int i = 1; i < argc; i++) {
            if (g_strcmp0 (argv[i], "--help") == 0 ||
                g_strcmp0 (argv[i], "-h") == 0) {
                help = TRUE;
            } else if (g_strcmp0 (argv[i], "--list-backends") == 0) {
                list_backends = TRUE;
            } else if (g_strcmp0 (argv[i], "--auto") == 0) {
                /* Menú contextual: entregar a la primaria o lote headless. */
                auto_mode = TRUE;
            } else if (g_strcmp0 (argv[i], "--url") == 0) {
                if (++i >= argc) {
                    g_printerr ("Falta el valor de --url.\n");
                    g_ptr_array_free (paths, TRUE);
                    g_ptr_array_free (urls, TRUE);
                    backend_shutdown ();
                    return 2;
                }
                g_ptr_array_add (urls, argv[i]);
            } else if (g_strcmp0 (argv[i], "--download-dir") == 0) {
                if (++i >= argc) {
                    g_printerr ("Falta el valor de --download-dir.\n");
                    g_ptr_array_free (paths, TRUE);
                    g_ptr_array_free (urls, TRUE);
                    backend_shutdown ();
                    return 2;
                }
                download_dir = argv[i];
            } else if (g_strcmp0 (argv[i], "--backend") == 0) {
                if (++i >= argc) {
                    g_printerr ("Falta el valor de --backend.\n");
                    g_ptr_array_free (paths, TRUE);
                    g_ptr_array_free (urls, TRUE);
                    backend_shutdown ();
                    return 2;
                }
                backend_arg = argv[i];
            } else if (g_str_has_prefix (argv[i], "--backend=")) {
                backend_arg = argv[i] + strlen ("--backend=");
            } else if (argv[i][0] == '-') {
                g_printerr ("Opción desconocida: %s\n", argv[i]);
                g_ptr_array_free (paths, TRUE);
                g_ptr_array_free (urls, TRUE);
                backend_shutdown ();
                return 2;
            } else {
                g_ptr_array_add (paths, argv[i]);
            }
        }

        if (help) {
            cli_print_help (argv[0]);
            g_ptr_array_free (paths, TRUE);
            g_ptr_array_free (urls, TRUE);
            backend_shutdown ();
            return 0;
        }
        if (list_backends) {
            cli_list_backends ();
            g_ptr_array_free (paths, TRUE);
            g_ptr_array_free (urls, TRUE);
            backend_shutdown ();
            return 0;
        }
        if (auto_mode && urls->len > 0) {
            g_printerr ("--auto no acepta URLs, solo rutas locales.\n");
            g_ptr_array_free (paths, TRUE);
            g_ptr_array_free (urls, TRUE);
            backend_shutdown ();
            return 2;
        }
        if (paths->len == 0 && urls->len == 0) {
            g_printerr ("No se indicó ningún archivo, carpeta o URL.\n");
            cli_print_help (argv[0]);
            g_ptr_array_free (paths, TRUE);
            g_ptr_array_free (urls, TRUE);
            backend_shutdown ();
            return 2;
        }

        const char *configured = (backend_arg != NULL)
                                    ? backend_arg
                                    : config_get_transcription_backend ();
        if (!backend_string_is_valid (configured)) {
            g_printerr ("Backend desconocido: %s\n", configured);
            g_ptr_array_free (paths, TRUE);
            g_ptr_array_free (urls, TRUE);
            backend_shutdown ();
            return 2;
        }
        TranscribeBackend requested = backend_from_string (configured);
        if (auto_mode) {
            int status = auto_transcribe (paths, requested);
            g_ptr_array_free (paths, TRUE);
            g_ptr_array_free (urls, TRUE);
            backend_shutdown ();
            return status;
        }
        int status = cli_process ((const char *const *) paths->pdata,
                                  (int) paths->len,
                                  (const char *const *) urls->pdata,
                                  (int) urls->len,
                                  download_dir, requested);
        g_ptr_array_free (paths, TRUE);
        g_ptr_array_free (urls, TRUE);
        backend_shutdown ();
        return status;
    }

    /* Sin argumentos: GUI GTK. HANDLES_OPEN permite que la acción del menú
     * contextual entregue rutas a esta instancia (señal "open"). */
    controller_init ();
    GtkApplication *app =
        gtk_application_new ("org.anatrans.transcriptor",
                             G_APPLICATION_HANDLES_OPEN);
    g_signal_connect (app, "activate", G_CALLBACK (gui_activate), NULL);
    g_signal_connect (app, "open", G_CALLBACK (gui_handle_open), NULL);
    tray_init (G_APPLICATION (app)); /* no-op si no hay bandeja SNI */

    int status = g_application_run (G_APPLICATION (app), argc, argv);
    tray_shutdown ();
    controller_shutdown ();
    backend_shutdown ();
    g_object_unref (app);
    return status;
}
