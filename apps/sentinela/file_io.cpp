#include "file_io.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace sentinela::cli {
namespace {

std::string read_stream(std::istream& in) {
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

}  // namespace

std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("não foi possível abrir " + path);
    return read_stream(file);
}

std::string read_input(const std::optional<std::string>& path) {
    return path ? read_file(*path) : read_stream(std::cin);
}

void write_private_file(const std::string& path, std::string_view content) {
    namespace fs = std::filesystem;
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) throw std::runtime_error("não foi possível gravar " + path);

    std::error_code ignored;
    fs::permissions(path, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace, ignored);

    file.write(content.data(), static_cast<std::streamsize>(content.size()));
    if (!file) throw std::runtime_error("falha ao gravar " + path);
}

}  // namespace sentinela::cli
