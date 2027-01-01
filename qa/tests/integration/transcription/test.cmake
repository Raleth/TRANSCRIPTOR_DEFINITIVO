# Prueba con material local del desarrollador. No descargar modelos ni audio.
set(ANA_TEST_AUDIO "" CACHE FILEPATH "WAV de voz corta para la prueba de transcripción")
set(ANA_TEST_MODEL "" CACHE FILEPATH "Modelo Whisper local para la prueba de transcripción")
set(ANA_TEST_VAD "" CACHE FILEPATH "Modelo Silero opcional para la prueba de transcripción")
if(ANA_TEST_AUDIO OR ANA_TEST_MODEL OR ANA_TEST_VAD)
    if(NOT EXISTS "${ANA_TEST_AUDIO}" OR NOT EXISTS "${ANA_TEST_MODEL}"
       OR (ANA_TEST_VAD AND NOT EXISTS "${ANA_TEST_VAD}"))
        message(FATAL_ERROR "Indica un WAV y un modelo locales con ANA_TEST_AUDIO y ANA_TEST_MODEL. ANA_TEST_VAD es opcional.")
    endif()
    ana_add_test(
        NAME transcription_test
        CATEGORY integration
        SOURCES "${CMAKE_CURRENT_LIST_DIR}/test.c"
        LIBRARIES ana_core
    )
    set_tests_properties(transcription_test PROPERTIES TIMEOUT 900 ENVIRONMENT
        "ANA_TEST_MODEL=${ANA_TEST_MODEL};ANA_TEST_AUDIO=${ANA_TEST_AUDIO};ANA_TEST_VAD=${ANA_TEST_VAD};OPENBLAS_NUM_THREADS=1")
endif()
