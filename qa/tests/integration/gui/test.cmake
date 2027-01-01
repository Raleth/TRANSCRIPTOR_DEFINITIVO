if(ANA_TEST_GUI)
    ana_add_test(
        NAME gui_test
        CATEGORY integration
        SOURCES "${CMAKE_CURRENT_LIST_DIR}/test.c"
        LIBRARIES ana_gui
    )
    add_dependencies(gui_test transcriptor)
    set_tests_properties(gui_test PROPERTIES TIMEOUT 45 SKIP_RETURN_CODE 77
        ENVIRONMENT "TRANSCRIPTOR_LOCALEDIR=${ANA_LOCALE_DIR};G_DEBUG=fatal-criticals;ANA_TEST_APP=$<TARGET_FILE:transcriptor>")
endif()
