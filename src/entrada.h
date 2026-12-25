#pragma once
// Teclado, mouse e controle (XInput), traduzidos para ações do jogo.
#include "comum.h"

enum Act { UP, DOWN, LEFT, RIGHT, ATTACK, MAGIC, DASH, INTERACT, POTION, BAG_KEY, PAUSE, ACT_COUNT };

namespace input {
// chamadas pela janela
void key(int vk, bool down);
void mouse_button(int button, bool down);
void mouse_move(V2 p);
void wheel(int steps);
void character(wchar_t c);
void focus(bool on);         // sem a janela na frente, nada fica apertado e o controle é de outro programa
void begin_frame();          // lê o controle
void end_frame();            // esquece o que foi apertado neste quadro

// chamadas pelo jogo
bool pressed(Act a);         // apertado neste quadro
bool down(Act a);
bool by_mouse();             // o botão do mouse está segurado
V2 move();
V2 mouse();                  // em unidades do jogo (320x180)
bool clicked();
int wheel_steps();
bool key_hit(int vk);
const std::wstring& typed();
void block(bool on);         // o console aberto rouba o teclado
void hold(bool on);          // só vale "down": usado nos passos extras do tempo acelerado
void force(Act a, bool on);  // usado pelo teste automático
void tap(Act a);
void click_at(V2 p);
}  // namespace input
