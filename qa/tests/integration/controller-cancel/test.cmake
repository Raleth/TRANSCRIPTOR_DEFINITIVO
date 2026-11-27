# Las fixtures requieren POSIX o servicios de escritorio Linux.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

# qa/tests/integration/controller-cancel/test.cmake
ana_add_test(
    NAME controller_cancel_test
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
