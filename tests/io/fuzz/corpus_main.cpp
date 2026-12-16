// Pasador del corpus de los presets normales (lote 11, fuzz-juego): pasa cada archivo de la
// carpeta por LLVMFuzzerTestOneInput, el mismo punto de entrada que usa libFuzzer, sin libFuzzer
// ni ASan. Lo comparten fuzz_corpus_net y fuzz_corpus_rrec. Sale con 1 si no hay carpeta o si no
// hay ningún archivo.

#include "io/recording.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size);

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "uso: fuzz_corpus_* <carpeta del corpus>\n");
        return 1;
    }
    int files = 0;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(argv[1], ec)) {
        if (!entry.is_regular_file()) {
            continue;
        }
        std::string bytes;
        std::string error;
        if (!rally::io::read_file(entry.path().string(), bytes, error)) {
            std::fprintf(stderr, "no se lee %s: %s\n", entry.path().string().c_str(),
                         error.c_str());
            return 1;
        }
        LLVMFuzzerTestOneInput(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
        ++files;
    }
    if (ec || files == 0) {
        std::fprintf(stderr, "corpus vacío o ilegible: %s\n", argv[1]);
        return 1;
    }
    std::printf("%d archivos del corpus pasados\n", files);
    return 0;
}
