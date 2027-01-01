/* [PROYECTO] Exclusión de lotes y limpieza ante señales POSIX. */
#define _POSIX_C_SOURCE 200809L
#include "cleanup_platform.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdatomic.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

struct CleanupLock {
    int fd;
    const char *dir;
    const char *marker;
    const char *document;
    const char *wav;
};

CleanupLock *
cleanup_try_lock (const char *marker, gboolean create)
{
    int flags = O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK;
    if (create)
        flags |= O_CREAT | O_EXCL;
    int fd = open (marker, flags, 0600);
    if (fd < 0)
        return NULL;

    struct stat st;
    if (fstat (fd, &st) != 0 || !S_ISREG (st.st_mode) ||
        st.st_uid != geteuid () || flock (fd, LOCK_EX | LOCK_NB) != 0) {
        close (fd);
        return NULL;
    }
    CleanupLock *lock = g_new0 (CleanupLock, 1);
    lock->fd = fd;
    return lock;
}

void
cleanup_unlock (CleanupLock *lock)
{
    close (lock->fd);
    g_free (lock);
}

static const int signals[] = { SIGINT, SIGTERM, SIGHUP };
static struct sigaction previous[G_N_ELEMENTS (signals)];
/* Un solo escritor (el hilo del lote). El manejador nunca espera, bloquea
 * ni usa GLib. Si interrumpe una actualización, queda el marcador para un
 * barrido posterior. Al retirar el puntero nadie puede leer rutas liberadas. */
_Static_assert (ATOMIC_POINTER_LOCK_FREE == 2, "Se necesita intercambio sin bloqueo");
static _Atomic (CleanupLock *) active;

static void
signal_cleanup_handler (int signum)
{
    CleanupLock *lock = atomic_exchange (&active, NULL);
    if (lock != NULL) {
        if (lock->wav != NULL && unlink (lock->wav) != 0 && errno != ENOENT)
            _exit (128 + signum);
        if (unlink (lock->document) == 0 || errno == ENOENT) {
            unlink (lock->marker);
            rmdir (lock->dir);
        }
    }
    _exit (128 + signum);
}

gboolean
cleanup_watch (CleanupLock *lock, const char *dir,
               const char *marker, const char *document)
{
    struct sigaction action = { 0 };
    action.sa_handler = signal_cleanup_handler;
    sigfillset (&action.sa_mask);
    lock->dir = dir;
    lock->marker = marker;
    lock->document = document;
    for (guint i = 0; i < G_N_ELEMENTS (signals); i++) {
        if (sigaction (signals[i], &action, &previous[i]) != 0) {
            while (i > 0) {
                i--;
                sigaction (signals[i], &previous[i], NULL);
            }
            return FALSE;
        }
    }
    atomic_store (&active, lock);
    return TRUE;
}

/* Solo se llama con la vigilancia instalada. Si otro hilo recibió ya la
 * señal y tomó el bloqueo, va a terminar el proceso con _exit. */
static CleanupLock *
take_watch (void)
{
    CleanupLock *lock;
    do {
        lock = atomic_exchange (&active, NULL);
    } while (lock == NULL);
    return lock;
}

void
cleanup_watch_file (const char *wav)
{
    CleanupLock *lock = take_watch ();
    lock->wav = wav;
    atomic_store (&active, lock);
}

void
cleanup_unwatch (void)
{
    take_watch ();
    for (guint i = 0; i < G_N_ELEMENTS (signals); i++)
        sigaction (signals[i], &previous[i], NULL);
}
