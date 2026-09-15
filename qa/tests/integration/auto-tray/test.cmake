# qa/tests/integration/auto-tray/test.cmake
ana_add_test(
    NAME auto_tray_test
    CATEGORY integration
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test.c"
    LIBRARIES PkgConfig::GTK4
    DEFINITIONS
        TRANSRIPTOR_BIN="${CMAKE_BINARY_DIR}/transcriptor"
)
