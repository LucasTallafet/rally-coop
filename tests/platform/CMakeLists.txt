# Carril de la plataforma: bucle, entrada, cámara, interior, sonido, vibración, pantalla, teclas
# y ajustes del jugador. button_latch y mouse_steer usan SimWorld, pero miden la entrada de la
# plataforma. Los mundos de prueba del coche vienen de tests/sim/common (solo se leen).
# golden/: capturas de rally.exe --golden (tools/ci/golden.ps1; necesitan ventana, no van aquí).
rally_add_test_executable(rally_tests_platform
    test_action_driver.cpp
    test_body_shake.cpp
    test_button_latch.cpp
    test_cabin_volume.cpp
    test_camera_space.cpp
    test_car_feedback.cpp
    test_car_synth.cpp
    test_cockpit.cpp
    test_connect_hint.cpp
    test_copilot.cpp
    test_copilot_args.cpp
    test_link_notice.cpp
    test_network_smoothness.cpp
    test_copilot_dials.cpp
    test_dial_keys.cpp
    test_copilot_seat.cpp
    test_data_path.cpp
    test_debug_lines.cpp
    test_fallos_prueba.cpp
    test_fixed_step_clock.cpp
    test_forest_layout.cpp
    test_frame_history.cpp
    test_head_look.cpp
    test_head_motion.cpp
    test_input_shaping.cpp
    test_interpolation.cpp
    test_keys.cpp
    test_mouse_steer.cpp
    test_near_ring.cpp
    test_note_beeps.cpp
    test_notes_bot.cpp
    test_note_icons.cpp
    test_note_panel.cpp
    test_pad_controls.cpp
    test_pad_roles.cpp
    test_panel_geometry.cpp
    test_perf_stats.cpp
    test_player_settings.cpp
    test_reset_hold.cpp
    test_screen_layout.cpp
    test_stage_draw.cpp
    test_stage_edges.cpp
    test_stage_flat.cpp
    test_stage_mode.cpp
    test_stage_near_mesh.cpp
    test_seat.cpp
    test_surface_feel.cpp
    test_tablet.cpp
    test_tablet_host.cpp
    test_ui_text.cpp
)
target_include_directories(rally_tests_platform PRIVATE ${PROJECT_SOURCE_DIR}/tests/sim/common)
