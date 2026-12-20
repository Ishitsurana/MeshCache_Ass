#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace mesh {

using Bytes = std::vector<unsigned char>;
inline constexpr std::size_t max_object_bytes = 64 * 1024 * 1024;

Bytes read_file(const std::filesystem::path& path);
void write_file(const std::filesystem::path& path, const Bytes& bytes);
std::string sha256(const Bytes& bytes);
bool valid_hash(const std::string& hash);
std::filesystem::path object_path(const std::filesystem::path& store, const std::string& hash);
bool put_bytes(const Bytes& bytes, const std::filesystem::path& store);
Bytes get_bytes(const std::string& hash, const std::filesystem::path& store);

}  // namespace mesh
