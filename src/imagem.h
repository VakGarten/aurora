#pragma once
#include "comum.h"

namespace imagem {
bool inflate(const uint8_t* from, size_t n, uint8_t* to, size_t size);
bool read(const std::string& file, int& w, int& h, std::vector<uint8_t>& rgba);
std::string write(int w, int h, const std::vector<uint8_t>& rgba);
}
