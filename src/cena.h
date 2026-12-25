#pragma once
// As cutscenes: a da Quebra-Mundos (cena.cpp) e as dos golpes especiais dos chefes (especial.cpp).
#include <string>
struct Boss;

namespace cena {
extern bool on;
void play();                 // Quebra-Mundos: começa; o jogo volta sozinho no fim (E ou Esc pulam)
/// Golpe especial de um chefe. Inteira na primeira vez que você a vê; depois, só a abertura e o nome.
/// "line" é a frase embaixo da placa; o nome do golpe está pintado nela.
void special(Boss* boss, const std::string& line);
void draw();                 // monta o quadro atual, depois do mundo e antes de video::render
float now();                 // tempo da cena, em segundos (-1 fora dela)
bool special_draw();         // falso se não há um especial na tela
float special_now();
}  // namespace cena
