# Las fixtures requieren POSIX o servicios de escritorio Linux.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

ana_add_test(
    NAME menu_e2e_test
    CATEGORY integration
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test.c"
        "${PROJECT_SOURCE_DIR}/src/batch.c"
    LIBRARIES PkgConfig::ANA_GTK
    DEFINITIONS ANATRANS_BIN="${CMAKE_BINARY_DIR}/transcriptor"
)
