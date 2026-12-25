#pragma once
// Os pinceis das cutscenes: formas de luz, imagens livres e contas de movimento.
#include "video.h"

namespace cena {
using video::cine;

// ---------- contas ----------

inline float ease(float x) { return x * x * (3 - 2 * x); }
inline float quick(float x) { return 1 - (1 - x) * (1 - x) * (1 - x); }
inline float mix(float a, float b, float k) { return a + (b - a) * k; }
inline V2 mix(V2 a, V2 b, float k) { return a + (b - a) * k; }
inline float dice_at(int i, int s) { float v = std::sin(i * 127.1f + s * 311.7f) * 43758.547f; return v - std::floor(v); }      // sempre o mesmo sorteio
inline Col tint(int i) {
	static const Col c[4] = {{1.3f, 1.35f, 1.5f, 1}, {0.45f, 1.0f, 1.5f, 1}, {0.75f, 0.5f, 1.6f, 1}, {1.5f, 0.6f, 1.25f, 1}};
	return c[i & 3];
}

// ---------- desenho ----------

/// Forma de luz com os lados "ax" e "ay"; veja os tipos em ps_traco (shaders/cena.glsl).
inline void shape(Batch& b, V2 c, V2 ax, V2 ay, Col col, int kind, float p = 0, float q = 0, float r = 0) {
	Vertex v[4];
	for (int i = 0; i < 4; i++) {
		v[i].uv = {i % 2 ? 1.0f : -1.0f, i / 2 ? 1.0f : -1.0f};
		v[i].pos = c + ax * v[i].uv.x + ay * v[i].uv.y;
		v[i].color = col;
		v[i].fx[0] = (float)kind;
		v[i].fx[1] = p;
		v[i].fx[2] = q;
		v[i].fx[3] = r;
	}
	b.quad(video::white(), v);
}
enum { SPOT, BEAM, RING, RUNES, STAR, BURST, SPEED };
inline void round(Batch& b, V2 c, float r, Col col, int kind, float p = 0, float q = 0, float s = 0, float flat = 1) { shape(b, c, {r, 0}, {0, r * flat}, col, kind, p, q, s); }

inline void beam(Batch& b, V2 from, V2 to, float half, Col col, float wobble = 0, float taper = 0) {
	V2 n = (to - from).norm().side() * half;
	Vertex v[4];
	for (int i = 0; i < 4; i++) {
		v[i].uv = {i % 2 ? 1.0f : 0.0f, i / 2 ? 1.0f : -1.0f};
		v[i].pos = (i % 2 ? to : from) + n * v[i].uv.y;
		v[i].color = col;
		v[i].fx[0] = BEAM;
		v[i].fx[1] = wobble;
		v[i].fx[2] = taper;
	}
	b.quad(video::white(), v);
}

/// Imagem com o pé em "at". "solid" de 0 a 1 vira silhueta; "shine" acende o que brilha sozinho.
inline void figure(Batch& b, Tex* tex, Rect s, V2 foot, V2 at, float scale, Col col, float rot = 0, bool flip = false, float solid = 0, float shine = 1) {
	float c = std::cos(rot), n = std::sin(rot);
	Vertex v[4];
	for (int i = 0; i < 4; i++) {
		bool right = i % 2, low = i / 2;
		V2 l = V2((right ? s.w : 0) - foot.x, (low ? s.h : 0) - foot.y) * scale;
		v[i].pos = at + V2(l.x * c - l.y * n, l.x * n + l.y * c);
		v[i].uv = {(s.x + (right != flip ? s.w : 0)) / tex->w, (s.y + (low ? s.h : 0)) / tex->h};
		v[i].color = col;
		v[i].fx[0] = solid;
		v[i].fx[1] = shine;
	}
	b.quad(tex, v);
}

}  // namespace cena
