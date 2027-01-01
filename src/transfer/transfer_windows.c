/* [PROYECTO] Transporte HTTP de modelos y herramientas. */
#include "transfer_platform.h"

#include <glib/gstdio.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <winhttp.h>
#include <stdlib.h>
#include <wchar.h>

gboolean
transfer_http (const char *url, const char *path, GError **error)
{
    gunichar2 *uri = g_utf8_to_utf16 (url, -1, NULL, NULL, NULL);
    if (uri == NULL) {
        g_set_error_literal (error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "URL inválida");
        return FALSE;
    }

    URL_COMPONENTS parts = { .dwStructSize = sizeof parts,
                             .dwHostNameLength = (DWORD) -1,
                             .dwUrlPathLength = (DWORD) -1,
                             .dwExtraInfoLength = (DWORD) -1 };
    HINTERNET session = NULL, connection = NULL, request = NULL;
    FILE *file = NULL;
    gboolean ok = FALSE;
    DWORD status = 0, length = sizeof status;

    if (!WinHttpCrackUrl ((LPCWSTR) uri, 0, 0, &parts))
        goto failed;

    wchar_t *host = g_new0 (wchar_t, parts.dwHostNameLength + 1);
    memcpy (host, parts.lpszHostName, parts.dwHostNameLength * sizeof *host);
    session = WinHttpOpen (L"Ana-Trans/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                           WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (session != NULL)
        connection = WinHttpConnect (session, host, parts.nPort, 0);
    g_free (host);
    if (connection == NULL)
        goto failed;

    request = WinHttpOpenRequest (connection, L"GET", parts.lpszUrlPath, NULL,
                                  WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                  parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (request == NULL ||
        !WinHttpSendRequest (request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                             WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse (request, NULL) ||
        !WinHttpQueryHeaders (request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                              WINHTTP_HEADER_NAME_BY_INDEX, &status, &length,
                              WINHTTP_NO_HEADER_INDEX))
        goto failed;
    if (status != 200) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED, "Descarga fallida (HTTP %lu)", status);
        goto done;
    }

    /* WinHTTP puede entregar EOF sin error si el servidor corta la conexión. */
    wchar_t header[32];
    DWORD header_size = sizeof header;
    guint64 expected = 0, received = 0;
    gboolean has_length = WinHttpQueryHeaders (request, WINHTTP_QUERY_CONTENT_LENGTH,
                                              WINHTTP_HEADER_NAME_BY_INDEX, header,
                                              &header_size, WINHTTP_NO_HEADER_INDEX);
    if (has_length)
        expected = _wcstoui64 (header, NULL, 10);

    file = g_fopen (path, "wb");
    if (file == NULL)
        goto write_error;
    guint8 buffer[65536];
    for (;;) {
        DWORD count = 0;
        if (!WinHttpReadData (request, buffer, sizeof buffer, &count))
            goto failed;
        if (count == 0)
            break;
        if (fwrite (buffer, 1, count, file) != count)
            goto write_error;
        received += count;
    }
    if (has_length && received != expected) {
        g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                     "Descarga incompleta: %" G_GUINT64_FORMAT " de %" G_GUINT64_FORMAT " bytes",
                     received, expected);
        goto done;
    }
    ok = TRUE;
    goto done;

failed:
    g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                 "Falló la transferencia de WinHTTP (código %lu)", GetLastError ());
    goto done;

write_error:
    g_set_error (error, G_FILE_ERROR, g_file_error_from_errno (errno),
                 "No se pudo escribir %s: %s", path, g_strerror (errno));

done:
    if (file != NULL && fclose (file) != 0 && ok) {
        g_set_error (error, G_FILE_ERROR, g_file_error_from_errno (errno),
                     "No se pudo cerrar %s: %s", path, g_strerror (errno));
        ok = FALSE;
    }
    if (request != NULL)
        WinHttpCloseHandle (request);
    if (connection != NULL)
        WinHttpCloseHandle (connection);
    if (session != NULL)
        WinHttpCloseHandle (session);
    g_free (uri);
    return ok;
}
