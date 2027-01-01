ana_add_test(
    NAME portability_test
    CATEGORY integration
    SOURCES "${CMAKE_CURRENT_LIST_DIR}/test.c"
    LIBRARIES ana_core
)
