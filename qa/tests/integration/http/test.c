/* [PROYECTO] Servidor efímero limitado a loopback. Prueba el transporte
 * real, incluida una respuesta 200 cortada antes de Content-Length. */
#include "transfer.h"

#include <gio/gio.h>
#include <glib/gstdio.h>
#include <string.h>

typedef struct {
    GSocket *listener;
    const char *response;
} Reply;

static gpointer
serve (gpointer data)
{
    Reply *reply = data;
    GError *error = NULL;
    GSocket *peer = g_socket_accept (reply->listener, NULL, &error);
    g_assert_no_error (error);
    g_socket_set_timeout (peer, 10);
    GSocketConnection *connection = g_socket_connection_factory_create_connection (peer);
    GIOStream *stream = G_IO_STREAM (connection);
    GDataInputStream *input = g_data_input_stream_new (g_io_stream_get_input_stream (stream));
    g_data_input_stream_set_newline_type (input, G_DATA_STREAM_NEWLINE_TYPE_CR_LF);
    gchar *line = g_data_input_stream_read_line (input, NULL, NULL, &error);
    g_assert_no_error (error);
    g_assert_nonnull (line);
    g_assert_true (g_str_has_prefix (line, "GET /datos?prueba=1 "));
    while (*line != '\0') {
        g_free (line);
        line = g_data_input_stream_read_line (input, NULL, NULL, &error);
        g_assert_no_error (error);
        g_assert_nonnull (line);
    }
    g_free (line);
    g_assert_true (g_output_stream_write_all (g_io_stream_get_output_stream (stream),
                                              reply->response, strlen (reply->response),
                                              NULL, NULL, &error));
    g_assert_no_error (error);
    g_io_stream_close (stream, NULL, NULL);
    g_object_unref (input);
    g_object_unref (connection);
    g_object_unref (peer);
    return NULL;
}

int
main (void)
{
    GError *error = NULL;
    GSocket *listener = g_socket_new (G_SOCKET_FAMILY_IPV4, G_SOCKET_TYPE_STREAM,
                                     G_SOCKET_PROTOCOL_TCP, &error);
    g_assert_no_error (error);
    GInetAddress *ip = g_inet_address_new_loopback (G_SOCKET_FAMILY_IPV4);
    GSocketAddress *address = g_inet_socket_address_new (ip, 0);
    g_assert_true (g_socket_bind (listener, address, FALSE, &error));
    g_assert_no_error (error);
    g_object_unref (address);
    g_object_unref (ip);
    g_socket_set_timeout (listener, 10);
    g_assert_true (g_socket_listen (listener, &error));
    g_assert_no_error (error);
    address = g_socket_get_local_address (listener, &error);
    g_assert_no_error (error);
    guint port = g_inet_socket_address_get_port (G_INET_SOCKET_ADDRESS (address));
    g_object_unref (address);
    gchar *url = g_strdup_printf ("http://127.0.0.1:%u/datos?prueba=1", port);
    gchar *dir = g_dir_make_tmp ("ana-http-XXXXXX", &error);
    g_assert_no_error (error);
    gchar *dest = g_build_filename (dir, "Modelo ñ 東京.bin", NULL);
    const char *responses[] = {
        "HTTP/1.1 200 OK\r\nContent-Length: 1000\r\nConnection: close\r\n\r\ncorte",
        "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
        "HTTP/1.1 200 OK\r\nContent-Length: 3\r\nConnection: close\r\n\r\nabc"
    };
    for (guint i = 0; i < G_N_ELEMENTS (responses); i++) {
        Reply reply = { listener, responses[i] };
        GThread *thread = g_thread_new ("http", serve, &reply);
        gchar *tmp = transfer_temporary (dest, &error);
        g_assert_no_error (error);
        gboolean ok = transfer_fetch (url, tmp, &error);
        g_thread_join (thread);
        if (i < 2) {
            g_assert_false (ok);
            g_assert_cmpuint (error->domain, ==, G_FILE_ERROR);
            g_clear_error (&error);
            g_assert_false (g_file_test (dest, G_FILE_TEST_EXISTS));
            g_remove (tmp);
        } else {
            g_assert_no_error (error);
            g_assert_true (ok);
            gchar *hash = g_compute_checksum_for_string (G_CHECKSUM_SHA256, "abc", -1);
            g_assert_true (transfer_verify (tmp, hash, &error));
            g_assert_true (transfer_install (tmp, dest, &error));
            g_assert_no_error (error);
            g_free (hash);
        }
        g_free (tmp);
    }
    g_object_unref (listener);
    g_assert_cmpint (g_remove (dest), ==, 0);
    g_assert_cmpint (g_rmdir (dir), ==, 0);
    g_free (dest);
    g_free (dir);
    g_free (url);
    return 0;
}
