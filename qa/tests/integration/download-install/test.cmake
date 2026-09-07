ana_add_test(
    NAME download_install_test
    CATEGORY integration
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test.c"
        "${PROJECT_SOURCE_DIR}/src/download.c"
        "${PROJECT_SOURCE_DIR}/src/config.c"
        "${PROJECT_SOURCE_DIR}/src/models.c"
    LIBRARIES PkgConfig::GTK4
)
