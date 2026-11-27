# qa/tests/integration/models/test.cmake
ana_add_test(
    NAME models_test
    CATEGORY integration
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test.c"
        "${PROJECT_SOURCE_DIR}/src/models.c"
    LIBRARIES PkgConfig::ANA_GTK whisper
)
