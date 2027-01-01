/* [PROYECTO] Proceso sin ventana y argumentos Unicode para el CRT. */
#include "launch_platform.h"

#include <windows.h>

static gunichar2 *
command_line (const char *const *argv, GError **error)
{
    /* El CRT de Windows interpreta las barras antes de comillas de forma
     * especial. Duplicarlas también al final de cada argumento entrecomillado. */
    GString *line = g_string_new (NULL);
    for (guint i = 0; argv[i] != NULL; i++) {
        if (i > 0)
            g_string_append_c (line, ' ');
        g_string_append_c (line, '"');
        guint slashes = 0;
        for (const char *p = argv[i]; ; p++) {
            if (*p == '\\') {
                slashes++;
                continue;
            }
            if (*p == '"' || *p == '\0')
                slashes = 2 * slashes + (*p == '"');
            for (guint j = 0; j < slashes; j++)
                g_string_append_c (line, '\\');
            slashes = 0;
            if (*p == '\0')
                break;
            g_string_append_c (line, *p);
        }
        g_string_append_c (line, '"');
    }
    gunichar2 *result = g_utf8_to_utf16 (line->str, -1, NULL, NULL, error);
    g_string_free (line, TRUE);
    return result;
}

gboolean
launch_execute (const char *const *argv, gboolean capture_stdout,
                gchar **output, gint *status, GError **error)
{
    GError *encoding = NULL;
    gunichar2 *line = command_line (argv, &encoding);
    if (line == NULL) {
        g_set_error (error, G_SPAWN_ERROR, G_SPAWN_ERROR_INVAL,
                     "Argumentos inválidos: %s", encoding->message);
        g_error_free (encoding);
        return FALSE;
    }

    SECURITY_ATTRIBUTES inherit = { sizeof inherit, NULL, TRUE };
    STARTUPINFOW startup = { .cb = sizeof startup, .dwFlags = STARTF_USESTDHANDLES };
    PROCESS_INFORMATION process = { 0 };
    HANDLE reader = NULL, writer = NULL, console = NULL;
    HANDLE null_device = CreateFileW (L"NUL", GENERIC_READ | GENERIC_WRITE,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    gboolean ok = FALSE;
    if (null_device == INVALID_HANDLE_VALUE ||
        !CreatePipe (&reader, &writer, &inherit, 0) ||
        !SetHandleInformation (reader, HANDLE_FLAG_INHERIT, 0))
        goto failed;

    /* Solo se captura un flujo. El progreso de yt-dlp se envía a stderr. */
    startup.hStdInput = null_device;
    startup.hStdOutput = capture_stdout ? writer : null_device;
    startup.hStdError = capture_stdout ? null_device : writer;
    if (capture_stdout) {
        HANDLE err = GetStdHandle (STD_ERROR_HANDLE);
        if (err != NULL && err != INVALID_HANDLE_VALUE &&
            DuplicateHandle (GetCurrentProcess (), err, GetCurrentProcess (),
                             &console, 0, TRUE, DUPLICATE_SAME_ACCESS))
            startup.hStdError = console;
    }

    if (!CreateProcessW (NULL, (LPWSTR) line, NULL, NULL, TRUE, CREATE_NO_WINDOW,
                         NULL, NULL, &startup, &process))
        goto failed;

    CloseHandle (process.hThread);
    CloseHandle (writer);
    writer = NULL;
    GString *buffer = g_string_new (NULL);
    char block[4096];
    DWORD count;
    DWORD read_error = ERROR_SUCCESS;
    for (;;) {
        if (!ReadFile (reader, block, sizeof block, &count, NULL)) {
            read_error = GetLastError ();
            break;
        }
        /* En una tubería, una escritura de cero bytes también devuelve
         * TRUE. El cierre del escritor se indica con ERROR_BROKEN_PIPE. */
        if (count > 0)
            g_string_append_len (buffer, block, count);
    }
    /* Al fallar la lectura se cierra el extremo local antes de esperar.
     * Así el hijo no se bloquea escribiendo en una tubería llena. */
    CloseHandle (reader);
    reader = NULL;
    DWORD exit_code;
    if (WaitForSingleObject (process.hProcess, INFINITE) != WAIT_OBJECT_0 ||
        !GetExitCodeProcess (process.hProcess, &exit_code)) {
        g_string_free (buffer, TRUE);
        goto failed;
    }
    if (read_error != ERROR_BROKEN_PIPE && read_error != ERROR_SUCCESS) {
        g_string_free (buffer, TRUE);
        SetLastError (read_error);
        goto failed;
    }
    *status = (gint) exit_code;
    *output = g_string_free (buffer, FALSE);
    ok = TRUE;
    goto done;

failed: {
    DWORD code = GetLastError ();
    GSpawnError reason = G_SPAWN_ERROR_FAILED;
    if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND)
        reason = G_SPAWN_ERROR_NOENT;
    else if (code == ERROR_ACCESS_DENIED)
        reason = G_SPAWN_ERROR_ACCES;
    g_set_error (error, G_SPAWN_ERROR, reason,
                 "No se pudo ejecutar %s (Windows %lu)", argv[0], code);
}
done:
    if (process.hProcess != NULL)
        CloseHandle (process.hProcess);
    if (console != NULL)
        CloseHandle (console);
    if (reader != NULL)
        CloseHandle (reader);
    if (writer != NULL)
        CloseHandle (writer);
    if (null_device != INVALID_HANDLE_VALUE)
        CloseHandle (null_device);
    g_free (line);
    return ok;
}
