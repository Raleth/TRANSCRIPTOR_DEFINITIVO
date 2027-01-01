cmake_minimum_required(VERSION 3.25)

get_property(ana_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(ana_multi_config)
    message(FATAL_ERROR
        "Usa un generador de configuración única, como Ninja, y selecciona Debug o Release con CMAKE_BUILD_TYPE.")
endif()

project(transcriptor
    VERSION 0.1.0
    DESCRIPTION "Ana-Trans: transcriptor de audio/video con GTK 4, whisper.cpp y llama.cpp"
    LANGUAGES C CXX
)

include(GNUInstallDirs)

# Selección por sistema de destino. El host solo determina las herramientas
# que se ejecutan durante la compilación (p. ej., msgfmt).
if(WIN32)
    set(ana_platform windows)
    set(ana_ytdlp_asset "yt-dlp.exe")
    set(ana_tool_mode 0600) # g_chmod elimina el atributo de solo lectura
    set(ana_ffmpeg_resource "ffmpeg/ffmpeg.exe")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(ana_platform linux)
    set(ana_ytdlp_asset "yt-dlp_linux")
    set(ana_tool_mode 0755)
    set(ana_ffmpeg_resource "")
else()
    message(FATAL_ERROR "Sistema operativo no soportado: ${CMAKE_SYSTEM_NAME}")
endif()

if(MSVC)
    add_compile_options(/utf-8)
endif()

# GNU ld puede escribir rutas con espacios sin escaparlas en sus depfiles.
# CMake sigue las bibliotecas enlazadas en el grafo generado.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT DEFINED CMAKE_LINK_DEPENDS_USE_LINKER
   AND "${CMAKE_SOURCE_DIR};${CMAKE_BINARY_DIR};${VCPKG_INSTALLED_DIR}" MATCHES " ")
    set(CMAKE_LINK_DEPENDS_USE_LINKER FALSE)
endif()

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Los .pc de vcpkg separan las bibliotecas de Debug y Release. En Linux se
# conservan las rutas normales de pkg-config para las dependencias X11 del sistema.
if(VCPKG_INSTALLED_DIR AND VCPKG_TARGET_TRIPLET)
    set(ana_vcpkg_target "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
    set(ana_vcpkg_host "${VCPKG_INSTALLED_DIR}/${VCPKG_HOST_TRIPLET}")
    if(NOT VCPKG_HOST_TRIPLET)
        set(ana_vcpkg_host "${ana_vcpkg_target}")
    endif()
    set(ana_vcpkg_lib "${ana_vcpkg_target}/lib")
    string(TOUPPER "${CMAKE_BUILD_TYPE}" ana_build_type)
    if(ana_build_type STREQUAL "DEBUG")
        set(ana_vcpkg_lib "${ana_vcpkg_target}/debug/lib")
    endif()
    if(NOT EXISTS "${ana_vcpkg_lib}/pkgconfig/gtk4.pc")
        message(FATAL_ERROR "Falta gtk4.pc de vcpkg en ${ana_vcpkg_lib}/pkgconfig. Revisa el triplet y el registro de instalación.")
    endif()
    set(ana_saved_pc_path "$ENV{PKG_CONFIG_PATH}")
    set(ENV{PKG_CONFIG_PATH} "${ana_vcpkg_lib}/pkgconfig")
endif()

if(ana_vcpkg_host AND NOT PKG_CONFIG_EXECUTABLE)
    find_program(PKG_CONFIG_EXECUTABLE NAMES pkgconf
        PATHS "${ana_vcpkg_host}/tools/pkgconf" NO_DEFAULT_PATH)
endif()
find_package(PkgConfig REQUIRED)
pkg_check_modules(ANA_GTK REQUIRED IMPORTED_TARGET
    NO_CMAKE_PATH NO_CMAKE_ENVIRONMENT_PATH
    gtk4>=4.10 glib-2.0 gio-2.0 cairo-pdf pangocairo)
if(ana_vcpkg_target)
    set(ENV{PKG_CONFIG_PATH} "${ana_saved_pc_path}")
endif()

find_package(whisper CONFIG REQUIRED)
find_package(llama CONFIG REQUIRED)
find_package(libzip CONFIG REQUIRED)
find_package(Intl REQUIRED)

# Herramienta del host: el port gettext[tools] la instala en modo manifiesto.
if(ana_vcpkg_host)
    set(ana_gettext_dir "${ana_vcpkg_host}/tools/gettext/bin")
endif()
find_program(ANA_MSGFMT NAMES msgfmt HINTS ${ana_gettext_dir})
if(NOT ANA_MSGFMT)
    message(FATAL_ERROR "No se encontró msgfmt. Instala GNU gettext o usa el preset con vcpkg.")
endif()

# Lista cerrada de módulos. No se descubren fuentes C mediante glob.
add_library(ana_download STATIC
    src/config.c
    src/download.c
    src/models.c
    src/transfer.c
    src/launch.c
    src/resource_path.c
)
target_sources(ana_download PRIVATE
    src/app/arguments_${ana_platform}.c
    src/transfer/transfer_${ana_platform}.c
    src/launch/launch_${ana_platform}.c
    src/resources/resources_${ana_platform}.c
)
target_include_directories(ana_download PUBLIC src)
target_link_libraries(ana_download PUBLIC PkgConfig::ANA_GTK)
if(WIN32)
    target_link_libraries(ana_download PRIVATE winhttp)
endif()
set(ana_tool_definitions
    YTDLP_ASSET="${ana_ytdlp_asset}"
    ANA_TOOL_MODE=${ana_tool_mode})
target_compile_definitions(ana_download PRIVATE
    ${ana_tool_definitions}
    YTDLP_TOOL_NAME="yt-dlp${CMAKE_EXECUTABLE_SUFFIX}"
    FFMPEG_TOOL_NAME="ffmpeg${CMAKE_EXECUTABLE_SUFFIX}"
    ANA_FFMPEG_RESOURCE="${ana_ffmpeg_resource}"
)

# Una sola compilación del motor, compartida por la aplicación y CTest.
add_library(ana_core STATIC
    src/batch.c
    src/backend.c
    src/audio.c
    src/process.c
    src/cleanup.c
    src/controller.c
    src/i18n.c
    src/transcribe.c
    src/formats.c
    src/fmt_txt.c
    src/fmt_markdown.c
    src/fmt_latex.c
    src/fmt_docx.c
    src/fmt_pdf.c
)

target_sources(ana_core PRIVATE
    src/i18n/i18n_${ana_platform}.c
    src/cleanup/cleanup_${ana_platform}.c
)
target_link_libraries(ana_core PUBLIC ana_download whisper libzip::zip Intl::Intl)
add_library(ana_gui STATIC src/gui.c)
target_sources(ana_gui PRIVATE src/app/desktop_${ana_platform}.c)
target_link_libraries(ana_gui PUBLIC ana_core)
if(WIN32)
    target_link_libraries(ana_gui PRIVATE user32)
endif()
add_executable(transcriptor src/main.c)
target_sources(transcriptor PRIVATE src/app/app_${ana_platform}.c)
target_link_libraries(transcriptor PRIVATE ana_gui llama)

# El paquete ggml exporta estas variables según las features de vcpkg usadas
# para construirlo. Se convierten en macros para que backend.c solo incluya y
# enlace las APIs realmente disponibles en el binario.
if(GGML_BLAS)
    target_compile_definitions(ana_core PRIVATE GGML_USE_OPENBLAS)
endif()
if(GGML_CUDA)
    target_compile_definitions(ana_core PRIVATE GGML_USE_CUDA)
endif()
if(GGML_VULKAN)
    target_compile_definitions(ana_core PRIVATE GGML_USE_VULKAN)
endif()

if(ana_vcpkg_target)
    target_compile_definitions(ana_download PRIVATE
        VCPKG_FFMPEG_TOOLS_DIR="${ana_vcpkg_target}/tools/ffmpeg")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # La instalación local comparte las bibliotecas del árbol de vcpkg.
        set_property(TARGET transcriptor PROPERTY INSTALL_RPATH "${ana_vcpkg_lib}")
    endif()
endif()

# La build y la instalación incluyen sus propios recursos.
set(ana_data_dir "${CMAKE_CURRENT_BINARY_DIR}/share/transcriptor")
set(ana_install_data_dir "${CMAKE_INSTALL_DATADIR}/transcriptor")
file(RELATIVE_PATH ana_install_data_from_bin
    "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_DATADIR}/transcriptor")
target_compile_definitions(ana_download PRIVATE
    ANATRANS_INSTALL_DATA_FROM_BIN="${ana_install_data_from_bin}")

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    configure_file(scripts/download-ggml-model.sh
        "${ana_data_dir}/download-ggml-model.sh" COPYONLY)
endif()

set(ANA_LOCALE_DIR "${ana_data_dir}/locale")
file(GLOB ana_catalogs CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/po/*.po")
set(ana_catalog_outputs)
foreach(po IN LISTS ana_catalogs)
    get_filename_component(lang "${po}" NAME_WE)
    set(mo "${ANA_LOCALE_DIR}/${lang}/LC_MESSAGES/transcriptor.mo")
    set(metadata "${ANA_LOCALE_DIR}/${lang}/transcriptor.lang")
    add_custom_command(
        OUTPUT "${mo}" "${metadata}"
        COMMAND "${CMAKE_COMMAND}" "-DPO_FILE=${po}" "-DLOCALE_DIR=${ANA_LOCALE_DIR}"
            "-DMSGFMT=${ANA_MSGFMT}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/BuildCatalog.cmake"
        DEPENDS "${po}" "${ANA_MSGFMT}" cmake/BuildCatalog.cmake
        COMMENT "Compilando catálogo ${lang}"
        VERBATIM)
    list(APPEND ana_catalog_outputs "${mo}" "${metadata}")
    install(FILES "${mo}" DESTINATION "${ana_install_data_dir}/locale/${lang}/LC_MESSAGES")
    install(FILES "${metadata}" DESTINATION "${ana_install_data_dir}/locale/${lang}")
endforeach()
# Al eliminar un PO, retira únicamente su catálogo y sus metadatos generados.
file(GLOB ana_built_catalogs
    "${ANA_LOCALE_DIR}/*/LC_MESSAGES/transcriptor.mo"
    "${ANA_LOCALE_DIR}/*/transcriptor.lang")
list(REMOVE_ITEM ana_built_catalogs ${ana_catalog_outputs})
if(ana_built_catalogs)
    file(REMOVE ${ana_built_catalogs})
endif()
add_custom_target(i18n_mo DEPENDS ${ana_catalog_outputs})
add_dependencies(transcriptor i18n_mo)

# Los paquetes de vcpkg exportan bibliotecas C++ incluso si la app se escribe en C.
set_property(TARGET transcriptor PROPERTY LINKER_LANGUAGE CXX)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(qa/tests)
endif()

install(TARGETS transcriptor RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
if(WIN32 AND ana_vcpkg_target)
    # vcpkg copia las DLL de ejecución junto al ejecutable al enlazarlo.
    install(CODE "
        file(GLOB runtime_dlls \"$<TARGET_FILE_DIR:transcriptor>/*.dll\")
        file(INSTALL DESTINATION \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}\"
            TYPE FILE FILES \${runtime_dlls})")
    install(DIRECTORY "${ana_vcpkg_target}/tools/ffmpeg/"
        DESTINATION "${ana_install_data_dir}/ffmpeg")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    install(PROGRAMS scripts/download-ggml-model.sh DESTINATION "${ana_install_data_dir}")
    # [PROYECTO] Menú contextual de freedesktop.
    install(FILES data/anatrans.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
endif()
