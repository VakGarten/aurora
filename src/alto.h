#pragma once
#include "comum.h"

struct Wave { int rate = 0, channels = 0; const int16_t* at = nullptr; size_t frames = 0; };

namespace alto {
struct Voice;
bool open();
void close();
void master(float v);
Voice* start(const Wave& w, bool loop, float vol, float pitch);
void loud(Voice* v, float vol);
bool over(Voice* v);
double heard(Voice* v);
void stop(Voice* v);
}
