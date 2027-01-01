/* [PROYECTO] Marcador sin acceso compartido de lectura/escritura y rutas
 * UTF-16 preparadas antes de recibir una interrupción de consola. */
#include "cleanup_platform.h"

#include <windows.h>
#include <signal.h>
#include <stdlib.h>

struct CleanupLock {
    HANDLE handle;
    wchar_t *dir;
    wchar_t *marker;
    wchar_t *document;
    wchar_t *wav;
};

static wchar_t *
wide_path (const char *path)
{
    return path == NULL ? NULL : (wchar_t *) g_utf8_to_utf16 (path, -1, NULL, NULL, NULL);
}

CleanupLock *
cleanup_try_lock (const char *marker, gboolean create)
{
    wchar_t *path = wide_path (marker);
    if (path == NULL)
        return NULL;
    HANDLE handle = CreateFileW (path, GENERIC_READ | GENERIC_WRITE,
                                 FILE_SHARE_DELETE, NULL,
                                 create ? CREATE_NEW : OPEN_EXISTING,
                                 FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    g_free (path);
    if (handle == INVALID_HANDLE_VALUE)
        return NULL;
    BY_HANDLE_FILE_INFORMATION info;
    if (!GetFileInformationByHandle (handle, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))) {
        CloseHandle (handle);
        return NULL;
    }
    CleanupLock *lock = g_new0 (CleanupLock, 1);
    lock->handle = handle;
    return lock;
}

void
cleanup_unlock (CleanupLock *lock)
{
    CloseHandle (lock->handle);
    g_free (lock->dir);
    g_free (lock->marker);
    g_free (lock->document);
    g_free (lock->wav);
    g_free (lock);
}

static PVOID volatile active;
static void (*previous_int) (int);
static void (*previous_term) (int);

static void
signal_cleanup_handler (int signum)
{
    CleanupLock *lock = InterlockedExchangePointer (&active, NULL);
    if (lock != NULL) {
        /* Un WAV aún abierto por FFmpeg puede no admitir borrado. Conservar
         * entonces el marcador para que otro lote lo retire más tarde. */
        if (lock->wav != NULL && !DeleteFileW (lock->wav) &&
            GetLastError () != ERROR_FILE_NOT_FOUND)
            _exit (128 + signum);
        if (DeleteFileW (lock->document) || GetLastError () == ERROR_FILE_NOT_FOUND) {
            CloseHandle (lock->handle);
            DeleteFileW (lock->marker);
            RemoveDirectoryW (lock->dir);
        }
    }
    _exit (128 + signum);
}

gboolean
cleanup_watch (CleanupLock *lock, const char *dir,
               const char *marker, const char *document)
{
    lock->dir = wide_path (dir);
    lock->marker = wide_path (marker);
    lock->document = wide_path (document);
    if (lock->dir == NULL || lock->marker == NULL || lock->document == NULL)
        return FALSE;
    previous_int = signal (SIGINT, signal_cleanup_handler);
    if (previous_int == SIG_ERR)
        return FALSE;
    previous_term = signal (SIGTERM, signal_cleanup_handler);
    if (previous_term == SIG_ERR) {
        signal (SIGINT, previous_int);
        return FALSE;
    }
    InterlockedExchangePointer (&active, lock);
    return TRUE;
}

/* El único competidor posible es el manejador que termina con _exit.
 * No liberar rutas mientras ese hilo todavía pueda utilizarlas. */
static CleanupLock *
take_watch (void)
{
    CleanupLock *lock;
    do {
        lock = InterlockedExchangePointer (&active, NULL);
    } while (lock == NULL);
    return lock;
}

void
cleanup_watch_file (const char *wav)
{
    wchar_t *copy = wide_path (wav);
    CleanupLock *lock = take_watch ();
    wchar_t *old = lock->wav;
    lock->wav = copy;
    InterlockedExchangePointer (&active, lock);
    g_free (old);
}

void
cleanup_unwatch (void)
{
    take_watch ();
    signal (SIGINT, previous_int);
    signal (SIGTERM, previous_term);
}
