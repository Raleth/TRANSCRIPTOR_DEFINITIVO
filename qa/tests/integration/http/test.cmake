if(ANA_TEST_LOCAL_IPC)
    ana_add_test(
        NAME http_test
        CATEGORY integration
        SOURCES "${CMAKE_CURRENT_LIST_DIR}/test.c"
        LIBRARIES ana_download
    )
    set_tests_properties(http_test PROPERTIES TIMEOUT 60
        ENVIRONMENT "NO_PROXY=127.0.0.1;no_proxy=127.0.0.1")
endif()
