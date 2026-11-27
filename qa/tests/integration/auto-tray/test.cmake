# Las fixtures requieren POSIX o servicios de escritorio Linux.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

# qa/tests/integration/auto-tray/test.cmake
ana_add_test(
    NAME auto_tray_test
    CATEGORY integration
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test.c"
    LIBRARIES PkgConfig::ANA_GTK
    DEFINITIONS
        TRANSRIPTOR_BIN="${CMAKE_BINARY_DIR}/transcriptor"
)
