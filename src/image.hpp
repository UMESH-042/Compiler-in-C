#pragma once
#include "compiler.hpp"
#include <cstdint>
#include <map>

using Byte = std::uint8_t;
using Bytes = std::vector<Byte>;

// Addresses in the encoder are relative to the start of the code section.
using Symbols = std::map<std::string, std::size_t>;
struct Imports {
    Bytes data;
    Symbols slots;
    std::uint32_t iat_rva = 0;
};
Imports windows_imports(std::size_t code_size);
Bytes package(const Bytes& code, const Imports& imports, Target target);
void save_image(const Bytes& image, const std::string& output);
