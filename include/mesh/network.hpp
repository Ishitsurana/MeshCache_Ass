#pragma once

#include <filesystem>
#include <string>

namespace mesh {

void serve(const std::filesystem::path& store, unsigned short port);
bool fetch(const std::string& hash, const std::filesystem::path& store,
           const std::string& host, unsigned short port);

}  // namespace mesh
