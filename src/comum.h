#pragma once
// Tipos pequenos usados em todo o jogo: vetor, cor, retângulo e sorteio.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

#ifdef _WIN32
#define BARRA L"\\"
#else
#define BARRA L"/"
#include <strings.h>
#define sscanf_s sscanf
#define _strnicmp strncasecmp
#endif

constexpr float PI = 3.14159265f, TAU = PI * 2.0f;

struct V2 {
	float x = 0, y = 0;
	V2() = default;
	constexpr V2(float a, float b) : x(a), y(b) {}
	V2 operator+(V2 o) const { return {x + o.x, y + o.y}; }
	V2 operator-(V2 o) const { return {x - o.x, y - o.y}; }
	V2 operator*(float s) const { return {x * s, y * s}; }
	V2 operator-() const { return {-x, -y}; }
	V2& operator+=(V2 o) { x += o.x; y += o.y; return *this; }
	bool operator==(const V2& o) const { return x == o.x && y == o.y; }
	bool zero() const { return x == 0 && y == 0; }
	float len() const { return std::sqrt(x * x + y * y); }
	V2 norm() const { float l = len(); return l < 1e-6f ? V2{} : V2{x / l, y / l}; }
	float dot(V2 o) const { return x * o.x + y * o.y; }
	V2 side() const { return {y, -x}; }
	float angle() const { return std::atan2(y, x); }
	float dist(V2 o) const { return (*this - o).len(); }
	/// Anda até "to" sem passar do ponto.
	V2 toward(V2 to, float step) const { V2 d = to - *this; float l = d.len(); return l <= step || l < 1e-6f ? to : *this + d * (step / l); }
	static V2 dir(float a) { return {std::cos(a), std::sin(a)}; }
};

struct V2i {
	int x = 0, y = 0;
	V2i operator+(V2i o) const { return {x + o.x, y + o.y}; }
	V2i operator-(V2i o) const { return {x - o.x, y - o.y}; }
	bool operator==(const V2i& o) const { return x == o.x && y == o.y; }
	bool operator<(const V2i& o) const { return y != o.y ? y < o.y : x < o.x; }
};

struct Rect {
	float x = 0, y = 0, w = 0, h = 0;
	bool has(V2 p) const { return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h; }
	Rect grow(float g) const { return {x - g, y - g, w + g * 2, h + g * 2}; }
};

struct Col {
	float r = 1, g = 1, b = 1, a = 1;
	Col fade(float k) const { return {r, g, b, a * k}; }
	Col mul(float k) const { return {r * k, g * k, b * k, a}; }
	static Col mix(Col p, Col q, float t) { return {p.r + (q.r - p.r) * t, p.g + (q.g - p.g) * t, p.b + (q.b - p.b) * t, p.a + (q.a - p.a) * t}; }
};

/// Cor a partir de "rrggbb".
inline Col hex(const char* s, float a = 1.0f) {
	unsigned v = (unsigned)std::strtoul(s, nullptr, 16);
	return {((v >> 16) & 255) / 255.0f, ((v >> 8) & 255) / 255.0f, (v & 255) / 255.0f, a};
}

const Col WHITE{1, 1, 1, 1};
const Col INK = hex("120b16"), PAPER = hex("eadfca"), GOLD = hex("f0ce76"), DIM = hex("8f8078"), GOOD = hex("9ccf6a"), BAD = hex("e0685a");

std::mt19937& dice();
inline float rnd() { return std::uniform_real_distribution<float>(0.0f, 1.0f)(dice()); }
inline float rnd(float a, float b) { return a + (b - a) * rnd(); }
inline int rndi(int a, int b) { return std::uniform_int_distribution<int>(a, b)(dice()); }
inline float toward(float v, float to, float step) { return v < to ? std::min(to, v + step) : std::max(to, v - step); }
inline float sgn(float v) { return v > 0 ? 1.0f : v < 0 ? -1.0f : 0.0f; }

std::string format(const char* f, ...);
/// Pasta que contém art/, audio/ e shaders/. Termina com barra.
const std::wstring& root();
std::wstring wide(const std::string& utf8);
std::string narrow(const std::wstring& w);
std::string read_file(const std::wstring& path);
/// Arquivo do jogo, como "art/hero.png": do próprio programa, se ele foi empacotado (ferramentas/Pacote.cs), ou da pasta.
std::string read_asset(const std::string& name);
bool packed();
