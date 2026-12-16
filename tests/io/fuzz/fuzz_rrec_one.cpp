#include "fuzz_rrec_one.h"

#include "io/recording.h"
#include "sim/sim_world.h"

#include <string>

namespace rally::io::fuzz {

bool fuzz_rrec_one(std::string_view bytes) {
    const ParseResult parsed = parse(bytes);
    if (!parsed.ok) {
        return false;
    }
    sim::WorldDesc desc;
    std::string error;
    return parse_world(parsed.recording.header.world, desc, error,
                       parsed.recording.header.format_version);
}

bool fuzz_rrec_one(const std::uint8_t* data, std::size_t size) {
    return fuzz_rrec_one(std::string_view(reinterpret_cast<const char*>(data), size));
}

} // namespace rally::io::fuzz
