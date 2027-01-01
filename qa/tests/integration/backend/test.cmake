# qa/tests/integration/backend/test.cmake
ana_add_test(
    NAME backend_test
    CATEGORY integration
    SOURCES "${CMAKE_CURRENT_LIST_DIR}/test.c"
    LIBRARIES ana_core
    DEFINITIONS
        "ANA_EXPECT_BLAS=$<BOOL:${GGML_BLAS}>"
        "ANA_EXPECT_CUDA=$<BOOL:${GGML_CUDA}>"
        "ANA_EXPECT_VULKAN=$<BOOL:${GGML_VULKAN}>"
)
