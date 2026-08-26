/* ============================================================================
 * backend.c — detección y selección de backends de ggml/whisper.cpp.
 *
 * [PROYECTO]    Ana-Trans: diferencia soporte compilado de disponibilidad real
 *               del driver/dispositivo y aplica la política de fallback.
 * [DEPENDENCIA] ggml, opcionalmente sus backends BLAS/CUDA/Vulkan.
 * ========================================================================== */

#include "backend.h"

/* dependencias (ggml) */
#include <ggml-backend.h>
#include <ggml-cpu.h>

#if defined(GGML_USE_OPENBLAS) || defined(GGML_USE_BLAS)
#include <ggml-blas.h>
#define ANATRANS_HAVE_OPENBLAS 1
#endif

#if defined(GGML_USE_CUDA)
#include <ggml-cuda.h>
#define ANATRANS_HAVE_CUDA 1
#endif

#if defined(GGML_USE_VULKAN)
#include <ggml-vulkan.h>
#define ANATRANS_HAVE_VULKAN 1
#endif

#include <string.h>

static GPtrArray *backend_infos = NULL;

static BackendInfo *
new_info (TranscribeBackend id, const char *name, const char *description)
{
    BackendInfo *info = g_new0 (BackendInfo, 1);
    info->id = id;
    info->name = name;
    info->description = description;
    info->status = BACKEND_STATUS_NOT_COMPILED;
    info->available = FALSE;
    return info;
}

static void
free_info (gpointer data)
{
    BackendInfo *info = data;
    if (info != NULL) {
        g_free (info->reason);
        g_free (info);
    }
}

static void
set_status (BackendInfo *info, BackendStatus status, gboolean available,
            const char *reason)
{
    info->status = status;
    info->available = available;
    g_free (info->reason);
    info->reason = g_strdup (reason);
}

static BackendInfo *
find_info (TranscribeBackend backend)
{
    if (backend_infos == NULL)
        return NULL;
    for (guint i = 0; i < backend_infos->len; i++) {
        BackendInfo *info = g_ptr_array_index (backend_infos, i);
        if (info->id == backend)
            return info;
    }
    return NULL;
}

void
backend_init (void)
{
    backend_shutdown ();
    backend_infos = g_ptr_array_new_with_free_func (free_info);

    BackendInfo *cpu = new_info (TRANSCRIBE_BACKEND_CPU,
                                 "CPU normal", "Procesamiento CPU estándar");
    set_status (cpu, BACKEND_STATUS_AVAILABLE, TRUE, "CPU disponible");
    g_ptr_array_add (backend_infos, cpu);

    BackendInfo *automatic = new_info (TRANSCRIBE_BACKEND_AUTO,
                                       "Automático",
                                       "Selecciona automáticamente el mejor backend");
    set_status (automatic, BACKEND_STATUS_AVAILABLE, TRUE,
                "selección automática");
    g_ptr_array_add (backend_infos, automatic);

    BackendInfo *blas = new_info (TRANSCRIBE_BACKEND_OPENBLAS,
                                  "CPU + OpenBLAS", "CPU acelerada mediante BLAS");
#ifdef ANATRANS_HAVE_OPENBLAS
    ggml_backend_t test = ggml_backend_blas_init ();
    if (test != NULL) {
        set_status (blas, BACKEND_STATUS_AVAILABLE, TRUE,
                    "OpenBLAS disponible");
        ggml_backend_free (test);
    } else {
        set_status (blas, BACKEND_STATUS_RUNTIME_ERROR, FALSE,
                    "OpenBLAS no pudo inicializarse");
    }
#else
    set_status (blas, BACKEND_STATUS_NOT_COMPILED, FALSE,
                "este binario no fue compilado con OpenBLAS");
#endif
    g_ptr_array_add (backend_infos, blas);

    BackendInfo *cuda = new_info (TRANSCRIBE_BACKEND_CUDA,
                                  "NVIDIA GPU (CUDA)", "Aceleración mediante CUDA/cuBLAS");
#ifdef ANATRANS_HAVE_CUDA
    int n_cuda = ggml_backend_cuda_get_device_count ();
    if (n_cuda > 0) {
        char description[256] = { 0 };
        ggml_backend_cuda_get_device_description (0, description,
                                                   sizeof description);
        set_status (cuda, BACKEND_STATUS_AVAILABLE, TRUE,
                    (description[0] != '\0') ? description
                                              : "GPU NVIDIA disponible");
    } else {
        set_status (cuda, BACKEND_STATUS_NO_DEVICE, FALSE,
                    "no se detectó una GPU NVIDIA compatible");
    }
#else
    set_status (cuda, BACKEND_STATUS_NOT_COMPILED, FALSE,
                "este binario no fue compilado con CUDA");
#endif
    g_ptr_array_add (backend_infos, cuda);

    BackendInfo *vulkan = new_info (TRANSCRIBE_BACKEND_VULKAN,
                                    "GPU (Vulkan)", "Aceleración mediante Vulkan");
#ifdef ANATRANS_HAVE_VULKAN
    int n_vk = ggml_backend_vk_get_device_count ();
    if (n_vk > 0) {
        char description[256] = { 0 };
        ggml_backend_vk_get_device_description (0, description,
                                                 sizeof description);
        set_status (vulkan, BACKEND_STATUS_AVAILABLE, TRUE,
                    (description[0] != '\0') ? description
                                              : "dispositivo Vulkan disponible");
    } else {
        set_status (vulkan, BACKEND_STATUS_NO_DEVICE, FALSE,
                    "no se detectó un dispositivo Vulkan compatible");
    }
#else
    set_status (vulkan, BACKEND_STATUS_NOT_COMPILED, FALSE,
                "este binario no fue compilado con Vulkan");
#endif
    g_ptr_array_add (backend_infos, vulkan);
}

TranscribeBackend
backend_from_string (const char *value)
{
    if (value == NULL)
        return TRANSCRIBE_BACKEND_AUTO;
    if (g_ascii_strcasecmp (value, "cpu") == 0 ||
        g_ascii_strcasecmp (value, "normal") == 0)
        return TRANSCRIBE_BACKEND_CPU;
    if (g_ascii_strcasecmp (value, "openblas") == 0 ||
        g_ascii_strcasecmp (value, "blas") == 0)
        return TRANSCRIBE_BACKEND_OPENBLAS;
    if (g_ascii_strcasecmp (value, "cuda") == 0 ||
        g_ascii_strcasecmp (value, "nvidia") == 0)
        return TRANSCRIBE_BACKEND_CUDA;
    if (g_ascii_strcasecmp (value, "vulkan") == 0)
        return TRANSCRIBE_BACKEND_VULKAN;
    return TRANSCRIBE_BACKEND_AUTO;
}

gboolean
backend_string_is_valid (const char *value)
{
    if (value == NULL || *value == '\0')
        return FALSE;
    return g_ascii_strcasecmp (value, "auto") == 0 ||
           g_ascii_strcasecmp (value, "cpu") == 0 ||
           g_ascii_strcasecmp (value, "normal") == 0 ||
           g_ascii_strcasecmp (value, "openblas") == 0 ||
           g_ascii_strcasecmp (value, "blas") == 0 ||
           g_ascii_strcasecmp (value, "cuda") == 0 ||
           g_ascii_strcasecmp (value, "nvidia") == 0 ||
           g_ascii_strcasecmp (value, "vulkan") == 0;
}

const char *
backend_to_string (TranscribeBackend backend)
{
    switch (backend) {
    case TRANSCRIBE_BACKEND_CPU:     return "cpu";
    case TRANSCRIBE_BACKEND_OPENBLAS:return "openblas";
    case TRANSCRIBE_BACKEND_CUDA:    return "cuda";
    case TRANSCRIBE_BACKEND_VULKAN:  return "vulkan";
    case TRANSCRIBE_BACKEND_AUTO:    return "auto";
    }
    return "auto";
}

const char *
backend_name (TranscribeBackend backend)
{
    BackendInfo *info = find_info (backend);
    return (info != NULL) ? info->name : "Automático";
}

const char *
backend_description (TranscribeBackend backend)
{
    BackendInfo *info = find_info (backend);
    return (info != NULL) ? info->description : "Selecciona automáticamente el mejor backend";
}

const GPtrArray *
backend_list (void)
{
    return backend_infos;
}

const BackendInfo *
backend_info (TranscribeBackend backend)
{
    return find_info (backend);
}

gboolean
backend_is_available (TranscribeBackend backend)
{
    BackendInfo *info = find_info (backend);
    return info != NULL && info->available;
}

const char *
backend_unavailable_reason (TranscribeBackend backend)
{
    BackendInfo *info = find_info (backend);
    return (info != NULL && info->reason != NULL) ? info->reason : "backend no disponible";
}

TranscribeBackend
backend_resolve (TranscribeBackend requested)
{
    if (requested != TRANSCRIBE_BACKEND_AUTO &&
        backend_is_available (requested))
        return requested;

    /* Política automática: CUDA, Vulkan, OpenBLAS y CPU. */
    if (requested == TRANSCRIBE_BACKEND_AUTO) {
        if (backend_is_available (TRANSCRIBE_BACKEND_CUDA))
            return TRANSCRIBE_BACKEND_CUDA;
        if (backend_is_available (TRANSCRIBE_BACKEND_VULKAN))
            return TRANSCRIBE_BACKEND_VULKAN;
        if (backend_is_available (TRANSCRIBE_BACKEND_OPENBLAS))
            return TRANSCRIBE_BACKEND_OPENBLAS;
    }
    return TRANSCRIBE_BACKEND_CPU;
}

void
backend_shutdown (void)
{
    g_clear_pointer (&backend_infos, g_ptr_array_unref);
}