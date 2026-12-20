#include "mesh/cache.hpp"
#include "mesh/network.hpp"

#include <charconv>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

unsigned short parse_port(std::string_view value) {
    unsigned int port = 0;
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), port);
    if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() ||
        port == 0 || port > 65535) {
        throw std::runtime_error("port must be a number from 1 to 65535");
    }
    return static_cast<unsigned short>(port);
}

void usage(const char* program) {
    std::cout << "Mesh Cache " << MESH_CACHE_VERSION << "\n"
              << "Usage\n"
              << "  " << program << " put <file> <store>\n"
              << "  " << program << " get <sha256> <store> <output>\n"
              << "  " << program << " verify <sha256> <store>\n"
              << "  " << program << " serve <store> <port>\n"
              << "  " << program << " fetch <sha256> <store> <host> <port>\n"
              << "  " << program << " --help | --version\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        const std::string_view command = argc > 1 ? argv[1] : "";
        if (argc == 2 && command == "--help") {
            usage(argv[0]);
        } else if (argc == 2 && command == "--version") {
            std::cout << "Mesh Cache " << MESH_CACHE_VERSION << '\n';
        } else if (argc == 4 && command == "put") {
            const auto bytes = mesh::read_file(argv[2]);
            const auto hash = mesh::sha256(bytes);
            const bool stored = mesh::put_bytes(bytes, argv[3]);
            std::cout << (stored ? "Stored: " : "Already cached (deduplicated): ") << hash << '\n';
        } else if (argc == 5 && command == "get") {
            mesh::write_file(argv[4], mesh::get_bytes(argv[2], argv[3]));
            std::cout << "Retrieved and verified: " << argv[4] << '\n';
        } else if (argc == 4 && command == "verify") {
            mesh::get_bytes(argv[2], argv[3]);
            std::cout << "Integrity OK: " << argv[2] << '\n';
        } else if (argc == 4 && command == "serve") {
            mesh::serve(argv[2], parse_port(argv[3]));
        } else if (argc == 6 && command == "fetch") {
            const bool fetched = mesh::fetch(argv[2], argv[3], argv[4], parse_port(argv[5]));
            std::cout << (fetched ? "Fetched and verified: " : "Already cached: ") << argv[2] << '\n';
        } else {
            usage(argv[0]);
            return 2;
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
