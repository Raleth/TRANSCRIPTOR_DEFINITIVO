cmake_minimum_required(VERSION 3.25)

get_filename_component(lang "${PO_FILE}" NAME_WE)
file(READ "${PO_FILE}" po)
foreach(field IN ITEMS Language X-Display-Name X-Text-Direction)
    string(REGEX MATCH "(^|\n)\"${field}: ([^\n]+)\\\\n\"" header "${po}")
    if(NOT header)
        message(FATAL_ERROR "${PO_FILE}: falta ${field} en la cabecera")
    endif()
    set("${field}" "${CMAKE_MATCH_2}")
endforeach()
if(NOT Language STREQUAL lang OR NOT X-Text-Direction MATCHES "^(ltr|rtl)$")
    message(FATAL_ERROR "${PO_FILE}: Language debe ser ${lang} y X-Text-Direction, ltr o rtl")
endif()

file(MAKE_DIRECTORY "${LOCALE_DIR}/${lang}/LC_MESSAGES")
execute_process(
    COMMAND "${MSGFMT}" -o "${LOCALE_DIR}/${lang}/LC_MESSAGES/transcriptor.mo" "${PO_FILE}"
    COMMAND_ERROR_IS_FATAL ANY)
file(WRITE "${LOCALE_DIR}/${lang}/transcriptor.lang"
    "[language]\ncode=${Language}\nname=${X-Display-Name}\ndirection=${X-Text-Direction}\n")
