/* [PROYECTO] Una escritura vacía en una tubería anónima de Win32 no
 * significa EOF. Comprobar también que se drena antes de esperar al hijo. */
#include "launch.h"
#include "resources/resources_platform.h"

#include <string.h>
#include <windows.h>

#define PAYLOAD_SIZE 65536

static int
write_blocks (void)
{
    HANDLE output = GetStdHandle (STD_OUTPUT_HANDLE);
    char block[PAYLOAD_SIZE];
    memset (block, 'x', sizeof block);
    DWORD sent;
    for (int i = 0; i < 2; i++) {
        if (!WriteFile (output, block, 0, &sent, NULL) || sent != 0)
            return 1;
        if (!WriteFile (output, block, sizeof block, &sent, NULL) || sent != sizeof block)
            return 2;
    }
    return 0;
}

int
main (int argc, char **argv)
{
    if (argc == 2 && strcmp (argv[1], "--write") == 0)
        return write_blocks ();

    gchar *exe = resources_executable_path ();
    const char *args[] = { exe, "--write", NULL };
    GError *error = NULL;
    gint status;
    gchar *output = NULL;
    g_assert_true (launch_tool (args, TRUE, &output, &status, &error));
    g_assert_no_error (error);
    g_assert_cmpint (status, ==, 0);
    g_assert_cmpuint (strlen (output), ==, 2 * PAYLOAD_SIZE);
    g_assert_cmpuint (strspn (output, "x"), ==, 2 * PAYLOAD_SIZE);
    g_free (output);
    g_free (exe);
    return 0;
}
