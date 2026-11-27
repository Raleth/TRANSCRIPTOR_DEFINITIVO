# qa/tests/integration/i18n-layout/test.cmake
ana_add_test(
    NAME i18n_layout
    CATEGORY integration
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test.c"
        "${PROJECT_SOURCE_DIR}/src/i18n.c"
    LIBRARIES PkgConfig::ANA_GTK Intl::Intl
    DEFINITIONS
        I18N_LOCALEDIR="${ANA_LOCALE_DIR}"
        PO_DIR="${PROJECT_SOURCE_DIR}/po"
)
