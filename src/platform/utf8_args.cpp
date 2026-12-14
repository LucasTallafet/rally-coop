#include "platform/utf8_args.h"

// Sin raylib en este archivo: windows.h choca con sus nombres.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
// clang-format off
#include <windows.h>
#include <shellapi.h> // después de windows.h
// clang-format on

namespace rally::platform {

namespace {

std::string to_utf8(const wchar_t* text, int length) {
    if (length <= 0) {
        return {};
    }
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, text, length, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, length, out.data(), bytes, nullptr, nullptr);
    return out;
}

} // namespace

std::vector<std::string> command_line_utf8() {
    std::vector<std::string> out;
    int count = 0;
    wchar_t** args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (args == nullptr) {
        return out;
    }
    for (int i = 0; i < count; ++i) {
        out.push_back(to_utf8(args[i], static_cast<int>(wcslen(args[i]))));
    }
    LocalFree(args);
    return out;
}

std::string exe_folder_utf8() {
    wchar_t buffer[32768];
    const DWORD length = GetModuleFileNameW(nullptr, buffer, 32768);
    if (length == 0 || length >= 32768) {
        return {};
    }
    std::wstring path(buffer, length);
    const std::size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        return {};
    }
    path.resize(slash + 1);
    return to_utf8(path.data(), static_cast<int>(path.size()));
}

} // namespace rally::platform
