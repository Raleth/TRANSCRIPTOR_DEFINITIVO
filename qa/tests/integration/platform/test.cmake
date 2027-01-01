ana_add_test(
    NAME platform_test
    CATEGORY integration
    SOURCES "${CMAKE_CURRENT_LIST_DIR}/test.c"
    LIBRARIES ana_core
)
set_tests_properties(platform_test PROPERTIES TIMEOUT 45)

if(ana_platform STREQUAL "windows")
    ana_add_test(
        NAME pipe_test
        CATEGORY integration
        SOURCES "${CMAKE_CURRENT_LIST_DIR}/pipe_windows.c"
        LIBRARIES ana_download
    )
    set_tests_properties(pipe_test PROPERTIES TIMEOUT 30)
endif()
