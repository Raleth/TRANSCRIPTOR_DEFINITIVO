# Los presets de Ninja exportan exactamente lo que recibe el compilador.
if(CMAKE_EXPORT_COMPILE_COMMANDS)
    add_test(NAME architecture_test COMMAND "${CMAKE_COMMAND}"
        "-DROOT=${PROJECT_SOURCE_DIR}"
        "-DDB=${PROJECT_BINARY_DIR}/compile_commands.json"
        "-DPLATFORM=${ana_platform}"
        -P "${CMAKE_CURRENT_LIST_DIR}/check.cmake")
    set_tests_properties(architecture_test PROPERTIES LABELS "integration")
endif()
