#pragma once
// Sons e música com XAudio2. Use sfx::play("coin") ou sfx::music("music_boss").
#include "comum.h"

namespace sfx {
void init(bool silent);
void play(const std::string& name, float vary = 0.06f, float db = -8.0f);
void music(const std::string& track);
void cue(const std::string& name, float db = -4.0f);   // som longo de uma cena; só um por vez
void cue_stop();
float cue_time();            // segundos já tocados, ou -1 se não há som
void hush(bool on);          // abaixa a música sem trocar de faixa
void update(float dt);
void volume(float v);        // volume geral, de 0 a 1
float volume();
void close();
}  // namespace sfx
