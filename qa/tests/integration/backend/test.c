/* ============================================================================
 * tests/backend.c — pruebas de la selección y representación de backends.
 *
 * Las pruebas no suponen que haya GPU, OpenBLAS o Vulkan instalados: solo
 * verifican invariantes comunes y el estado que detecta backend_init().
 * ========================================================================== */

#include "backend.h"

#include <glib.h>
#if ANA_EXPECT_BLAS
#include <ggml.h>
#include <ggml-backend.h>
#include <ggml-blas.h>
#include <ggml-alloc.h>

#include <math.h>
#endif

static void
test_backend_strings (void)
{
    g_assert_cmpint (backend_from_string ("auto"), ==, TRANSCRIBE_BACKEND_AUTO);
    g_assert_cmpint (backend_from_string ("CPU"), ==, TRANSCRIBE_BACKEND_CPU);
    g_assert_cmpint (backend_from_string ("normal"), ==, TRANSCRIBE_BACKEND_CPU);
    g_assert_cmpint (backend_from_string ("blas"), ==, TRANSCRIBE_BACKEND_OPENBLAS);
    g_assert_cmpint (backend_from_string ("nvidia"), ==, TRANSCRIBE_BACKEND_CUDA);
    g_assert_cmpint (backend_from_string ("vulkan"), ==, TRANSCRIBE_BACKEND_VULKAN);

    g_assert_cmpstr (backend_to_string (TRANSCRIBE_BACKEND_AUTO), ==, "auto");
    g_assert_cmpstr (backend_to_string (TRANSCRIBE_BACKEND_CPU), ==, "cpu");
    g_assert_cmpstr (backend_to_string (TRANSCRIBE_BACKEND_OPENBLAS), ==, "openblas");
    g_assert_cmpstr (backend_to_string (TRANSCRIBE_BACKEND_CUDA), ==, "cuda");
    g_assert_cmpstr (backend_to_string (TRANSCRIBE_BACKEND_VULKAN), ==, "vulkan");

    g_assert_true (backend_string_is_valid ("auto"));
    g_assert_true (backend_string_is_valid ("NVIDIA"));
    g_assert_false (backend_string_is_valid ("unknown"));
    g_assert_false (backend_string_is_valid (""));
}

static void
test_backend_detection (void)
{
    backend_init ();

    const GPtrArray *list = backend_list ();
    g_assert_nonnull (list);
    g_assert_cmpuint (list->len, ==, 5);
    g_assert_true (backend_is_available (TRANSCRIBE_BACKEND_CPU));
    g_assert_true (backend_is_available (TRANSCRIBE_BACKEND_AUTO));
    g_assert_cmpint (backend_info (TRANSCRIBE_BACKEND_OPENBLAS)->status != BACKEND_STATUS_NOT_COMPILED,
                     ==, ANA_EXPECT_BLAS);
    g_assert_cmpint (backend_info (TRANSCRIBE_BACKEND_CUDA)->status != BACKEND_STATUS_NOT_COMPILED,
                     ==, ANA_EXPECT_CUDA);
    g_assert_cmpint (backend_info (TRANSCRIBE_BACKEND_VULKAN)->status != BACKEND_STATUS_NOT_COMPILED,
                     ==, ANA_EXPECT_VULKAN);

    TranscribeBackend resolved = backend_resolve (TRANSCRIBE_BACKEND_AUTO);
    g_assert_true (backend_is_available (resolved));
    if (backend_is_available (TRANSCRIBE_BACKEND_CUDA))
        g_assert_cmpint (resolved, ==, TRANSCRIBE_BACKEND_CUDA);
    else if (backend_is_available (TRANSCRIBE_BACKEND_VULKAN))
        g_assert_cmpint (resolved, ==, TRANSCRIBE_BACKEND_VULKAN);
    else if (backend_is_available (TRANSCRIBE_BACKEND_OPENBLAS))
        g_assert_cmpint (resolved, ==, TRANSCRIBE_BACKEND_OPENBLAS);
    else
        g_assert_cmpint (resolved, ==, TRANSCRIBE_BACKEND_CPU);

    g_assert_nonnull (backend_info (TRANSCRIBE_BACKEND_AUTO));
    g_assert_nonnull (backend_description (TRANSCRIBE_BACKEND_AUTO));

    backend_shutdown ();
}

#if ANA_EXPECT_BLAS
static void
test_openblas_matmul (void)
{
    ggml_backend_t blas = ggml_backend_blas_init ();
    if (blas == NULL) {
        g_test_skip ("OpenBLAS no está disponible en este entorno");
        return;
    }

    g_assert_true (ggml_backend_is_blas (blas));
    g_assert_cmpstr (ggml_backend_name (blas), ==, "BLAS");

    /* A [K x N] · B [K x M] = C [N x M]. Las dimensiones evitan que esta
     * prueba se reduzca a una operación trivial que no pase por BLAS. */
    const int64_t k = 128;
    const int64_t n = 96;
    const int64_t m = 80;
    const size_t context_size = 16 * 1024 * 1024;
    struct ggml_init_params params = {
        .mem_size   = context_size,
        .mem_buffer = NULL,
        .no_alloc   = true,
    };
    struct ggml_context *ctx = ggml_init (params);
    g_assert_nonnull (ctx);

    struct ggml_tensor *a = ggml_new_tensor_2d (ctx, GGML_TYPE_F32, k, n);
    struct ggml_tensor *b = ggml_new_tensor_2d (ctx, GGML_TYPE_F32, k, m);
    struct ggml_tensor *c = ggml_mul_mat (ctx, a, b);
    g_assert_nonnull (a);
    g_assert_nonnull (b);
    g_assert_nonnull (c);

    float *a_data = g_new (float, (gsize) k * (gsize) n);
    float *b_data = g_new (float, (gsize) k * (gsize) m);
    for (int64_t j = 0; j < n; j++)
        for (int64_t i = 0; i < k; i++)
            a_data[j * k + i] = (float) ((i + 3 * j) % 17) * 0.125f;
    for (int64_t j = 0; j < m; j++)
        for (int64_t i = 0; i < k; i++)
            b_data[j * k + i] = (float) ((2 * i + j) % 13) * 0.0625f;

    ggml_backend_buffer_t buffer = ggml_backend_alloc_ctx_tensors (ctx, blas);
    g_assert_nonnull (buffer);
    ggml_backend_tensor_set (a, a_data, 0, (size_t) k * (size_t) n * sizeof (float));
    ggml_backend_tensor_set (b, b_data, 0, (size_t) k * (size_t) m * sizeof (float));

    struct ggml_cgraph *graph = ggml_new_graph (ctx);
    g_assert_nonnull (graph);
    ggml_build_forward_expand (graph, c);

    gint64 started = g_get_monotonic_time ();
    enum ggml_status status = ggml_backend_graph_compute (blas, graph);
    double elapsed = (g_get_monotonic_time () - started) / (double) G_USEC_PER_SEC;
    g_assert_cmpint (status, ==, GGML_STATUS_SUCCESS);

    float *result = g_new (float, (gsize) n * (gsize) m);
    ggml_backend_tensor_get (c, result, 0, (size_t) n * (size_t) m * sizeof (float));

    for (int64_t j = 0; j < m; j++) {
        for (int64_t i = 0; i < n; i++) {
            float expected = 0.0f;
            for (int64_t x = 0; x < k; x++)
                expected += a_data[i * k + x] * b_data[j * k + x];
            g_assert_true (fabsf (result[j * n + i] - expected) < 1e-3f);
        }
    }

    g_test_message ("OpenBLAS backend=%s, operación=matmul, tiempo=%.6f s",
                    ggml_backend_name (blas), elapsed);

    g_free (result);
    g_free (a_data);
    g_free (b_data);
    ggml_backend_buffer_free (buffer);
    ggml_free (ctx);
    ggml_backend_free (blas);
}
#endif

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/backend/strings", test_backend_strings);
    g_test_add_func ("/backend/detection", test_backend_detection);
#if ANA_EXPECT_BLAS
    g_test_add_func ("/backend/openblas/matmul", test_openblas_matmul);
#endif
    return g_test_run ();
}
