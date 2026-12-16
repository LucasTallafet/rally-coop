# Carril de los formatos (src/io): grabaciones, su repetición y el guardado de emergencia.
rally_add_test_executable(rally_tests_io test_recording.cpp test_format7.cpp
    test_actions_recording.cpp test_csv_hash.cpp test_stage_v8.cpp test_notes_log.cpp test_rewrite_recordings.cpp
    test_fuzz_seeds.cpp fuzz/fuzz_rrec_one.cpp)
target_link_libraries(rally_tests_io PRIVATE rally_game)
target_compile_definitions(rally_tests_io PRIVATE
    RALLY_GAME_DATA_DIR="${PROJECT_SOURCE_DIR}/data/game"
    RALLY_TESTS_OUT_DIR="${RALLY_TESTS_OUT}")
target_include_directories(rally_tests_io PRIVATE ${PROJECT_SOURCE_DIR}/tests/sim/common
    ${CMAKE_CURRENT_SOURCE_DIR}/fuzz)

# Fuzzing del lector del .rrec (lote 11, fuzz-juego); misma estructura que tests/net. El corpus
# son copias de tests/data/recordings (se quedan como estaban aunque cambie kSimVersion: parse no
# la comprueba) y los reproductores de las caídas arregladas.
set(RALLY_IO_FUZZ_CORPUS ${CMAKE_CURRENT_SOURCE_DIR}/fuzz/corpus)
target_compile_definitions(rally_tests_io PRIVATE
    RALLY_IO_FUZZ_CORPUS_DIR="${RALLY_IO_FUZZ_CORPUS}")
if(RALLY_FUZZ)
    add_executable(fuzz_rrec fuzz/fuzz_rrec.cpp fuzz/fuzz_rrec_one.cpp)
    target_link_libraries(fuzz_rrec PRIVATE rally_io rally_warnings)
    target_compile_options(fuzz_rrec PRIVATE /fsanitize=fuzzer)
    target_link_options(fuzz_rrec PRIVATE /fsanitize=fuzzer)
    target_compile_options(rally_io PRIVATE /fsanitize-coverage=inline-8bit-counters
        /fsanitize-coverage=edge /fsanitize-coverage=trace-cmp /fsanitize-coverage=trace-div)
    get_filename_component(_asan_dir ${CMAKE_CXX_COMPILER} DIRECTORY)
    add_custom_command(TARGET fuzz_rrec POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${_asan_dir}/clang_rt.asan_dynamic-x86_64.dll $<TARGET_FILE_DIR:fuzz_rrec>)
    add_test(NAME fuzz_corpus.rrec COMMAND fuzz_rrec ${RALLY_IO_FUZZ_CORPUS} -runs=0)
else()
    add_executable(fuzz_corpus_rrec fuzz/corpus_main.cpp fuzz/fuzz_rrec.cpp fuzz/fuzz_rrec_one.cpp)
    target_link_libraries(fuzz_corpus_rrec PRIVATE rally_io rally_warnings)
    target_include_directories(fuzz_corpus_rrec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/fuzz)
    add_test(NAME fuzz_corpus.rrec COMMAND fuzz_corpus_rrec ${RALLY_IO_FUZZ_CORPUS})
endif()

# Grabación incompleta: rally_abort_recording graba 600 pasos y aborta con un RALLY_CHECK de
# verdad; su manejador la guarda como la partida. Después rally_replay la repite hasta el
# último paso y avisa de que no hay hash. Se borra antes para no repetir una de otra pasada.
set(_abort_rrec ${RALLY_TESTS_OUT}/abort_recording.rrec)
add_executable(rally_abort_recording abort_recording.cpp)
target_link_libraries(rally_abort_recording PRIVATE rally_io rally_sim rally_warnings)
target_include_directories(rally_abort_recording PRIVATE ${PROJECT_SOURCE_DIR}/tests/sim/common)
target_compile_definitions(rally_abort_recording PRIVATE
    RALLY_TEST_DATA_DIR="${RALLY_TEST_DATA}")
add_test(NAME recording.abort_cleanup COMMAND ${CMAKE_COMMAND} -E rm -f ${_abort_rrec})
add_test(NAME recording.abort_saves_incomplete COMMAND rally_abort_recording ${_abort_rrec})
set_tests_properties(recording.abort_cleanup PROPERTIES FIXTURES_SETUP abort_recording)
set_tests_properties(recording.abort_saves_incomplete PROPERTIES
    FIXTURES_SETUP abort_recording
    DEPENDS recording.abort_cleanup
    PASS_REGULAR_EXPRESSION "grabación incompleta guardada: .*\\(600 pasos\\)"
    FAIL_REGULAR_EXPRESSION "NO_ABORT")
add_test(NAME replay.incomplete_recording COMMAND rally_replay run ${_abort_rrec})
set_tests_properties(replay.incomplete_recording PROPERTIES
    FIXTURES_REQUIRED abort_recording
    PASS_REGULAR_EXPRESSION "pasos: 600 .*aviso: grabación incompleta"
    FAIL_REGULAR_EXPRESSION "hash OK|FALLO")
# Formato 7 (lote 1): sesión con ABS, control alto, suspensión blanda, 10 peticiones y 2
# cancelaciones de acciones (la genera test_actions_recording con RALLY_WRITE_ACTIONS_REC=<ruta>).
# rally_replay la repite con la misma línea de tiempo.
add_test(NAME replay.actions_v7
    COMMAND rally_replay run ${RALLY_TEST_DATA}/recordings/actions_v7.rrec)
set_tests_properties(replay.actions_v7 PROPERTIES
    PASS_REGULAR_EXPRESSION "hash OK"
    FAIL_REGULAR_EXPRESSION "FALLO|aviso")
# rally_replay con un archivo que no existe: error y código 2, sin colgarse.
add_test(NAME replay.missing_file COMMAND rally_replay info ${RALLY_TESTS_OUT}/no_existe.rrec)
set_tests_properties(replay.missing_file PROPERTIES
    PASS_REGULAR_EXPRESSION "error: no se puede abrir")
# Formato 8 (lote 5): lazadas con el conductor de test (205, ayudas por defecto, desde 5 m antes
# de la línea hasta 1 s pasada la meta). La genera test_stage_v8 con RALLY_WRITE_STAGE_REC=<ruta>
# (en Release). rally_replay la repite con el mismo hash (el tiempo de la pasada lo imprime
# replay-tramo; aquí lo compara test_stage_v8 con el del pie).
add_test(NAME replay.stage_v8
    COMMAND rally_replay run ${RALLY_TEST_DATA}/recordings/stage_lazadas.rrec)
set_tests_properties(replay.stage_v8 PROPERTIES
    PASS_REGULAR_EXPRESSION "pasos: [0-9]+ .*hash OK"
    FAIL_REGULAR_EXPRESSION "FALLO|aviso")
