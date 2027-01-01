# Los presets delegan en vcpkg antes de que project() detecte el compilador.
# VCPKG_ROOT se conserva también cuando CMake configura proyectos try_compile.
if(NOT VCPKG_ROOT)
    if(NOT "$ENV{VCPKG_ROOT}" STREQUAL "")
        set(VCPKG_ROOT "$ENV{VCPKG_ROOT}")
    else()
        set(VCPKG_ROOT "${CMAKE_CURRENT_LIST_DIR}/../vcpkg")
    endif()
endif()

if(CMAKE_HOST_WIN32)
    cmake_path(CONVERT "${VCPKG_ROOT}" TO_CMAKE_PATH_LIST VCPKG_ROOT)
endif()
if(NOT IS_ABSOLUTE "${VCPKG_ROOT}")
    message(FATAL_ERROR "VCPKG_ROOT debe ser una ruta absoluta: ${VCPKG_ROOT}")
endif()
cmake_path(NORMAL_PATH VCPKG_ROOT)
set(vcpkg_toolchain "${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")
if(NOT EXISTS "${vcpkg_toolchain}")
    message(FATAL_ERROR
        "No se encontró el toolchain de vcpkg en ${vcpkg_toolchain}. "
        "Clona vcpkg en el repositorio o define VCPKG_ROOT según README.es.md.")
endif()
set(VCPKG_ROOT "${VCPKG_ROOT}" CACHE PATH "Directorio de vcpkg")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES VCPKG_ROOT)
include("${vcpkg_toolchain}")
