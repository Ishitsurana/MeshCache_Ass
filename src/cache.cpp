#include "mesh/cache.hpp"

#include <array>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unistd.h>

#include <openssl/evp.h>

namespace fs = std::filesystem;

namespace mesh {

Bytes read_file(const fs::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        throw std::runtime_error("cannot open input file: " + path.string());
    }
    const auto size = input.tellg();
    if (size < 0 || static_cast<unsigned long long>(size) > max_object_bytes) {
        throw std::runtime_error("file exceeds the 64 MiB limit or has no readable size: " + path.string());
    }
    Bytes bytes(static_cast<std::size_t>(size));
    input.seekg(0);
    if (!bytes.empty()) {
        input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    if (!input) {
        throw std::runtime_error("error reading file: " + path.string());
    }
    return bytes;
}

void write_file(const fs::path& path, const Bytes& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        throw std::runtime_error("cannot create output file: " + path.string());
    }
    if (!bytes.empty()) {
        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    output.close();
    if (!output) {
        throw std::runtime_error("error writing file: " + path.string());
    }
}

std::string sha256(const Bytes& bytes) {
    std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
    unsigned int length = 0;
    if (EVP_Digest(bytes.data(), bytes.size(), digest.data(), &length, EVP_sha256(), nullptr) != 1) {
        throw std::runtime_error("SHA-256 calculation failed");
    }
    constexpr char hex[] = "0123456789abcdef";
    std::string result;
    result.reserve(length * 2);
    for (unsigned int i = 0; i < length; ++i) {
        result.push_back(hex[digest[i] >> 4]);
        result.push_back(hex[digest[i] & 15]);
    }
    return result;
}

bool valid_hash(const std::string& hash) {
    if (hash.size() != 64) {
        return false;
    }
    for (const char c : hash) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
            return false;
        }
    }
    return true;
}

fs::path object_path(const fs::path& store, const std::string& hash) {
    if (!valid_hash(hash)) {
        throw std::runtime_error("expected a lowercase 64-character SHA-256 ID");
    }
    return store / hash.substr(0, 2) / hash.substr(2);
}

Bytes get_bytes(const std::string& hash, const fs::path& store) {
    const Bytes bytes = read_file(object_path(store, hash));
    if (sha256(bytes) != hash) {
        throw std::runtime_error("integrity check failed for object: " + hash);
    }
    return bytes;
}

bool put_bytes(const Bytes& bytes, const fs::path& store) {
    if (bytes.size() > max_object_bytes) {
        throw std::runtime_error("object exceeds the 64 MiB limit");
    }
    const std::string hash = sha256(bytes);
    const fs::path destination = object_path(store, hash);
    if (fs::exists(destination)) {
        get_bytes(hash, store);
        return false;
    }
    fs::create_directories(destination.parent_path());
    static std::atomic<unsigned long long> sequence{0};
    const fs::path temporary = destination.string() + ".tmp." + std::to_string(getpid()) +
                               "." + std::to_string(sequence.fetch_add(1));
    try {
        write_file(temporary, bytes);
        fs::rename(temporary, destination);
    } catch (...) {
        std::error_code ignored;
        fs::remove(temporary, ignored);
        throw;
    }
    return true;
}

}  // namespace mesh
