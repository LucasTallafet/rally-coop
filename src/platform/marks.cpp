#include "platform/marks.h"

#include "platform/data_path.h"
#include "platform/profile.h"

#include <charconv>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace rally::platform {

namespace {

// Número con decimales fijos y punto, sin locale.
void append_fixed(std::string& out, double value, int decimals) {
    char buffer[64];
    const std::to_chars_result r =
        std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed, decimals);
    out.append(buffer, r.ec == std::errc{} ? r.ptr : buffer);
}

} // namespace

std::string mark_csv_header() { return "# format=1\npaso,s,t,kmh,perfil,numero\n"; }

std::string mark_csv_row(const MarkInput& input, int number) {
    std::string row = std::to_string(input.step);
    row += ',';
    if (input.in_stage) {
        append_fixed(row, input.s, 3);
    }
    row += ',';
    if (input.in_stage) {
        append_fixed(row, input.t, 3);
    }
    row += ',';
    append_fixed(row, input.speed_mps * 3.6, 1);
    row += ',';
    row += csv_field(input.profile);
    row += ',';
    row += std::to_string(number);
    row += '\n';
    return row;
}

std::string recording_sibling_name(std::string_view recording_name, std::string_view suffix) {
    constexpr std::string_view kExt = ".rrec";
    std::string stem(recording_name);
    if (stem.size() > kExt.size() &&
        stem.compare(stem.size() - kExt.size(), kExt.size(), kExt) == 0) {
        stem.resize(stem.size() - kExt.size());
    }
    return (stem.empty() ? std::string("partida") : stem) + std::string(suffix);
}

void MarkLog::start(std::string path) {
    path_ = std::move(path);
    count_ = 0;
}

MarkOutcome MarkLog::add(const MarkInput& input, int& number, std::string& error) {
    if (path_.empty()) {
        return MarkOutcome::NoFile;
    }
    if (input.step == 0) {
        return MarkOutcome::NoSteps;
    }
    const bool first = count_ == 0;
    const std::filesystem::path path = utf8_path(path_);
    std::error_code ec;
    if (first) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream file(path, std::ios::binary | (first ? std::ios::trunc : std::ios::app));
    if (!file) {
        error = "no se puede escribir " + path_;
        return MarkOutcome::Error;
    }
    const std::string text =
        (first ? mark_csv_header() : std::string()) + mark_csv_row(input, count_ + 1);
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    file.close();
    if (file.fail()) {
        error = "error al escribir " + path_;
        return MarkOutcome::Error;
    }
    ++count_;
    number = count_;
    return MarkOutcome::Written;
}

} // namespace rally::platform
