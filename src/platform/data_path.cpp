#include "platform/data_path.h"

#include <system_error>

namespace rally::platform {

std::string find_upwards(const std::string& start_dir, const std::string& relative) {
    std::error_code error;
    std::filesystem::path folder = utf8_path(start_dir);
    for (int up = 0; up < 8 && !folder.empty(); ++up) {
        const std::filesystem::path candidate = folder / utf8_path(relative);
        if (std::filesystem::exists(candidate, error)) {
            const std::u8string text = candidate.u8string();
            return std::string(text.begin(), text.end());
        }
        const std::filesystem::path parent = folder.parent_path();
        if (parent == folder) {
            break;
        }
        folder = parent;
    }
    return {};
}

std::string resolve_data_path(const std::string& arg, const std::string& start_dir) {
    std::error_code error;
    if (arg.empty() || std::filesystem::exists(utf8_path(arg), error)) {
        return arg;
    }
    const std::string found = find_upwards(start_dir, arg);
    return found.empty() ? arg : found;
}

} // namespace rally::platform
