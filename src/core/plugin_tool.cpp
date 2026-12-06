#include "plugin_loader.h"
#include <fstream>
#include <iostream>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using namespace plugins;
#ifdef _WIN32
int wmain(int argc, wchar_t **argv) {
    _setmode(_fileno(stdin), _O_BINARY);
#else
int main(int argc, char **argv) {
#endif
    try {
        if (argc < 2)
            throw std::runtime_error("expected pack or validate");
        auto op = fs::path(argv[1]).string();
        bool pack = op == "pack";
        json_min::require((pack && argc == 4) || (op == "validate" && (argc == 2 || argc == 3)),
                          "usage: plugin_tool pack source output | validate [file]");
        zip_reader::Files files;
        if (argc > 2)
            files = packageFiles(argv[2]);
        else {
            std::string bytes;
            char buffer[65536];
            while (std::cin) {
                std::cin.read(buffer, sizeof buffer);
                bytes.append(buffer, size_t(std::cin.gcount()));
                json_min::require(bytes.size() <= zip_reader::archiveLimit, "archive size");
            }
            files = archiveFiles(bytes);
        }
        PackInfo info;
        info.builtin = pack;
        auto result = validate(files, info, {"en-US"});
        if (pack) {
            auto bytes = zip_reader::store(files,true);
            json_min::require(archiveFiles(bytes) == files, "archive round trip");
            std::ofstream out(fs::path(argv[3]), std::ios::binary);
            out.exceptions(std::ios::badbit | std::ios::failbit);
            out.write(bytes.data(), std::streamsize(bytes.size()));
            out.close();
        }
        std::cout << info.key << " " << info.version.str() << " " << result.entries.size() << "\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
