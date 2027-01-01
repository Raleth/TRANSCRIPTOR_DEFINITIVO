ana_add_test(
    NAME download_install_test
    CATEGORY integration
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test.c"
    LIBRARIES ana_download
    DEFINITIONS ${ana_tool_definitions}
)
