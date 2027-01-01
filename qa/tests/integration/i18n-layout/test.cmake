# qa/tests/integration/i18n-layout/test.cmake
ana_add_test(
    NAME i18n_layout
    CATEGORY integration
    SOURCES "${CMAKE_CURRENT_LIST_DIR}/test.c"
    LIBRARIES ana_core
    DEFINITIONS
        PO_DIR="${PROJECT_SOURCE_DIR}/po"
)
set_tests_properties(i18n_layout PROPERTIES
    ENVIRONMENT "TRANSCRIPTOR_LOCALEDIR=${ANA_LOCALE_DIR}")
