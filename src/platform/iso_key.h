#pragma once

namespace rally::platform {

// La tecla ISO de al lado de la Z («<>»; Key::IsoLess): raylib 6.0 no tiene constante para ella
// (su tabla manda SDL_SCANCODE_NONUSBACKSLASH a 0), así que se lee con SDL, aquí dentro de
// src/platform y sin raylib.h (como gamepad.cpp). Los teclados ANSI no la tienen: por eso la ayuda
// sigue en la H.
//
// Una pulsación corta no se pierde: un SDL_AddEventWatch cuenta los SDL_EVENT_KEY_DOWN de ese
// scancode (sin repetición) y `iso_key_begin_frame` los pasa a «pulsada en este fotograma», que
// leen todas las consultas del fotograma. Se llama una vez por fotograma antes de leer las teclas;
// la primera vez registra el watch (la ventana ya está abierta).
void iso_key_begin_frame();
bool iso_key_pressed();
bool iso_key_down();

} // namespace rally::platform
