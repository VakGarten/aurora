#pragma once
// Teste automático: joga sozinho seguindo um arquivo de texto (Aurora.exe --roteiro arquivo --saida pasta).
#include "comum.h"

namespace script {
bool load(const std::wstring& file, const std::wstring& out);
bool running();
void step();            // antes de cada quadro
void after();           // depois de desenhar: tira as fotos pedidas
int failures();
}  // namespace script
