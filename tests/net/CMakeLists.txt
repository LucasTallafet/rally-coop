# Carril de la red (src/net): estado del coche, búfer del copiloto, red simulada y ENet de
# verdad por 127.0.0.1 en un solo proceso. Sin ventana ni mando. `enet` solo para los clientes
# crudos de los tests del protocolo 2 y del bit de recolocado (el encabezado de ENet trae
# windows.h).
rally_add_test_executable(rally_tests_net test_car_state.cpp test_state_buffer.cpp
    test_link.cpp test_host_world.cpp test_reset_bit.cpp test_reset_counter.cpp test_stage_state.cpp
    test_notes_wire.cpp test_notes_link.cpp test_tablet_link.cpp test_address.cpp
    test_link_quality.cpp test_bandwidth.cpp test_copilot_buffer.cpp
    test_fuzz_seeds.cpp fuzz/fuzz_net_one.cpp)
target_link_libraries(rally_tests_net PRIVATE rally_net enet)
target_compile_definitions(rally_tests_net PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(rally_tests_net PRIVATE ${PROJECT_SOURCE_DIR}/tests/sim/common
    ${CMAKE_CURRENT_SOURCE_DIR}/fuzz)

# Fuzzing de los decodificadores del protocolo 6 (lote 11, fuzz-juego). Cada archivo de
# tests/net/fuzz/corpus se pasa por fuzz_net_one: en los presets normales con un pasador simple
# (sin libFuzzer ni ASan), y en windows-fuzz con el propio objetivo de libFuzzer y -runs=0 (una
# pasada de regresión con ASan). Mismo nombre de test en los dos: fuzz_corpus.net.
# No usan rally_add_test_executable: el contador global de operator new de rally_test_common
# choca con la intercepción de ASan.
set(RALLY_NET_FUZZ_CORPUS ${CMAKE_CURRENT_SOURCE_DIR}/fuzz/corpus)
target_compile_definitions(rally_tests_net PRIVATE
    RALLY_NET_FUZZ_CORPUS_DIR="${RALLY_NET_FUZZ_CORPUS}")
if(RALLY_FUZZ)
    add_executable(fuzz_net_messages fuzz/fuzz_net_messages.cpp fuzz/fuzz_net_one.cpp)
    target_link_libraries(fuzz_net_messages PRIVATE rally_net rally_warnings)
    target_compile_definitions(fuzz_net_messages PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_compile_options(fuzz_net_messages PRIVATE /fsanitize=fuzzer)
    target_link_options(fuzz_net_messages PRIVATE /fsanitize=fuzzer)
    # /fsanitize=fuzzer solo instrumenta lo que se compila con él: la biblioteca que se prueba
    # lleva la cobertura aparte.
    if(NOT RALLY_FUZZ_NO_COV)
        target_compile_options(rally_net PRIVATE /fsanitize-coverage=inline-8bit-counters
            /fsanitize-coverage=edge /fsanitize-coverage=trace-cmp /fsanitize-coverage=trace-div)
    endif()
    # ASan en MSVC solo trae el runtime dinámico: el DLL junto al exe.
    get_filename_component(_asan_dir ${CMAKE_CXX_COMPILER} DIRECTORY)
    add_custom_command(TARGET fuzz_net_messages POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${_asan_dir}/clang_rt.asan_dynamic-x86_64.dll $<TARGET_FILE_DIR:fuzz_net_messages>)
    add_test(NAME fuzz_corpus.net COMMAND fuzz_net_messages ${RALLY_NET_FUZZ_CORPUS} -runs=0)
else()
    add_executable(fuzz_corpus_net ../io/fuzz/corpus_main.cpp fuzz/fuzz_net_messages.cpp
        fuzz/fuzz_net_one.cpp)
    target_link_libraries(fuzz_corpus_net PRIVATE rally_net rally_io rally_warnings)
    target_include_directories(fuzz_corpus_net PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/fuzz)
    add_test(NAME fuzz_corpus.net COMMAND fuzz_corpus_net ${RALLY_NET_FUZZ_CORPUS})
endif()
