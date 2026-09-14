ana_add_test(
    NAME single_instance_test
    CATEGORY integration
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test.c"
    LIBRARIES PkgConfig::GTK4
    DEFINITIONS ANATRANS_BIN="${CMAKE_BINARY_DIR}/transcriptor"
)
