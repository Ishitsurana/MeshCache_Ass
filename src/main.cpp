#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <openssl/evp.h>

namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<unsigned char>;

Bytes read_file(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("cannot open input file: " + path.string());
    }

    Bytes bytes{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
    if (input.bad()) {
        throw std::runtime_error("error while reading file: " + path.string());
    }
    return bytes;
}

std::string sha256(const Bytes& bytes) {
    std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
    unsigned int digest_size = 0;
    if (EVP_Digest(bytes.data(), bytes.size(), digest.data(), &digest_size,
                   EVP_sha256(), nullptr) != 1) {
        throw std::runtime_error("OpenSSL could not calculate SHA-256");
    }

    constexpr char hex[] = "0123456789abcdef";
    std::string result;
    result.reserve(digest_size * 2);
    for (unsigned int i = 0; i < digest_size; ++i) {
        result.push_back(hex[digest[i] >> 4]);
        result.push_back(hex[digest[i] & 0x0f]);
    }
    return result;
}

fs::path object_path(const fs::path& store, const std::string& hash) {
    return store / hash.substr(0, 2) / hash.substr(2);
}

bool is_sha256(std::string_view value) {
    if (value.size() != 64) {
        return false;
    }
    for (const char c : value) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
            return false;
        }
    }
    return true;
}

void write_file(const fs::path& path, const Bytes& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        throw std::runtime_error("cannot create output file: " + path.string());
    }
    if (!bytes.empty()) {
        output.write(reinterpret_cast<const char*>(bytes.data()),
                     static_cast<std::streamsize>(bytes.size()));
    }
    if (!output) {
        throw std::runtime_error("error while writing file: " + path.string());
    }
}

int put_file(const fs::path& source, const fs::path& store) {
    const Bytes bytes = read_file(source);
    const std::string hash = sha256(bytes);
    const fs::path destination = object_path(store, hash);

    if (fs::exists(destination)) {
        if (sha256(read_file(destination)) != hash) {
            throw std::runtime_error("stored object failed integrity check: " + hash);
        }
        std::cout << "Already cached (deduplicated): " << hash << '\n';
        return 0;
    }

    fs::create_directories(destination.parent_path());
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path temporary = destination.string() + ".tmp." + std::to_string(nonce);
    try {
        write_file(temporary, bytes);
        fs::rename(temporary, destination);
    } catch (...) {
        std::error_code ignored;
        fs::remove(temporary, ignored);
        throw;
    }

    std::cout << "Stored: " << hash << '\n';
    return 0;
}

int verify_object(const std::string& hash, const fs::path& store) {
    if (!is_sha256(hash)) {
        throw std::runtime_error("hash must be 64 lowercase hexadecimal characters");
    }
    const Bytes bytes = read_file(object_path(store, hash));
    if (sha256(bytes) != hash) {
        throw std::runtime_error("integrity check failed for object: " + hash);
    }
    return 0;
}

int get_file(const std::string& hash, const fs::path& store, const fs::path& output) {
    if (verify_object(hash, store) != 0) {
        return 1;
    }
    write_file(output, read_file(object_path(store, hash)));
    std::cout << "Retrieved and verified: " << output << '\n';
    return 0;
}

void print_usage(const char* program_name) {
    std::cout << "Mesh Cache " << MESH_CACHE_VERSION << "\n"
              << "Usage:\n"
              << "  " << program_name << " put <file> <store-dir>\n"
              << "  " << program_name << " get <sha256> <store-dir> <output-file>\n"
              << "  " << program_name << " verify <sha256> <store-dir>\n"
              << "  " << program_name << " --help | --version\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc == 2 && (std::string_view{argv[1]} == "--help" ||
                          std::string_view{argv[1]} == "-h")) {
            print_usage(argv[0]);
            return 0;
        }
        if (argc == 2 && (std::string_view{argv[1]} == "--version" ||
                          std::string_view{argv[1]} == "-v")) {
            std::cout << "Mesh Cache " << MESH_CACHE_VERSION << '\n';
            return 0;
        }
        if (argc == 4 && std::string_view{argv[1]} == "put") {
            return put_file(argv[2], argv[3]);
        }
        if (argc == 5 && std::string_view{argv[1]} == "get") {
            return get_file(argv[2], argv[3], argv[4]);
        }
        if (argc == 4 && std::string_view{argv[1]} == "verify") {
            verify_object(argv[2], argv[3]);
            std::cout << "Integrity OK: " << argv[2] << '\n';
            return 0;
        }

        print_usage(argv[0]);
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
