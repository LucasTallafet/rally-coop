# Bucle sin dependencias: reloj de paso fijo, interpolación del estado de render, espacio de
# la cámara (render relativo), retención de botones en fotogramas sin pasos y forma de la
# entrada (zona muerta, curva, mezcla de teclado y mando, mando activo, vibración), lo que el
# conductor saca de cada paso (cabeza, vibración por superficie, sintetizador e interior; tarea
# 2.7), la parte del contador de rendimiento y del bosque de medida que se puede probar
# (estadísticas, reparto de árboles y malla), la historia y los canales de las gráficas de la
# telemetría, las tablas de teclas de cada componente (*_keys.cpp) y su registro
# (key_tables.cpp), el diseño de la pantalla (con la medida del texto de la fuente de raylib), el
# asiento y ajustes.txt. No enlaza raylib ni SDL, para que los tests lo usen sin ventana
# (cmake/CheckBuildRules.cmake). De rally_sim, rally_game, rally_io y rally_net sí usa lo que no
# es de ventana: el PCG32 (el bosque), el mundo (SimWorld: action_driver, copilot_world y el
# guardián de las teclas de keys.cpp), los datos del coche y la telemetría (cockpit,
# car_feedback), el tramo (stage_mesh, stage_checked), las acciones y las notas (game), las
# grabaciones (io) y los mensajes de la tablet (net).
add_library(rally_loop STATIC
    action_driver.cpp
    body_shake.cpp
    button_latch.cpp
    cabin_volume.cpp
    data_path.cpp
    near_ring.cpp
    stage_checked.cpp
    tablet_host.cpp
    tablet_ring.cpp
    stage_chunks.cpp
    stage_mesh.cpp
    stage_near_mesh.cpp
    stage_near_lines.cpp
    stage_surface.cpp
    camera_space.cpp
    car_feedback.cpp
    car_synth.cpp
    cockpit.cpp
    connect_hint.cpp
    copilot_args.cpp
    copilot_dial_input.cpp
    copilot_dials.cpp
    copilot_dials_layout.cpp
    copilot_wheel.cpp
    copilot_keys.cpp
    copilot_view.cpp
    copilot_world.cpp
    debug_lines.cpp
    demo_camera_keys.cpp
    demo_driver_feel_keys.cpp
    demo_measure_keys.cpp
    demo_screen_keys.cpp
    demo_world_keys.cpp
    demo_zone_modes_keys.cpp
    demo_profile_keys.cpp
    key_effects.cpp
    marks.cpp
    profile.cpp
    profile_banner.cpp
    world_desc.cpp
    drive_keys.cpp
    fixed_step_clock.cpp
    forest_layout.cpp
    frame_history.cpp
    head_look.cpp
    head_motion.cpp
    input_shaping.cpp
    interpolation.cpp
    key_tables.cpp
    keys.cpp
    link_notice.cpp
    mouse_steer.cpp
    net_debug_text.cpp
    note_beeps.cpp
    note_icons.cpp
    note_panel.cpp
    notes_host.cpp
    pad_controls.cpp
    pad_roles.cpp
    panel_geometry.cpp
    perf_stats.cpp
    recording_header.cpp
    reset_hold.cpp
    player_settings.cpp
    pointer_mode.cpp
    screen_layout.cpp
    seat.cpp
    slip.cpp
    stage_hud.cpp
    stage_mode.cpp
    stage_overview.cpp
    surface_feel.cpp
    tablet_cursor.cpp
    tablet_geometry.cpp
    tablet_view.cpp
    telemetry_history.cpp
    ui_text.cpp
    wheel_spin.cpp
    window_keys.cpp
)
target_include_directories(rally_loop PUBLIC ${PROJECT_SOURCE_DIR}/src)
# La tecla Z del copiloto pide la red simulada de net/state_buffer.h (sin ENet ni raylib). rally_net
# se define después de la plataforma: enlazar por nombre vale.
target_link_libraries(rally_loop PUBLIC rally_net)
# action_driver (tarea 2.9, parte P) liga la máquina de acciones (rally_game) con el grabador
# (rally_io); ninguna de las dos usa raylib ni SDL.
target_link_libraries(rally_loop PRIVATE rally_sim rally_game rally_io rally_warnings)

# Plataforma: ventana, render, entrada, audio y grabación de la partida sobre raylib
# (backend SDL), y la demo: el compositor (drive_demo) y sus partes (demo_*.cpp).
# SDL se usa directamente para el intervalo de presentación, la frecuencia del monitor y los
# mandos (platform/gamepad).
add_library(rally_platform STATIC
    audio_output.cpp
    utf8_args.cpp
    cockpit_draw.cpp
    near_grid.cpp
    stage_draw.cpp
    stage_near_draw.cpp
    stage_scene.cpp
    copilot_app.cpp
    demo_camera.cpp
    demo_driver_feel.cpp
    demo_measure.cpp
    demo_screen.cpp
    demo_world.cpp
    demo_zone_modes.cpp
    drive_demo.cpp
    forest_bench.cpp
    forest_scene.cpp
    frame_graph.cpp
    frame_log.cpp
    fatal_error.cpp
    frame_pacer.cpp
    gamepad.cpp
    gl_probe.cpp
    cursor_capture.cpp
    input.cpp
    iso_key.cpp
    keys_raylib.cpp
    debug_panel.cpp
    dials_draw.cpp
    overlay.cpp
    perf_counter.cpp
    process_memory.cpp
    recording_session.cpp
    scene_draw.cpp
    screenshot.cpp
    tablet_draw.cpp
    telemetry_graphs.cpp
    window.cpp
    tree_instances.cpp
    zone_draw.cpp
)
target_include_directories(rally_platform PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(rally_platform
    PUBLIC raylib rally_loop rally_io rally_game rally_sim rally_net
    PRIVATE rally_warnings SDL3::SDL3 user32 winmm shell32
)
