#pragma once
// Fluxo do jogo: título, troca de mapa, conversas, loja, pausa, derrota e final.
#include "mundo.h"

namespace story {
extern std::unique_ptr<World> world;
extern bool playing, busy, paused, quit;
void begin();                                    // abre o título
void update();                                   // teclas de pausa e inventário
bool free();                                     // o jogador está no controle?
void travel(const std::string& map, const std::string& at);
bool restart(bool back);                         // recomeça do zero, ou volta ao jogo de antes; falso se não deu
void interact(Spot* s);
void player_died();
void boss_intro(const std::string& id);
void boss_down(const std::string& id, V2 at);    // prêmio e cena de depois da luta
void shout(const std::string& text);              // fala curta de um chefe no meio da luta, sem parar o jogo
void night_falls();                              // o segundo ato começa
void got_crystal();
extern float real_dt, stop;                      // tempo real do último quadro; tempo que falta do congelamento
void lock();                                     // evita que o botão do menu vire um golpe
bool locked();
void face_death(const std::string& id);          // o último chefe não morre: escolhe-se
void hitstop(float seconds);                     // congela a ação por um instante
}  // namespace story
