#pragma once
// Console de admin: F1 ou a tecla ' (aspas, abaixo do Esc).
#include "comum.h"

namespace console {
extern bool open;
void update(float dt);                           // abre, fecha e lê o que é digitado
void draw();
/// Executa uma linha ("dar pocao 5") e devolve a resposta.
std::string run(const std::string& line);
}  // namespace console
