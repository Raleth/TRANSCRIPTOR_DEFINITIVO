# qa/tests/integration/i18n-catalogs/test.cmake
ana_add_test(
    NAME i18n_catalogs
    CATEGORY integration
    SOURCES "${CMAKE_CURRENT_LIST_DIR}/test.c"
    LIBRARIES ana_core
    DEFINITIONS
        I18N_LOCALEDIR="${ANA_LOCALE_DIR}"
        PO_DIR="${PROJECT_SOURCE_DIR}/po"
)
set_tests_properties(i18n_catalogs PROPERTIES
    ENVIRONMENT "TRANSCRIPTOR_LOCALEDIR=${ANA_LOCALE_DIR}")
