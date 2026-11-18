# Biblioteca de simulación: enlaza Jolt y NUNCA raylib ni SDL (lo comprueba
# cmake/CheckBuildRules.cmake). Las definiciones JPH_* llegan solo desde Jolt (PUBLIC).
add_library(rally_sim STATIC
    car_controller.cpp
    car_data.cpp
    check.cpp
    demo_world.cpp
    fp_guard.cpp
    input_smoothing.cpp
    jolt_runtime.cpp
    lap_timer.cpp
    pcg32.cpp
    reference_speed.cpp
    sim_world.cpp
    stage_axis.cpp
    stage_ground.cpp
    stage_irregularity.cpp
    stage_roughness.cpp
    stage_track.cpp
    steer_assist.cpp
    test_road.cpp
    test_zone.cpp
    zone_axis.cpp
    drivetrain.cpp
    tire.cpp
)
target_include_directories(rally_sim PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(rally_sim
    PUBLIC Jolt rally_fp_strict
    PRIVATE rally_warnings
)
