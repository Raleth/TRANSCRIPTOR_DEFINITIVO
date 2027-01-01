/* ============================================================================
 * controller.c — motor asíncrono del lote de transcripción y de descargas.
 *
 * [PROYECTO]    Ana-Trans: orquesta process.c en un GThread y devuelve
 *               eventos a la GUI por g_idle_add (no depende de GTK).
 * [DEPENDENCIA] GLib (GThread, g_idle_add, GError).
 * ========================================================================== */

#include "controller.h"

/* módulos del proyecto */
#include "batch.h"
#include "config.h"
#include "download.h"
#include "formats.h"
#include "models.h"
#include "process.h"

/* dependencias (GLib) */
#include <string.h>

/* Un único lote activo. */
typedef struct {
    gboolean          running;
    char            **files;
    int               n_files;
    char            **urls;
    int               n_urls;
    char             *download_dir;
    char             *output_dir;
    char             *model_path;
    char             *language;
    char             *format_id;
    char             *backend_id;
    char             *download_model_id; /* descarga en curso */
    ControllerEventCb event_cb;
    gpointer          user_data;
    GThread          *thread;
} ControllerState;

static ControllerState *state = NULL;
/* Solo avanza en el hilo principal y después de unir el hilo de trabajo.
 * Un idle pendiente nunca debe tocar una ventana o un lote de otra sesión. */
static guint64 controller_session;

/* ---------------------------------------------------------------------------
 * Entrega de eventos al main loop
 * ------------------------------------------------------------------------- */

typedef struct {
    ControllerEvent   event;
    guint64           session;
    ControllerEventCb cb;
    gpointer          user_data;
    char             *file;
    char             *phase;
    char             *message;
} EventDispatch;

static void
controller_finish_locked (void);

static gboolean
dispatch_idle (gpointer user_data)
{
    EventDispatch *d = user_data;
    if (state == NULL || d->session != controller_session)
        return G_SOURCE_REMOVE;

    /* Liberar el lote antes de notificar el final para permitir un nuevo trabajo.
     * En una descarga múltiple, MODELS_SYNCED es el último evento. */
    if (d->event.type == CONTROLLER_EVENT_FINISHED ||
        (d->event.type == CONTROLLER_EVENT_DOWNLOAD_FINISHED && d->event.file != NULL) ||
        d->event.type == CONTROLLER_EVENT_MODELS_SYNCED)
        controller_finish_locked ();

    if (d->cb != NULL)
        d->cb (&d->event, d->user_data);
    return G_SOURCE_REMOVE;
}

static void
dispatch_destroy (gpointer user_data)
{
    EventDispatch *d = user_data;
    g_free (d->file);
    g_free (d->phase);
    g_free (d->message);
    g_free (d);
}

static void
publish_event (ControllerEventType type, int done, int total, int file_percent,
               int ok_count, const char *file, const char *phase,
               const char *message, gboolean success)
{
    EventDispatch *d = g_new0 (EventDispatch, 1);

    d->session            = controller_session;
    d->event.type         = type;
    d->event.done         = done;
    d->event.total        = total;
    d->event.file_percent = file_percent;
    d->event.ok_count     = ok_count;
    d->event.success      = success;
    d->file    = g_strdup (file);
    d->phase   = g_strdup (phase);
    d->message = g_strdup (message);
    d->event.file    = d->file;
    d->event.phase   = d->phase;
    d->event.message = d->message;
    d->cb       = state->event_cb;
    d->user_data = state->user_data;

    g_idle_add_full (G_PRIORITY_DEFAULT_IDLE, dispatch_idle, d, dispatch_destroy);
}

/* ---------------------------------------------------------------------------
 * Lote (hilo de trabajo)
 * ------------------------------------------------------------------------- */

static void
on_batch_progress (int files_done, int total_files, int file_percent,
                   const char *current_file, const char *phase, gpointer user_data)
{
    publish_event (CONTROLLER_EVENT_PROGRESS, files_done, total_files,
                   file_percent, 0, current_file, phase, NULL, FALSE);
}

static void
on_batch_report (const ProcessReport *r, gpointer user_data)
{
    publish_event (CONTROLLER_EVENT_REPORT, r->done, r->total, 0, 0,
                   r->file, NULL, r->message, r->success);
}

static gpointer
controller_worker (gpointer user_data)
{
    const FormatWriter *writer = formats_from_string (state->format_id);
    GPtrArray *all = g_ptr_array_new_with_free_func (g_free);

    for (int i = 0; i < state->n_files; i++)
        g_ptr_array_add (all, g_strdup (state->files[i]));

    for (int i = 0; i < state->n_urls; i++) {
        publish_event (CONTROLLER_EVENT_DOWNLOAD_PROGRESS, i, state->n_urls,
                       0, 0, state->urls[i], "descargando", NULL, FALSE);
        GError *err = NULL;
        gchar *path = download_video (state->urls[i], state->download_dir, &err);
        if (path != NULL) {
            g_ptr_array_add (all, path);
            publish_event (CONTROLLER_EVENT_DOWNLOAD_PROGRESS, i + 1,
                           state->n_urls, 100, 0, path, "descargado", NULL, TRUE);
            /* reporte de éxito: la GUI retira la URL de la cola */
            publish_event (CONTROLLER_EVENT_REPORT, i + 1, state->n_urls,
                           0, 0, state->urls[i], "descarga", path, TRUE);
        } else {
            publish_event (CONTROLLER_EVENT_REPORT, i + 1, state->n_urls,
                           0, 0, state->urls[i], "descarga",
                           err != NULL ? err->message : "error de descarga", FALSE);
            if (err != NULL)
                g_error_free (err);
        }
    }

    int ok = all->len == 0 ? 0 : process_run_batch ((const char *const *) all->pdata,
                                (int) all->len,
                                state->output_dir,
                                state->model_path,
                                backend_from_string (state->backend_id),
                                state->language,
                                writer,
                                on_batch_progress,
                                on_batch_report,
                                state);

    /* Una descarga fallida también forma parte del total solicitado. */
    int total = state->n_files + state->n_urls;
    publish_event (CONTROLLER_EVENT_FINISHED, 0, total, 0, ok,
                   NULL, NULL, NULL, ok == total);
    g_ptr_array_free (all, TRUE);
    return NULL;
}

static gpointer
controller_download_worker (gpointer user_data)
{
    const char *id = state->download_model_id;
    const KnownModel *m = models_find (id);

    publish_event (CONTROLLER_EVENT_PROGRESS, 0, 1, 0, 0,
                   (m != NULL) ? m->label : id, "descargando", NULL, FALSE);

    GError *err = NULL;
    gboolean ok = models_download (id, &err);

    publish_event (CONTROLLER_EVENT_DOWNLOAD_FINISHED, ok ? 1 : 0, 1, 0, ok ? 1 : 0,
                   id, "descarga",
                   (err != NULL) ? err->message : (ok ? "listo" : "error"),
                   ok);
    if (err != NULL)
        g_error_free (err);
    return NULL;
}

static gpointer
controller_download_missing_worker (gpointer user_data)
{
    const KnownModel *km = models_known ();
    int total = 0;
    for (int i = 0; km[i].id != NULL; i++)
        total++;

    int done = 0, ok_count = 0;

    for (int i = 0; km[i].id != NULL; i++) {
        if (models_is_downloaded (km[i].id)) {
            done++;
            ok_count++;
            continue;
        }

        publish_event (CONTROLLER_EVENT_PROGRESS, done, total, 0, 0,
                       km[i].label, "descargando", NULL, FALSE);

        GError *err = NULL;
        gboolean ok = models_download (km[i].id, &err);
        if (ok)
            ok_count++;
        gchar *msg = (err != NULL) ? g_strdup (err->message)
                                   : g_strdup (ok ? "listo" : "error");
        if (err != NULL)
            g_error_free (err);

        /* avance por modelo; no se emite DOWNLOAD_FINISHED aquí porque
         * dispararía la limpieza del estado en mitad del bucle. */
        publish_event (CONTROLLER_EVENT_PROGRESS, done + 1, total, 100, 0,
                       km[i].label, "descargado", msg, ok);
        g_free (msg);
        done++;
    }

    /* último evento del hilo: fin de la auto-descarga completa. */
    publish_event (CONTROLLER_EVENT_DOWNLOAD_FINISHED, ok_count, total, 0, ok_count,
                   NULL, "descarga", (ok_count == total) ? "listo" : "parcial",
                   ok_count == total);
    publish_event (CONTROLLER_EVENT_MODELS_SYNCED, done, total, 0, ok_count,
                   NULL, NULL, NULL, ok_count == total);
    return NULL;
}

/* ---------------------------------------------------------------------------
 * API
 * ------------------------------------------------------------------------- */

void
controller_init (void)
{
    if (state == NULL)
        state = g_new0 (ControllerState, 1);
}

static void
controller_finish_locked (void)
{
    if (state == NULL)
        return;

    if (state->thread != NULL) {
        g_thread_join (state->thread); /* el worker ya terminó */
        state->thread = NULL;
    }

    for (int i = 0; i < state->n_files; i++)
        g_free (state->files[i]);
    g_free (state->files);
    for (int i = 0; i < state->n_urls; i++)
        g_free (state->urls[i]);
    g_free (state->urls);
    g_free (state->download_dir);
    g_free (state->output_dir);
    g_free (state->model_path);
    g_free (state->language);
    g_free (state->format_id);
    g_free (state->backend_id);
    g_clear_pointer (&state->download_model_id, g_free);
    state->files      = NULL;
    state->urls       = NULL;
    state->download_dir = NULL;
    state->output_dir = NULL;
    state->model_path = NULL;
    state->language   = NULL;
    state->format_id  = NULL;
    state->backend_id = NULL;
    state->n_files    = 0;
    state->n_urls     = 0;
    state->running    = FALSE;
    state->event_cb   = NULL;
    state->user_data  = NULL;
}

gboolean
controller_start (const ControllerJob *job, ControllerEventCb event_cb,
                  gpointer user_data)
{
    controller_init ();

    if (job == NULL || job->output_dir == NULL || job->model_path == NULL ||
        job->n_files < 0 || job->n_urls < 0 ||
        (job->n_files > 0 && job->files == NULL) ||
        (job->n_urls > 0 && job->urls == NULL) ||
        (job->n_files == 0 && job->n_urls == 0))
        return FALSE;
    if (state->running)
        return FALSE;

    g_clear_pointer (&state->download_model_id, g_free);

    state->files = g_new0 (gchar *, (gsize) job->n_files);
    for (int i = 0; i < job->n_files; i++)
        state->files[i] = g_strdup (job->files[i]);
    state->n_files     = job->n_files;
    state->urls        = g_new0 (gchar *, (gsize) job->n_urls);
    for (int i = 0; i < job->n_urls; i++)
        state->urls[i] = g_strdup (job->urls[i]);
    state->n_urls      = job->n_urls;
    state->download_dir = g_strdup ((job->download_dir != NULL)
                                        ? job->download_dir
                                        : config_get_download_dir ());
    state->output_dir  = g_strdup (job->output_dir);
    state->model_path  = g_strdup (job->model_path);
    state->language    = g_strdup ((job->language != NULL) ? job->language : "auto");
    state->format_id   = g_strdup ((job->format_id != NULL) ? job->format_id : "");
    state->backend_id  = g_strdup ((job->backend_id != NULL) ? job->backend_id : "auto");
    state->event_cb    = event_cb;
    state->user_data   = user_data;
    state->running     = TRUE;
    state->thread      = NULL;

    state->thread = g_thread_new ("controller", controller_worker, NULL);
    return TRUE;
}

int
controller_start_folder (const char *folder, const ControllerJob *settings,
                         ControllerEventCb event_cb, gpointer user_data,
                         GError **error)
{
    g_return_val_if_fail (settings != NULL, -1);
    if (controller_is_running ()) {
        g_set_error_literal (error, G_FILE_ERROR, G_FILE_ERROR_AGAIN,
                             "Ya hay un procesamiento en curso.");
        return -1;
    }

    GPtrArray *files = batch_scan_folder (folder, error);
    if (files == NULL)
        return -1;
    if (files->len == 0) {
        batch_free_file_list (files);
        return 0;
    }

    /* controller_start copia las rutas antes de devolver el control. */
    ControllerJob job = *settings;
    job.files = (char **) files->pdata;
    job.n_files = (int) files->len;
    job.urls = NULL;
    job.n_urls = 0;
    gboolean started = controller_start (&job, event_cb, user_data);
    batch_free_file_list (files);
    if (!started) {
        g_set_error_literal (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                             "No se pudo iniciar el procesamiento.");
        return -1;
    }
    return job.n_files;
}

gboolean
controller_download_model (const char *model_id, ControllerEventCb event_cb,
                          gpointer user_data)
{
    controller_init ();
    if (model_id == NULL || models_find (model_id) == NULL)
        return FALSE;
    if (state->running)
        return FALSE;

    state->download_model_id = g_strdup (model_id);
    state->event_cb    = event_cb;
    state->user_data   = user_data;
    state->running     = TRUE;
    state->thread      = NULL;

    state->thread = g_thread_new ("controller-dl", controller_download_worker, NULL);
    return TRUE;
}

gboolean
controller_download_missing_models (ControllerEventCb event_cb, gpointer user_data)
{
    controller_init ();
    if (state->running)
        return FALSE;
    if (models_first_missing () == NULL)
        return FALSE; /* no hay nada que descargar */

    g_clear_pointer (&state->download_model_id, g_free);
    state->event_cb    = event_cb;
    state->user_data   = user_data;
    state->running     = TRUE;
    state->thread      = NULL;

    state->thread = g_thread_new ("controller-dl3", controller_download_missing_worker, NULL);
    return TRUE;
}

gboolean
controller_is_running (void)
{
    if (state == NULL)
        return FALSE;
    return state->running;
}

void
controller_shutdown (void)
{
    if (state == NULL)
        return;

    controller_finish_locked ();
    controller_session++;
    g_clear_pointer (&state, g_free);
}
