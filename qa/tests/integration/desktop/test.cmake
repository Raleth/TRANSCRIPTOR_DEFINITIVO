if(ANA_TEST_LOCAL_IPC AND ana_platform STREQUAL "linux")
    find_program(ANA_DBUS_DAEMON dbus-daemon REQUIRED)
    ana_add_test(
        NAME desktop_test
        CATEGORY integration
        SOURCES "${CMAKE_CURRENT_LIST_DIR}/test_linux.c"
        LIBRARIES ana_download
    )
    add_dependencies(desktop_test transcriptor)
    set_tests_properties(desktop_test PROPERTIES TIMEOUT 45
        ENVIRONMENT "ANA_TEST_APP=$<TARGET_FILE:transcriptor>;G_TEST_DBUS_DAEMON=${ANA_DBUS_DAEMON}")
endif()
