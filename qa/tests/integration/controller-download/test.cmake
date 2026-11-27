# Las fixtures ejecutan scripts POSIX; el instalador prueba el binario Linux.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

ana_add_test(
    NAME controller_download_test
    CATEGORY integration
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test.c"
        "${PROJECT_SOURCE_DIR}/src/controller.c"
        "${PROJECT_SOURCE_DIR}/src/download.c"
        "${PROJECT_SOURCE_DIR}/src/config.c"
        "${PROJECT_SOURCE_DIR}/src/models.c"
        "${PROJECT_SOURCE_DIR}/src/process.c"
        "${PROJECT_SOURCE_DIR}/src/audio.c"
        "${PROJECT_SOURCE_DIR}/src/cleanup.c"
        "${PROJECT_SOURCE_DIR}/src/transcribe.c"
        "${PROJECT_SOURCE_DIR}/src/formats.c"
        "${PROJECT_SOURCE_DIR}/src/fmt_txt.c"
        "${PROJECT_SOURCE_DIR}/src/fmt_markdown.c"
        "${PROJECT_SOURCE_DIR}/src/fmt_latex.c"
        "${PROJECT_SOURCE_DIR}/src/fmt_docx.c"
        "${PROJECT_SOURCE_DIR}/src/fmt_pdf.c"
        "${PROJECT_SOURCE_DIR}/src/backend.c"
    LIBRARIES PkgConfig::ANA_GTK whisper libzip::zip
)
