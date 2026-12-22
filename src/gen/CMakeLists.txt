# Generador y validador de tramos (fase 4). La capa 1 del validador desde el lote 12
# (validador-geometria). Con los flags de coma flotante de la física (rally_fp_strict, que llega
# PUBLIC con rally_sim) y NUNCA raylib ni SDL. La enlazan los tests, no el ejecutable.
add_library(rally_gen STATIC
    geometry_validator.cpp
)
target_include_directories(rally_gen PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(rally_gen
    PUBLIC rally_sim
    PRIVATE rally_warnings
)
