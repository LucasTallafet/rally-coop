#include "platform/pad_roles.h"

namespace rally::platform {

namespace {

// a antes que b: con ruta antes que sin ruta; entre rutas, la menor; a igualdad, el id menor.
bool before(const PadCandidate& a, const PadCandidate& b) {
    const bool a_has = !a.path.empty();
    const bool b_has = !b.path.empty();
    if (a_has != b_has) {
        return a_has;
    }
    if (a_has && a.path != b.path) {
        return a.path < b.path;
    }
    return a.id < b.id;
}

} // namespace

int order_pads(const PadCandidate* pads, int count, int* order) {
    for (int i = 0; i < count; ++i) {
        order[i] = i;
    }
    // Inserción: como mucho ocho mandos, una vez por fotograma.
    for (int i = 1; i < count; ++i) {
        const int value = order[i];
        int j = i;
        while (j > 0 && before(pads[value], pads[order[j - 1]])) {
            order[j] = order[j - 1];
            --j;
        }
        order[j] = value;
    }
    return count;
}

PadPick pick_pad(const PadCandidate* pads, int count, PadRole role, bool two_roles, int manual) {
    PadPick pick;
    if (manual < 1 && !two_roles) {
        pick.mode = PadPick::Mode::All;
        return pick;
    }
    const int position = manual >= 1 ? manual : (role == PadRole::Driver ? 1 : 2);
    if (count < position || count > 64) { // 64: el tope de la pila de abajo
        return pick;
    }
    int order[64];
    order_pads(pads, count, order);
    pick.mode = PadPick::Mode::One;
    pick.index = order[position - 1];
    pick.position = position;
    return pick;
}

bool assignment_news(std::uint32_t before, const PadPick& now, std::uint32_t now_id) {
    const std::uint32_t id = now.mode == PadPick::Mode::One ? now_id : 0;
    return id != before && (id != 0 || now.mode != PadPick::Mode::All);
}

bool two_roles_copilot(std::string_view address) {
    // 127.x.x.x: toda la red de bucle local.
    return address.size() >= 4 && address.substr(0, 4) == "127.";
}

} // namespace rally::platform
