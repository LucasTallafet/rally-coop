#include "platform/iso_key.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_scancode.h>

#include <atomic>

namespace rally::platform {

namespace {

// El watch puede ejecutarse en el hilo que mete el suceso en la cola de SDL.
std::atomic<int> g_events{0};
bool g_registered = false;
bool g_pressed = false;

bool watch(void* /*userdata*/, SDL_Event* event) {
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat &&
        event->key.scancode == SDL_SCANCODE_NONUSBACKSLASH) {
        g_events.fetch_add(1);
    }
    return true;
}

} // namespace

void iso_key_begin_frame() {
    if (!g_registered) {
        g_registered = SDL_AddEventWatch(watch, nullptr);
    }
    g_pressed = g_events.exchange(0) > 0;
}

bool iso_key_pressed() { return g_pressed; }

bool iso_key_down() {
    int count = 0;
    const bool* state = SDL_GetKeyboardState(&count);
    return state != nullptr && count > SDL_SCANCODE_NONUSBACKSLASH &&
           state[SDL_SCANCODE_NONUSBACKSLASH];
}

} // namespace rally::platform
