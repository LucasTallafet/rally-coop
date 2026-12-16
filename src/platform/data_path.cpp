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
    if (arg.empty()) {
        return arg;
    }
    const std::filesystem::path given = utf8_path(arg);
    if (std::filesystem::exists(given, error)) {
        if (given.is_absolute()) {
            return arg;
        }
        const std::filesystem::path absolute = std::filesystem::absolute(given, error);
        if (error) {
            return arg;
        }
        const std::u8string text = absolute.u8string();
        return std::string(text.begin(), text.end());
    }
    const std::string found = find_upwards(start_dir, arg);
    return found.empty() ? arg : found;
}

std::string missing_path_message(const std::string& arg, const std::string& start_dir) {
    std::error_code error;
    const std::u8string current = std::filesystem::current_path(error).u8string();
    return "no se encuentra '" + arg + "' (probado tal cual desde la carpeta actual " +
           std::string(current.begin(), current.end()) +
           " y buscado hacia arriba desde la carpeta del exe " + start_dir + ")";
}

} // namespace rally::platform
