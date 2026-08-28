cmake_minimum_required(VERSION 3.25)

project(transcriptor
    VERSION 0.1.0
    DESCRIPTION "Ana-Trans: transcriptor de audio/video con GTK 4, whisper.cpp y llama.cpp"
    LANGUAGES C CXX
)

include(GNUInstallDirs)

# ---------------------------------------------------------------------------
# Estándares de lenguaje
# ---------------------------------------------------------------------------
# El proyecto utiliza C17 para los fuentes C y C++17 para los fuentes C++.
# Estos valores llegan a compile_commands.json, de modo que clangd recibe
# exactamente el mismo estándar que el compilador real.
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---------------------------------------------------------------------------
# vcpkg
# ---------------------------------------------------------------------------
# El toolchain de vcpkg (definido en CMakePresets.json) define
# VCPKG_INSTALLED_DIR y VCPKG_TARGET_TRIPLET antes de llegar a este archivo.
#
# vcpkg NO configura PKG_CONFIG_PATH automáticamente para los consumidores
# (solo lo hace internamente al compilar ports), por lo que se indica aquí
# para que GTK se resuelva desde vcpkg y no desde un GTK del sistema.
if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
    set(_VCPKG_PKG_CONFIG_DIR "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib/pkgconfig")
    if(WIN32)
        set(_PKG_CONFIG_SEP ";")
    else()
        set(_PKG_CONFIG_SEP ":")
    endif()
    set(ENV{PKG_CONFIG_PATH} "${_VCPKG_PKG_CONFIG_DIR}${_PKG_CONFIG_SEP}$ENV{PKG_CONFIG_PATH}")
endif()

# ---------------------------------------------------------------------------
# Dependencias
# ---------------------------------------------------------------------------
# GTK 4: el port de vcpkg no exporta un config de CMake, así que se detecta
# vía pkg-config. IMPORTED_TARGET expone el target PkgConfig::GTK4 con todos
# los -I/-D necesarios (incluye gtk-4.0, glib, pango, cairo, etc.).
find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK4 REQUIRED IMPORTED_TARGET gtk4)

# whisper.cpp (port vcpkg "whisper-cpp"): exporta el target IMPORTED
# "whisper", que propaga sus include dirs y enlaza ggml::ggml y ggml::ggml-base.
find_package(whisper CONFIG REQUIRED)

# llama.cpp (port vcpkg "llama-cpp"): exporta el target IMPORTED "llama",
# que propaga sus include dirs y enlaza ggml::ggml y ggml::ggml-base.
find_package(llama CONFIG REQUIRED)

# libzip: generación de documentos DOCX.
find_package(libzip CONFIG REQUIRED)

# ---------------------------------------------------------------------------
# Target principal
# ---------------------------------------------------------------------------
add_executable(transcriptor
    src/main.c
    src/gui.c
    src/batch.c
    src/config.c
    src/backend.c
    src/audio.c
    src/process.c
    src/cleanup.c
    src/controller.c
    src/models.c
    src/i18n.c
    src/transcribe.c
    src/formats.c
    src/fmt_txt.c
    src/fmt_markdown.c
    src/fmt_latex.c
    src/fmt_docx.c
    src/fmt_pdf.c
)

target_include_directories(transcriptor PRIVATE src)

# El paquete ggml exporta estas variables según las features de vcpkg usadas
# para construirlo. Se convierten en macros para que backend.c solo incluya y
# enlace las APIs realmente disponibles en el binario.
if(GGML_BLAS)
    target_compile_definitions(transcriptor PRIVATE GGML_USE_OPENBLAS)
endif()
if(GGML_CUDA)
    target_compile_definitions(transcriptor PRIVATE GGML_USE_CUDA)
endif()
if(GGML_VULKAN)
    target_compile_definitions(transcriptor PRIVATE GGML_USE_VULKAN)
endif()

# Ruta del binario ffmpeg compilado por vcpkg, para localizarlo en runtime
# (ver config_get_ffmpeg_bin en src/config.c).
if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
    target_compile_definitions(transcriptor PRIVATE
        VCPKG_FFMPEG_TOOLS_DIR="${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools/ffmpeg")
endif()

# Ruta del script de descarga de modelos (scripts/download-ggml-model.sh).
target_compile_definitions(transcriptor PRIVATE
    MODELS_SCRIPT_DIR="${CMAKE_SOURCE_DIR}/scripts")

# Internacionalización: directorio donde viven los catálogos .mo
# (compilados por scripts/build-mo.sh a partir de po/*.po, junto con sus
# metadatos de nombre y dirección).
target_compile_definitions(transcriptor PRIVATE
    I18N_LOCALEDIR="${CMAKE_SOURCE_DIR}/locale"
    I18N_INSTALL_LOCALEDIR="${CMAKE_INSTALL_FULL_DATADIR}/transcriptor/locale")

# Compila los catálogos de traducción (po/*.po -> locale/<lang>/LC_MESSAGES).
# No falla si msgfmt no está instalado: se usan los msgid (español).
add_custom_target(i18n_mo ALL
    COMMAND sh ${CMAKE_SOURCE_DIR}/scripts/build-mo.sh
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    COMMENT "Compilando catálogos de traducción (msgfmt)"
)
add_dependencies(transcriptor i18n_mo)

# El estándar queda asociado al target para que compile_commands.json
# refleje exactamente lo que se compila.
target_compile_features(transcriptor PRIVATE c_std_17)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
# i18n_layout: verifica que las traducciones no desborden el layout
# (mide el ancho de cada texto por idioma con Pango, sin ventana).
enable_testing()
add_executable(i18n_layout
    tests/i18n_layout.c
    src/i18n.c
)
target_include_directories(i18n_layout PRIVATE src)
target_compile_definitions(i18n_layout PRIVATE
    I18N_LOCALEDIR="${CMAKE_SOURCE_DIR}/locale"
    PO_DIR="${CMAKE_SOURCE_DIR}/po")
target_link_libraries(i18n_layout PRIVATE PkgConfig::GTK4)
target_compile_features(i18n_layout PRIVATE c_std_17)
add_dependencies(i18n_layout i18n_mo)
add_test(NAME i18n_layout COMMAND i18n_layout)

# i18n_catalogs: comprueba que todo .po tiene un .mo registrado y que cada
# idioma descubierto puede activarse y cambiarse en caliente.
add_executable(i18n_catalogs
    tests/i18n_catalogs.c
    src/i18n.c
)
target_include_directories(i18n_catalogs PRIVATE src)
target_compile_definitions(i18n_catalogs PRIVATE
    I18N_LOCALEDIR="${CMAKE_SOURCE_DIR}/locale"
    PO_DIR="${CMAKE_SOURCE_DIR}/po")
target_link_libraries(i18n_catalogs PRIVATE PkgConfig::GTK4)
target_compile_features(i18n_catalogs PRIVATE c_std_17)
add_dependencies(i18n_catalogs i18n_mo)
add_test(NAME i18n_catalogs COMMAND i18n_catalogs)

# backend_test: verifica la API y la política del backend sin depender de una
# GPU concreta. La disponibilidad de aceleradores se comprueba dinámicamente.
add_executable(backend_test
    tests/backend.c
    src/backend.c
)
target_include_directories(backend_test PRIVATE src)
target_link_libraries(backend_test PRIVATE PkgConfig::GTK4 whisper)
target_compile_features(backend_test PRIVATE c_std_17)
add_test(NAME backend_test COMMAND backend_test)

target_link_libraries(transcriptor
    PRIVATE
        PkgConfig::GTK4   # GTK 4
        whisper           # whisper.cpp
        llama             # llama.cpp
        libzip::zip       # DOCX
)

# Instala el binario y todos los catálogos/metadatos generados. Los recursos
# siguen siendo descubiertos dinámicamente, por lo que no hay una lista de
# idiomas que mantener en CMake.
install(TARGETS transcriptor
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY "${CMAKE_SOURCE_DIR}/locale/"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/transcriptor/locale")
