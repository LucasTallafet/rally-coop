#include "fuzz_net_one.h"

#include "game/notes.h"
#include "net/car_state.h"
#include "net/notes_wire.h"
#include "net/protocol.h"
#include "net/tablet_wire.h"

namespace rally::net::fuzz {

namespace {
int g_last_result = -1; // lo que devolvió la última fuzz_net_one; -1 si no se llamó
} // namespace

bool decode_as(std::string_view decoder, std::span<const std::uint8_t> bytes) {
    if (decoder == "car_state") {
        CarState out;
        return decode(bytes, out);
    }
    if (decoder == "hello") {
        std::uint16_t version = 0;
        return decode_hello(bytes, version);
    }
    if (decoder == "reply") {
        Reply out;
        return decode_reply(bytes, out);
    }
    if (decoder == "world") {
        WorldInfo out;
        return decode_world(bytes, out);
    }
    if (decoder == "note_order") {
        game::NoteOrder order;
        std::uint8_t generation = 0;
        return decode_note_order(bytes, order, generation);
    }
    if (decoder == "notes_state") {
        NotesState out;
        return decode_notes_state(bytes, out);
    }
    if (decoder == "tablet_order") {
        std::uint8_t generation = 0;
        return decode_tablet_order(bytes, generation);
    }
    if (decoder == "tablet_state") {
        TabletState out;
        return decode_tablet_state(bytes, out);
    }
    return false;
}

int fuzz_net_one(const std::uint8_t* data, std::size_t size) {
    const std::span<const std::uint8_t> bytes(data, size);
    static constexpr std::string_view kDecoders[] = {"car_state",    "hello",       "reply",
                                                     "world",        "note_order",  "notes_state",
                                                     "tablet_order", "tablet_state"};
    int accepted = 0;
    for (const std::string_view decoder : kDecoders) {
        accepted += decode_as(decoder, bytes) ? 1 : 0;
    }
    g_last_result = accepted;
    return accepted;
}

int last_result() { return g_last_result; }

void clear_last_result() { g_last_result = -1; }

} // namespace rally::net::fuzz
