ana_add_test(
    NAME menu_e2e_test
    CATEGORY integration
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test.c"
        "${PROJECT_SOURCE_DIR}/src/batch.c"
    LIBRARIES PkgConfig::GTK4
    DEFINITIONS ANATRANS_BIN="${CMAKE_BINARY_DIR}/transcriptor"
)
