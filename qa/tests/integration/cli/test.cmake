ana_add_test(
    NAME cli_test
    CATEGORY integration
    SOURCES "${CMAKE_CURRENT_LIST_DIR}/test.c"
    LIBRARIES ana_download
)
add_dependencies(cli_test transcriptor)
set_tests_properties(cli_test PROPERTIES TIMEOUT 60
    ENVIRONMENT "ANA_TEST_APP=$<TARGET_FILE:transcriptor>")
