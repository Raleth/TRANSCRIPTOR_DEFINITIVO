# qa/tests/CMakeLists.txt — descubrimiento automático de tests.
# Cada test vive en qa/tests/<categoria>/<nombre>/ con un descriptor test.cmake
# que llama a ana_add_test(). No editar este archivo al añadir tests.

option(ANA_TEST_LOCAL_IPC "Probar HTTP en loopback y el bus privado de Linux" OFF)
option(ANA_TEST_GUI "Probar apertura y cierre de GTK en una sesión gráfica" OFF)

add_executable(fake_ytdlp fixtures/fake_ytdlp.c)
target_link_libraries(fake_ytdlp PRIVATE ana_download)
function(ana_add_test)
    cmake_parse_arguments(QA "" "NAME;CATEGORY" "SOURCES;LIBRARIES;DEFINITIONS;DEPENDS" ${ARGN})

    if(NOT QA_NAME)
        message(FATAL_ERROR "ana_add_test: falta NAME")
    endif()
    if(NOT QA_CATEGORY)
        set(QA_CATEGORY "integration")
    endif()
    if(NOT QA_SOURCES)
        message(FATAL_ERROR "ana_add_test(${QA_NAME}): falta SOURCES")
    endif()

    add_executable(${QA_NAME} ${QA_SOURCES})
    target_include_directories(${QA_NAME} PRIVATE "${PROJECT_SOURCE_DIR}/src")
    if(QA_DEFINITIONS)
        target_compile_definitions(${QA_NAME} PRIVATE ${QA_DEFINITIONS})
    endif()
    if(QA_LIBRARIES)
        target_link_libraries(${QA_NAME} PRIVATE ${QA_LIBRARIES})
    endif()
    target_compile_features(${QA_NAME} PRIVATE c_std_17)

    # Todos los tests que usan i18n dependen del target i18n_mo
    if(TARGET i18n_mo)
        add_dependencies(${QA_NAME} i18n_mo)
    endif()

    if(QA_NAME STREQUAL "download_test" OR QA_NAME STREQUAL "controller_download_test")
        add_dependencies(${QA_NAME} fake_ytdlp)
        add_test(NAME ${QA_NAME} COMMAND ${QA_NAME})
        set_tests_properties(${QA_NAME} PROPERTIES ENVIRONMENT
            "ANATRANS_YTDLP_BIN=$<TARGET_FILE:fake_ytdlp>")
    else()
        add_test(NAME ${QA_NAME} COMMAND ${QA_NAME})
    endif()
    set_tests_properties(${QA_NAME} PROPERTIES LABELS "${QA_CATEGORY}")
    if(QA_DEPENDS)
        set_tests_properties(${QA_NAME} PROPERTIES DEPENDS "${QA_DEPENDS}")
    endif()
endfunction()

# Descubre descriptores: qa/tests/<cat>/<name>/test.cmake
file(GLOB_RECURSE QA_TEST_DESCRIPTORS
    CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*/test.cmake"
    "${CMAKE_CURRENT_SOURCE_DIR}/*/*/test.cmake"
)

foreach(descriptor IN LISTS QA_TEST_DESCRIPTORS)
    include("${descriptor}")
endforeach()
