# qa/tests/integration/i18n-catalogs/test.cmake
ana_add_test(
    NAME i18n_catalogs
    CATEGORY integration
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test.c"
        "${PROJECT_SOURCE_DIR}/src/i18n.c"
    LIBRARIES PkgConfig::GTK4
    DEFINITIONS
        I18N_LOCALEDIR="${PROJECT_SOURCE_DIR}/locale"
        PO_DIR="${PROJECT_SOURCE_DIR}/po"
)
