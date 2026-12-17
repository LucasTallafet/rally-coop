#include "fuzz_rrec_one.h"

#include "io/recording.h"
#include "sim/sim_world.h"

#include <string>

namespace rally::io::fuzz {

namespace {
int g_last_result = -1; // 1 o 0 según la última fuzz_rrec_one; -1 si no se llamó
} // namespace

int last_result() { return g_last_result; }

void clear_last_result() { g_last_result = -1; }

bool fuzz_rrec_one(std::string_view bytes) {
    const ParseResult parsed = parse(bytes);
    if (!parsed.ok) {
        g_last_result = 0;
        return false;
    }
    sim::WorldDesc desc;
    std::string error;
    const bool ok = parse_world(parsed.recording.header.world, desc, error,
                                parsed.recording.header.format_version);
    g_last_result = ok ? 1 : 0;
    return ok;
}

bool fuzz_rrec_one(const std::uint8_t* data, std::size_t size) {
    return fuzz_rrec_one(std::string_view(reinterpret_cast<const char*>(data), size));
}

} // namespace rally::io::fuzz
