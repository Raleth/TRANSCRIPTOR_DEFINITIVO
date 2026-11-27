# qa/tests/integration/backend/test.cmake
ana_add_test(
    NAME backend_test
    CATEGORY integration
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test.c"
        "${PROJECT_SOURCE_DIR}/src/backend.c"
    LIBRARIES PkgConfig::ANA_GTK whisper
)
