// Cutscene da Quebra-Mundos. Tudo é calculado a partir de "t" (segundos desde o começo), então qualquer
// momento pode ser ajustado mexendo só nos números daqui. O som está em ferramentas/CosmosSom.cs, nos mesmos tempos.
#include "cena.h"
#include "entrada.h"
#include "historia.h"
#include "hud.h"
#include "jogo.h"
#include "pincel.h"
#include "som.h"
#include <array>

namespace cena {
bool on = false;

constexpr float EYES = 2.2f, RAISE = 4.6f, NAME = 5.2f, CUT = 6.6f, HUSH = 6.95f, SHATTER = 9.6f, GIANT = 13.0f, SWING = 16.4f, NOVA = 17.2f,
	WHITEOUT = 18.35f, BACK = 18.4f, REBUILT = 20.6f, END = 22.0f;
constexpr float CRACKS[3] = {7.9f, 8.5f, 9.0f}, REACH[3] = {46, 112, 330};       // três estalos, cada um chega mais longe
constexpr float LINE_ANGLE = -0.34f, SKY_ANGLE = -0.46f;                         // inclinação dos dois cortes

static float t = -1, before = -1, jolt = 0;
static bool changed = false;                     // as barreiras já sumiram
static V2 spot;                                  // o pé do herói no mundo
using video::cine;

float now() { return !on ? -1 : special_now() >= 0 ? special_now() : t; }

// ---------- contas pequenas ----------

static float pulse(float at, float len) { return t < at ? 0.0f : std::max(0.0f, 1 - (t - at) / len); }
static float part(float a, float b) { return std::clamp((t - a) / (b - a), 0.0f, 1.0f); }
static bool passed(float x) { return before < x && t >= x; }

// ---------- desenho ----------

enum Pose { IDLE = 0, RAISING = 8, HOLD = 9, CUTTING = 10 };
static void hero(Batch& b, int row, int frame, V2 at, float size, Col col = WHITE, float rot = 0) {
	figure(b, video::tex("hero_cosmo"), {frame * 96.0f, row * 3 * 96.0f, 96, 96}, {48, 68}, at, size * 0.5f, col, rot);
}
static int loop(int frames, float fps) { return (int)(t * fps) % frames; }

static void subtitle(const std::string& s, float a, float b) {
	if (t < a || t > b) return;
	float fade = std::min(part(a, a + 0.25f), 1 - part(b - 0.3f, b));
	font::draw(video::ui, 0, 163, font::head(s, (int)((t - a) * 42)), PAPER.fade(fade), 320, CENTRO);
}

// ---------- cacos ----------

struct V3 { float x = 0, y = 0, z = 0; };
struct Shard {
	std::vector<V2> edge;                        // contorno, em volta do centro
	V2 center, fly;
	float dist, inner, depth, spin;              // distância do golpe, raio de dentro, velocidade para o fundo, giro
	V3 axis;
	int crack;                                   // em qual estalo ela racha
};
static std::vector<Shard> shards;

/// Divide a tela em pedaços como vidro batido: miúdos perto do golpe, grandes longe.
static void make_shards(V2 hit) {
	shards.clear();
	std::vector<V2> seeds = {hit};
	V2 along = V2::dir(LINE_ANGLE);
	int id = 0;
	for (float r = 7; r < 400; r *= 1.34f) {
		int n = 7 + (int)(r / 17);
		for (int i = 0; i < n; i++, id++) {
			float a = (i + dice_at(id, 1) * 0.8f) * TAU / n, d = r * (0.82f + 0.36f * dice_at(id, 2));
			V2 p = hit + V2::dir(a) * d;
			if (p.x > -30 && p.y > -30 && p.x < 350 && p.y < 210) seeds.push_back(p);
		}
	}
	for (int i = -9; i <= 9; i++)                // lascas ao longo da linha do corte
		if (i) seeds.push_back(hit + along * (i * 24.0f) + along.side() * ((i % 2 ? 1.0f : -1.0f) * (2.5f + 3 * dice_at(i + 50, 3))));
	for (size_t i = 0; i < seeds.size(); i++) {
		std::vector<V2> poly = {{-16, -16}, {336, -16}, {336, 196}, {-16, 196}};
		for (size_t j = 0; j < seeds.size() && !poly.empty(); j++) {
			if (i == j) continue;
			V2 n = seeds[j] - seeds[i], m = (seeds[i] + seeds[j]) * 0.5f;      // corta pela metade do caminho até o vizinho
			std::vector<V2> cut;
			for (size_t k = 0; k < poly.size(); k++) {
				V2 a = poly[k], b = poly[(k + 1) % poly.size()];
				float da = (a - m).dot(n), db = (b - m).dot(n);
				if (da <= 0) cut.push_back(a);
				if ((da < 0) != (db < 0) && da != db) cut.push_back(a + (b - a) * (da / (da - db)));
			}
			poly.swap(cut);
		}
		if (poly.size() < 3) continue;
		Shard s;
		V2 c;
		for (V2 p : poly) c += p;
		s.center = c * (1.0f / poly.size());
		s.inner = 1e9f;
		for (size_t k = 0; k < poly.size(); k++) {
			V2 a = poly[k] - s.center, b = poly[(k + 1) % poly.size()] - s.center;
			s.edge.push_back(a);
			s.inner = std::min(s.inner, std::fabs(a.dot((b - a).norm().side())));
		}
		int n = (int)i;
		V2 away = s.center - hit;
		s.dist = away.len();
		s.fly = (away.norm() + V2(dice_at(n, 4) - 0.5f, dice_at(n, 5) - 0.5f) * 0.9f) * mix(46, 128, dice_at(n, 6));
		s.depth = mix(-150, 260, dice_at(n, 7));
		s.spin = mix(1.6f, 6.5f, dice_at(n, 8)) * (dice_at(n, 9) < 0.5f ? -1 : 1);
		V3 x{dice_at(n, 10) - 0.5f, dice_at(n, 11) - 0.5f, (dice_at(n, 12) - 0.5f) * 0.5f};
		float l = std::sqrt(x.x * x.x + x.y * x.y + x.z * x.z) + 1e-4f;
		s.axis = {x.x / l, x.y / l, x.z / l};
		s.crack = s.dist < REACH[0] ? 0 : s.dist < REACH[1] * (0.8f + 0.4f * dice_at(n, 13)) ? 1 : 2;
		shards.push_back(s);
	}
}

static V3 turn(V3 p, V3 k, float a) {
	float c = std::cos(a), s = std::sin(a), d = (k.x * p.x + k.y * p.y + k.z * p.z) * (1 - c);
	return {p.x * c + (k.y * p.z - k.z * p.y) * s + k.x * d, p.y * c + (k.z * p.x - k.x * p.z) * s + k.y * d, p.z * c + (k.x * p.y - k.y * p.x) * s + k.z * d};
}

/// Um caco: frente, verso e os lados cortados. "s" é quanto já voou; "gap" abre a rachadura; "slip" escorrega na linha do corte.
static void glass(const Shard& s, float fly, float gap, float glow, V2 slip, float seen) {
	constexpr float EYE = 190;                   // distância da câmera até a vidraça
	const float turned = s.spin * fly, thick = fly > 0.002f ? 1.1f + std::min(1.6f, s.inner * 0.12f) : 0.0f;
	const float keep = std::max(0.25f, 1 - gap / std::max(s.inner, 0.6f));
	const V3 move{s.center.x + s.fly.x * fly + slip.x, s.center.y + s.fly.y * fly + slip.y, s.depth * fly};
	bool behind = false;
	auto place = [&](V2 e, float z) {
		V3 p = turn({e.x * keep, e.y * keep, z}, s.axis, turned);
		float w = (EYE + move.z + p.z) / EYE;
		if (w < 0.14f) { behind = true; w = 0.14f; }
		std::array<float, 4> r{160 + (move.x + p.x - 160) / w, 90 + (move.y + p.y - 90) / w, std::clamp((w - 0.1f) / 5 * 2 - 1, -1.0f, 1.0f), w};
		return r;
	};
	auto face = [&](V3 n) { V3 r = turn(n, s.axis, turned); return V3{r.x, r.y, -r.z}; };      // no shader, z aponta para quem olha
	auto light = [](V3 n) { return 0.42f + 0.90f * std::max(0.0f, n.x * 0.45f - n.y * 0.62f + n.z * 0.64f); };
	std::vector<Glass> out;
	auto vertex = [&](const std::array<float, 4>& p, V2 e, float rim, V3 n, float side) {
		Glass g{{p[0], p[1], p[2], p[3]}, {(s.center.x + e.x) / 320, (s.center.y + e.y) / 180}, {light(n), rim, glow, seen}, {n.x, n.y, n.z, side}};
		out.push_back(g);
	};
	V3 front = face({0, 0, -1}), back = face({0, 0, 1});
	auto mf = place({}, -thick / 2), mb = place({}, thick / 2);
	for (size_t k = 0; k < s.edge.size(); k++) {
		V2 a = s.edge[k], b = s.edge[(k + 1) % s.edge.size()];
		auto af = place(a, -thick / 2), bf = place(b, -thick / 2);
		vertex(mf, {}, s.inner, front, 0);
		vertex(af, a, 0, front, 0);
		vertex(bf, b, 0, front, 0);
		if (thick <= 0) continue;
		auto ab = place(a, thick / 2), bb = place(b, thick / 2);
		vertex(mb, {}, s.inner, back, 2);
		vertex(ab, a, 0, back, 2);
		vertex(bb, b, 0, back, 2);
		V2 o = (b - a).norm().side();
		V3 n = face({o.x, o.y, 0});
		for (auto& [p, e] : {std::pair{af, a}, {bf, b}, {ab, a}, {ab, a}, {bf, b}, {bb, b}}) vertex(p, e, 9, n, 1);
	}
	if (!behind) cine.glass.insert(cine.glass.end(), out.begin(), out.end());
}

static void draw_glass() {
	V2 along = V2::dir(LINE_ANGLE), side = along.side();
	V2 hit = shards[0].center;
	bool back = t >= BACK;
	for (size_t i = 0; i < shards.size(); i++) {
		const Shard& s = shards[i];
		float fly = 0, gap = 0, glow = 0, seen = 1;
		V2 slip = along * ((s.center - hit).dot(side) > 0 ? 1.3f : -1.3f) * (back ? 0.0f : quick(part(CRACKS[s.crack], CRACKS[s.crack] + 0.1f)));
		if (back) {                              // o filme ao contrário: os de fora chegam antes
			float late = (1 - std::min(1.0f, s.dist / 210)) * 0.45f + dice_at((int)i, 20) * 0.12f;
			float k = std::clamp((t - BACK - late) / 1.55f, 0.0f, 1.0f);
			fly = 1.55f * std::pow(1 - ease(k), 1.7f);
			gap = 0.5f * (1 - part(REBUILT - 0.15f, REBUILT));
			glow = 0.75f * (1 - part(REBUILT - 0.1f, REBUILT + 0.25f)) + 0.6f * pulse(REBUILT, 0.35f);
		} else {
			for (int c = s.crack; c < 3; c++) {
				float since = t - CRACKS[c] - (c == s.crack ? s.dist / (REACH[c] * 9) : 0.0f);
				if (since < 0) continue;
				gap += (0.16f + 0.17f * c) * quick(std::min(1.0f, since / 0.08f));
				glow = std::max(glow, 0.6f + 1.0f * std::max(0.0f, 1 - since / 0.35f));
			}
			float x = t - SHATTER - s.dist / 1300;
			if (x > 0) {                         // estoura, fica em câmera lenta e depois vai embora
				fly = 0.36f * (1 - std::exp(-x * 7)) + 0.115f * x + 0.55f * std::pow(std::max(0.0f, x - 1.75f), 2.4f);
				glow = mix(glow, 0.35f, std::min(1.0f, x * 2));
				seen = 1 - part(12.45f, 12.95f);
			}
		}
		if (seen > 0) glass(s, fly, gap, glow, slip, seen);
	}
}

// ---------- as cenas, na ordem ----------

/// 0 a 2,2 s: a poeira das estrelas é sugada para a lâmina.
static void gather(V2 foot, float size) {
	V2 blade = foot + V2(-9, -8) * size;
	cine.b.world = {mix(1, 0.28f, ease(part(0.1f, 1.8f))), mix(1, 0.55f, ease(part(0.1f, 1.8f))), 1, 0};
	float power = part(0.3f, 2.1f);
	for (int i = 0; i < 110; i++) {
		float born = dice_at(i, 1) * 1.35f + 0.1f, u = (t - born) / 0.85f;
		if (u <= 0 || u >= 1) continue;
		auto at = [&](float k) { return blade + V2::dir(dice_at(i, 2) * TAU + k * 2.1f) * V2(190 * std::pow(1 - k, 1.6f), 0).x; };
		V2 p = at(u), q = at(std::max(0.0f, u - 0.06f));
		if (t > EYES) break;
		beam(cine.top_light, q, p, 0.9f, tint(i).mul(0.9f * u), 0, 1);
		round(cine.top_light, p, 1.6f, tint(i).mul(1.2f), i % 7 ? SPOT : STAR);
	}
	round(cine.light, foot, 26 * size * (0.4f + 0.6f * power), {0.30f, 0.32f, 1.0f, 0.55f * power}, SPOT, 0, 0, 0, 0.5f);
	round(t < EYES ? cine.top_light : cine.light, blade, 13 * size * power, {0.5f, 0.75f, 1.5f, 0.6f * power}, SPOT);
	for (float beat : {0.45f, 1.15f, 1.8f}) {
		float k = part(beat, beat + 0.55f);
		if (k > 0 && k < 1) round(cine.light, foot, 95 * quick(k), Col{0.5f, 0.55f, 1.4f, 1}.mul(0.8f * (1 - k)), RING, 0.92f, 0.07f, 0, 0.55f);
		cine.b.fx.a += pulse(beat, 0.25f) * 0.018f;
	}
	float dim = t < EYES ? 1.0f : mix(0.12f, 1, part(4.42f, 4.6f));      // some atrás do olhar
	hero(cine.top_art, IDLE, loop(8, 7), foot, size, WHITE.mul(dim).fade(part(0.15f, 0.45f)));
}

/// 2,2 a 4,6 s: o olhar. Fecha, abre, e a íris vira uma galáxia.
static void eyes() {
	float h = std::round(84 * quick(part(EYES, EYES + 0.22f)) * (1 - ease(part(4.35f, 4.47f))) * 0.5f) * 2;
	cine.top_art.rect({0, 0, 320, 180}, {0.02f, 0.01f, 0.05f, 0.62f * std::min(part(EYES, EYES + 0.2f), 1 - part(4.4f, 4.55f))});
	int f = t < 2.9f ? 0 : t < 2.97f ? 1 : t < 3.40f ? 2 : t < 3.45f ? 1 : t < 3.52f ? 0 : t < 3.58f ? 1 : 3;
	float y = 90 - h / 2;
	Tex* e = video::tex("olhos");
	if (h > 0) cine.top_art.image(e, {0, f * 84 + 42 - h / 2, 320, h}, {0, y, 320, h});
	for (Vertex& v : cine.top_art.v) v.fx[1] = 0.8f;
	float white = 1 + 2 * pulse(EYES, 0.3f) + 3 * pulse(4.35f, 0.2f);
	if (h > 0 || t < 4.55f) {
		beam(cine.top_light, {0, y - 1}, {320, y - 1}, 1.6f, Col{0.5f, 0.8f, 1.4f, 1}.mul(white));
		beam(cine.top_light, {0, y + h + 1}, {320, y + h + 1}, 1.6f, Col{0.7f, 0.5f, 1.5f, 1}.mul(white));
	}
	for (float q : {30.0f, 150.0f}) shape(cine.top_light, {160, q}, {160, 0}, {0, 15}, {0.35f, 0.42f, 1.0f, 0.5f * std::min(part(2.3f, 2.6f), 1 - part(4.2f, 4.35f))}, SPEED, 11, q < 90 ? 1.0f : -1.0f);
	for (V2 eye : {V2(109, 90), V2(211, 90)}) {
		float g = pulse(2.97f, 0.35f);
		if (g > 0) round(cine.top_light, eye + V2(-6, -7), 30 * quick(1 - g) + 4, Col{1.2f, 1.4f, 1.5f, 1}.mul(g), STAR);
		if (t < 3.56f || h <= 0) continue;
		float k = quick(part(3.56f, 3.95f)), out = 1 - part(4.3f, 4.42f), o = eye.x < 160 ? -1.0f : 1.0f;
		round(cine.top_light, eye, 34, {0.34f, 0.26f, 1.0f, 0.55f * k * out}, SPOT);
		round(cine.top_light, eye, 60 * k, {0.6f, 0.9f, 1.5f, 0.85f * out}, STAR);
		beam(cine.top_light, eye + V2(9 * o, 0), eye + V2((9 + 175 * k) * o, -34 * k), 2.6f, {0.55f, 0.65f, 1.6f, 0.9f * out}, 0.5f, 1);      // rastro de luz
		for (int i = 0; i < 16; i++) {
			float u = std::fmod(t * 0.9f + dice_at(i, 30), 1.0f);
			round(cine.top_light, eye + V2((dice_at(i, 31) - 0.5f) * 46 + o * u * 20, 14 - u * 46), 1.3f, tint(i).mul((1 - u) * out), SPOT);
		}
	}
}

/// 4,6 a 6,6 s: a espada sobe, o pilar de luz abre e o nome aparece.
static void raise(V2 foot, float size) {
	float power = part(RAISE, CUT), open = quick(part(4.95f, 5.4f));
	cine.b.world = {0.26f, mix(0.5f, 0.26f, power), 1, 0};
	int row = t < 5.15f ? RAISING : HOLD, f = t < 5.15f ? (int)(part(RAISE, 5.15f) * 7.99f) : loop(8, 11);
	V2 tip = foot + V2(-5, -31) * size;
	// círculo de runas no chão e outro no ar
	round(cine.light, foot, 58 * size * (0.8f + 0.2f * open), {0.35f, 0.72f, 1.5f, 0.95f}, RUNES, t * 0.7f, part(4.7f, 5.35f), 0, 0.46f);
	round(cine.light, foot, 60 * size, {0.22f, 0.20f, 0.95f, 0.65f * power}, SPOT, 0, 0, 0, 0.46f);
	round(cine.light, tip, 34 * size * quick(part(5.2f, 5.6f)), {0.95f, 0.5f, 1.5f, 0.8f}, RUNES, -t * 1.1f, part(5.2f, 5.75f));
	// pilar
	float wide = 26 * open * (0.7f + 0.6f * power) + std::sin(t * 41) * 1.2f * open;
	beam(cine.light, foot + V2(0, 4), {foot.x - 4, -30}, wide * 1.6f, {0.26f, 0.20f, 0.95f, 0.55f}, 0.15f);
	beam(cine.light, tip + V2(0, 10), {tip.x, -30}, wide * 0.45f, {0.55f, 0.85f, 1.6f, open}, 0.35f);
	// constelações que se acendem em volta
	for (int c = 0; c < 4; c++) {
		V2 last;
		for (int i = 0; i < 5; i++) {
			int id = c * 5 + i;
			float lit = part(4.95f + id * 0.055f, 5.05f + id * 0.055f);
			V2 p{(c < 2 ? 22.0f : 232.0f) + (i + dice_at(id, 40)) * 14, 34 + (c % 2) * 48 + dice_at(id, 41) * 34};
			round(cine.light, p, 6 + 4 * std::sin(t * 7 + id), tint(id).mul(lit), STAR);
			if (i && lit > 0) beam(cine.light, last, mix(last, p, lit), 0.8f, {0.35f, 0.50f, 1.1f, 0.7f});
			last = p;
		}
	}
	// pedras e luz subindo do chão
	for (int i = 0; i < 46; i++) {
		float u = std::fmod((t - RAISE) * mix(0.5f, 1.2f, dice_at(i, 50)) + dice_at(i, 51), 1.0f);
		V2 p = foot + V2((dice_at(i, 52) - 0.5f) * 150, (dice_at(i, 53) - 0.5f) * 40 - u * u * 120 * power - 2);
		float z = 1 + std::floor(dice_at(i, 54) * 4) * 0.5f;
		if (i % 2) round(cine.light, p, z, tint(i).mul((1 - u) * power * 1.4f), SPOT);
		else {
			cine.art.rect({p.x, p.y, z * 1.6f, z * 1.4f}, Col{0.20f, 0.18f, 0.32f, 1}.fade(std::min(1.0f, (1 - u) * 3) * std::min(1.0f, power * 5)));
			cine.art.rect({p.x, p.y, z * 1.6f, 0.5f}, Col{0.5f, 0.6f, 1.1f, 1}.fade(std::min(1.0f, (1 - u) * 3) * std::min(1.0f, power * 5)));
		}
	}
	hero(cine.top_art, row, f, foot, size);
	round(cine.top_light, tip + V2(1, 8), 8 + 14 * power + 26 * pulse(5.2f, 0.4f), {0.8f, 1.0f, 1.6f, 0.7f * open}, STAR);
	float ring = part(5.2f, 5.75f);
	if (ring > 0 && ring < 1) round(cine.top_light, tip, 210 * quick(ring), Col{0.6f, 0.8f, 1.6f, 1}.mul(1 - ring), RING, 0.94f, 0.05f);
	shape(cine.top_light, {160, 90}, {190, 0}, {0, 190}, {0.35f, 0.40f, 0.95f, 0.6f * power * power}, BURST, 0.42f);
	if (t > NAME && t < CUT) {
		float k = quick(part(NAME, NAME + 0.16f)), a = 1 - part(6.35f, 6.55f);
		float slide = (1 - k) * 70;
		video::ui.rect({0, 122, 320 * k, 27}, {0.03f, 0.01f, 0.08f, 0.62f * a});
		video::ui.rect({0, 122, 320 * k, 1}, {0.5f, 0.9f, 1, a});
		video::ui.rect({320 - 320 * k, 148, 320 * k, 1}, {0.85f, 0.5f, 1, a});
		font::draw(video::ui, slide + 1.5f, 121, "QUEBRA-MUNDOS", {0.75f, 0.25f, 1, a * k * 0.9f}, 320, CENTRO, 2, false);
		font::draw(video::ui, -slide - 1.5f, 121, "QUEBRA-MUNDOS", {0.2f, 0.85f, 1, a * k * 0.9f}, 320, CENTRO, 2, false);
		font::draw(video::ui, 0, 121, "QUEBRA-MUNDOS", {1, 1, 1, a * k}, 320, CENTRO, 2, false);
	}
	subtitle("A lâmina que corta o próprio céu", 5.45f, 6.55f);
}

/// 6,6 a 9,6 s: o golpe, o silêncio e as rachaduras.
static void cut_and_crack(V2 foot) {
	V2 d = V2::dir(LINE_ANGLE), hit = foot + V2(0, -14);
	cine.b.world = {0.18f, mix(0.62f, 0.75f, part(CRACKS[0], SHATTER)), 1.5f, 0.35f * part(CRACKS[0], CRACKS[2])};
	hero(cine.top_art, CUTTING, std::min(5, 2 + (int)((t - CUT) * 16)), foot, 1);
	float grow = quick(part(CUT, CUT + 0.07f)), thin = mix(7, 0.7f, quick(part(CUT + 0.05f, HUSH)));
	float fade = t < HUSH ? 1.6f : 0.85f * (1 - part(7.3f, 7.9f));
	if (fade > 0) beam(cine.top_light, hit - d * (400 * grow), hit + d * (400 * grow), thin, Col{0.75f, 1.0f, 1.6f, 1}.mul(fade));
	for (int c = 0; c < 3; c++) {
		float k = pulse(CRACKS[c], 0.4f);
		if (k <= 0) continue;
		round(cine.top_light, hit, 24 + 60 * c + 40 * (1 - k), Col{0.5f, 0.75f, 1.6f, 1}.mul(0.45f * k), SPOT);
		for (int i = 0; i < 26 + c * 22; i++) {      // lasquinhas que saltam a cada estalo
			int id = i + c * 100;
			float u = 1 - k, r = (0.15f + dice_at(id, 60)) * std::min(150.0f, REACH[c]);
			V2 p = hit + V2::dir(dice_at(id, 61) * TAU) * r + V2((dice_at(id, 62) - 0.5f) * 30 * u, u * u * 46 - u * 22);
			round(cine.top_light, p, 1.2f, tint(id).mul(k * 1.5f), i % 5 ? SPOT : STAR, 0, 0, 0);
		}
	}
	float tremble = part(9.1f, SHATTER);             // a última subida, antes de tudo ceder
	shape(cine.top_light, {160, 90}, {190, 0}, {0, 190}, {0.45f, 0.6f, 1.3f, 0.6f * tremble * tremble}, BURST, 0.46f);
}

/// 9,6 a 13 s: o vidro voa e o espaço aparece. O herói flutua sem chão.
static void open_space(V2 foot) {
	float k = ease(part(9.75f, 11.3f)), leave = part(12.5f, 12.98f);
	cine.b.world = {mix(0.25f, 1, part(SHATTER, 9.8f)), 1, 1, 1};
	cine.b.space = {t - SHATTER, 1.15f, pulse(SHATTER, 0.7f) * 0.9f + leave * leave * 1.3f, 1};
	cine.b.galaxy = {82 - (t - SHATTER) * 3, -34, 40, t * 0.10f};
	cine.b.galaxy2 = {ease(part(9.7f, 10.6f)) * (1 - leave), 0, 0.44f, 0};
	cine.b.planet = {-98 + (t - SHATTER) * 5, 16, 34, ease(part(9.6f, 10.2f)) * (1 - ease(leave))};
	V2 at = mix(foot, V2(160, 128 + std::sin(t * 1.9f) * 2.5f), k) + V2(0, -230 * leave * leave * leave);
	float size = mix(1, 2, k);
	int row = t < 10.15f ? CUTTING : IDLE, f = t < 10.15f ? 5 : loop(8, 6);
	round(cine.light, at + V2(0, -16 * size), 40 * size, {0.30f, 0.26f, 0.95f, 0.55f * k}, SPOT);
	if (leave > 0) beam(cine.light, at + V2(0, -10), at + V2(0, 210 * leave), 11 * leave, {0.5f, 0.75f, 1.6f, 1}, 0.2f, 0.4f);
	hero(cine.top_art, row, f, at, size, WHITE, std::sin(t * 1.3f) * 0.07f * k);
	for (int i = 0; i < 40; i++) {                   // poeira de vidro parada no ar
		float x = std::fmod(dice_at(i, 70) * 340 + (t - SHATTER) * mix(3, 13, dice_at(i, 71)), 340.0f) - 10, y = 24 + dice_at(i, 72) * 134 + std::sin(t + i) * 3;
		float glint = std::pow(std::max(0.0f, std::sin(t * mix(1.5f, 4, dice_at(i, 73)) + i)), 9.0f);
		round(cine.top_light, {x, y}, 1 + 6 * glint, tint(i).mul(0.35f + glint) .fade(part(SHATTER, 10.0f) * (1 - leave)), glint > 0.2f ? STAR : SPOT);
	}
	round(cine.top_light, foot + V2(0, -14), 280 * quick(part(SHATTER, 10.2f)), Col{0.6f, 0.85f, 1.6f, 1}.mul(1 - part(SHATTER, 10.2f)), RING, 0.93f, 0.07f);
	subtitle("Toda barreira é só vidro diante das estrelas.", 10.5f, 12.45f);
}

/// 13 a 18,4 s: diante da galáxia. A espada vira um feixe e corta tudo ao meio.
static void giant() {
	float power = part(13.3f, SWING), after = part(SWING, NOVA), boom = part(NOVA, WHITEOUT);
	V2 core{160, 68}, foot{160, 204 - 6 * ease(part(GIANT, 15.5f)) };
	cine.world = false;
	cine.b.world = {1, 1, 1, 0};
	cine.b.space = {(t - GIANT) * 0.6f + 5, 1.05f, pulse(GIANT, 0.6f) * 1.2f, 1};
	cine.b.galaxy = {0, core.y - 90, mix(84, 106, ease(part(GIANT, SWING))), 3 + t * 0.14f};
	cine.b.galaxy2 = {1 - part(17.3f, 17.7f), t < 16.55f ? 0.0f : 0.5f + 4.5f * quick(part(16.55f, NOVA)) + 70 * boom * boom, 0.56f, SKY_ANGLE};
	if (t >= NOVA) cine.b.nova = {0, core.y - 90, 6 + 250 * quick(boom), 0.5f + 1.3f * part(NOVA, 17.4f)};
	// círculos mágicos em volta do céu
	float gone = 1 - part(SWING, 16.6f);
	round(cine.far_light, core, 92, {0.42f, 0.62f, 1.5f, 0.55f * gone}, RUNES, t * 0.35f, part(13.9f, 15.0f));
	round(cine.far_light, core, 128, {0.85f, 0.45f, 1.4f, 0.40f * gone}, RUNES, -t * 0.22f, part(14.6f, 15.8f));
	// o herói enorme, de costas
	int f = t < SWING - 0.06f ? loop(8, 9) : 8 + std::min(5, (int)((t - SWING + 0.06f) * 17));
	float dark = part(NOVA, 17.45f);
	figure(cine.art, video::tex("hero_gigante"), {(f % 7) * 400.0f, (f / 7) * 420.0f, 400, 420}, {200, 326}, foot, 0.5f, Col::mix(WHITE, {0.02f, 0.01f, 0.06f, 1}, dark), 0, false, dark);
	V2 hilt = foot + V2(20, -94), tip = foot + V2(25.6f, -156), way = (tip - hilt).norm();
	if (t < SWING) {
		float grow = ease(part(13.4f, 14.6f)), wide = 3 + 7 * grow + 15 * power * power;
		beam(cine.light, hilt + way * 8, tip + way * (12 + 190 * grow), wide * 1.9f, {0.30f, 0.22f, 1.1f, 0.7f * grow}, 0.12f);
		beam(cine.light, hilt + way * 8, tip + way * (12 + 190 * grow), wide * 0.75f, {0.65f, 0.95f, 1.7f, grow}, 0.30f);
		round(cine.light, tip, 30 + 46 * power, {0.7f, 0.9f, 1.7f, 0.8f}, STAR);
		for (int i = 0; i < 90; i++) {               // as estrelas entram na lâmina
			float u = std::fmod((t - GIANT) * mix(0.45f, 0.95f, dice_at(i, 80)) + dice_at(i, 81), 1.0f), a = dice_at(i, 82) * TAU;
			auto at = [&](float k) { return tip + V2::dir(a + k * 1.7f) * (210 * std::pow(1 - k, 1.7f)); };
			beam(cine.light, at(std::max(0.0f, u - 0.05f)), at(u), 0.9f, tint(i).mul(u * (0.35f + 0.9f * power)), 0, 1);
		}
		for (int i = 0; i < 3; i++) {                // anéis que se fecham sobre a espada
			float u = std::fmod((t - GIANT) * 0.9f + i / 3.0f, 1.0f);
			round(cine.light, tip, 120 * (1 - u) + 4, Col{0.45f, 0.6f, 1.4f, 1}.mul(u * power), RING, 0.94f, 0.06f);
		}
	}
	V2 d = V2::dir(SKY_ANGLE);
	if (t >= SWING && t < NOVA + 0.2f) {
		float grow = quick(part(SWING, SWING + 0.07f)), thin = mix(15, 0.8f, quick(part(SWING + 0.04f, 16.75f)));
		beam(cine.top_light, core - d * (420 * grow), core + d * (420 * grow), thin, Col{0.9f, 1.1f, 1.7f, 1}.mul(1.6f * (1 - 0.6f * after)));
	}
	shape(cine.light, core, {240, 0}, {0, 240}, {0.40f, 0.42f, 1.0f, 0.6f * power * power * (t < SWING ? 1.0f : 0.0f)}, BURST, 0.40f);
	if (t >= NOVA) for (int i = 0; i < 3; i++) {
		float k = part(NOVA + i * 0.13f, NOVA + 0.75f + i * 0.13f);
		if (k > 0 && k < 1) round(cine.far_light, core, 300 * quick(k), Col{0.8f, 0.9f, 1.7f, 1}.mul(1 - k), RING, 0.95f, 0.05f);
	}
	subtitle("Nem o céu é um limite.", 14.0f, 16.0f);
}

/// 18,4 a 22 s: os cacos voltam, sem as barreiras, e o jogo continua.
static void rebuild(V2 foot) {
	float land = ease(part(18.7f, 20.45f));
	cine.b.world = {1, 1, 1, 1 - part(20.3f, REBUILT)};
	cine.b.space = {(t - BACK) + 12, 1.3f, 0.7f * pulse(BACK, 1.0f), 1};
	cine.b.nova = {0, -22, 260, 1.2f * pulse(BACK, 1.3f)};
	V2 at = mix(V2(160, 104), foot, land);
	float size = mix(2, 1, land), a = 1 - part(20.95f, 21.2f);
	if (t < REBUILT) round(cine.light, at + V2(0, -14 * size), 42 * size, {0.30f, 0.28f, 1.0f, 0.6f}, SPOT);
	hero(cine.top_art, IDLE, loop(8, 7), at, size, WHITE.fade(a));
	for (int i = 0; i < 60; i++) {                   // brilhos que caem com ele
		float u = std::fmod((t - BACK) * mix(0.4f, 0.9f, dice_at(i, 90)) + dice_at(i, 91), 1.0f);
		V2 p{dice_at(i, 92) * 320, 10 + dice_at(i, 93) * 120 + u * 44};
		round(cine.top_light, p, i % 6 ? 1.2f : 4 * (1 - u), tint(i).mul(0.9f * std::sin(u * PI) * (1 - part(20.8f, 21.7f))), i % 6 ? SPOT : STAR);
	}
	float k = part(REBUILT, 21.4f);
	if (k > 0 && k < 1) {
		cine.b.shock = {foot.x, foot.y - 6, 260 * quick(k), 1.4f * (1 - k)};
		round(cine.light, foot, 260 * quick(k), Col{0.5f, 0.8f, 1.5f, 1}.mul(1 - k), RING, 0.95f, 0.05f, 0, 0.8f);
	}
}

void draw() {
	cine.clear();
	cine.on = on;
	if (!on || special_draw()) return;
	const V2 cam = video::scene.cam, middle = cam + V2(160, 90);
	cine.b = {};
	cine.space = t >= CRACKS[0] - 0.1f && t < REBUILT + 0.1f;
	cine.world = true;

	// câmera: chega perto, recua na subida e volta à tela inteira no golpe
	float near_by = t < EYES ? mix(1, 2.5f, ease(part(0.05f, 1.9f))) : t < RAISE ? 2.5f : t < CUT ? mix(2.5f, 1.5f, ease(part(4.75f, 6.2f))) : 1.0f;
	for (float beat : {0.45f, 1.15f, 1.8f}) near_by += 0.05f * pulse(beat, 0.22f);
	float close = std::min(1.0f, (near_by - 1) / 0.5f);
	V2 aim = spot + V2(0, t < RAISE ? -12.0f : mix(-12, -26, ease(part(4.75f, 6.2f))));
	cine.near_by = near_by;
	cine.look = mix(middle, aim, ease(close));
	float shake = 0.4f * part(4.8f, CUT) * (t < CUT) * 3 + 7 * pulse(CUT, 0.32f) + 2.2f * pulse(CRACKS[0], 0.25f) + 3 * pulse(CRACKS[1], 0.28f) + 4.5f * pulse(CRACKS[2], 0.3f) + (t > 9.15f && t < SHATTER ? 1.6f : 0.0f) +
		10 * pulse(SHATTER, 0.6f) + (t > 14.5f && t < SWING ? 2.4f * part(14.5f, SWING) : 0.0f) + 9 * pulse(NOVA, 0.9f) + 4 * pulse(REBUILT, 0.35f);
	V2 tremor{rnd(-shake, shake) * 0.5f, rnd(-shake, shake) * 0.5f};
	cine.roll = t < CUT ? 0.0f : 0.012f * shake * (rnd() - 0.5f);
	cine.look += tremor * (1 / near_by);

	V2 foot = cine.at(spot);
	if (t < RAISE) gather(foot, near_by);
	if (t >= EYES && t < 4.6f) eyes();
	if (t >= RAISE && t < CUT) raise(foot, near_by);
	if (t >= CUT && t < SHATTER) cut_and_crack(foot);
	if (t >= SHATTER && t < GIANT) open_space(foot);
	if (t >= GIANT && t < BACK) giant();
	if (t >= BACK) rebuild(foot);
	if (t >= HUSH && t < GIANT - 0.05f) draw_glass();
	if (t >= BACK && t < REBUILT + 0.3f) draw_glass();

	// clarões, quadros em negativo, borrão de velocidade e grão
	Col& fx = cine.b.fx;
	fx.r = 0.45f * pulse(3.56f, 0.3f) + 0.7f * pulse(4.42f, 0.22f) + 0.5f * pulse(5.2f, 0.22f) + (t > 6.73f ? 0.55f * pulse(6.73f, 0.2f) : 0.0f) + 0.85f * pulse(SHATTER, 0.35f) + pulse(GIANT - 0.03f, 0.5f) * 0.95f +
		0.8f * pulse(NOVA, 0.3f) + (t < BACK ? ease(part(17.65f, 18.3f)) : pulse(BACK, 0.8f)) + 0.55f * pulse(REBUILT, 0.4f) + jolt;
	if (t > 12.7f && t < GIANT) fx.r += 0.95f * part(12.8f, 12.97f);
	fx.g = (t >= CUT && t < 6.66f) || (t >= SWING && t < 16.46f) ? 1.0f : (t >= 6.66f && t < 6.73f) || (t >= 16.46f && t < 16.53f) ? 2.0f : 0.0f;
	fx.b = 0.10f * part(5.6f, CUT) * (t < CUT) + 0.30f * pulse(6.73f, 0.22f) + 0.42f * pulse(SHATTER, 0.4f) + 0.30f * part(12.5f, GIANT) * (t < GIANT) + 0.05f * part(15.0f, SWING) * (t < SWING) + 0.45f * pulse(NOVA, 1.1f);
	fx.a += 0.004f + 0.014f * pulse(CUT, 0.5f) + 0.010f * pulse(CRACKS[1], 0.3f) + 0.016f * pulse(CRACKS[2], 0.3f) + 0.035f * pulse(SHATTER, 0.8f) + 0.008f * part(15.0f, SWING) * (t < SWING) + 0.016f * pulse(NOVA, 1.0f);
	V2 mid = t >= GIANT && t < BACK ? V2(160, 68) : foot + V2(0, -14);
	if (t >= SHATTER && t < GIANT) mid = {160, 90};
	cine.b.view = {mid.x, mid.y, t, t < 21.2f ? 0.035f : 0.0f};
	if (t < HUSH + 2.6f && t > 5.2f && t < 5.75f) cine.b.shock = {foot.x - 5, foot.y - 40, 330 * part(5.2f, 5.75f), 1 - part(5.2f, 5.75f)};
	if (t >= SHATTER && t < 10.4f) cine.b.shock = {foot.x, foot.y - 14, 420 * part(SHATTER, 10.4f), 1.3f * (1 - part(SHATTER, 10.4f))};

	float bar = std::round(22 * ease(part(0, 0.7f)) * (1 - ease(part(21.2f, 21.9f))));      // faixas de cinema
	Batch text;
	std::swap(text, video::ui);                      // as faixas ficam embaixo das legendas
	video::ui.rect({0, 0, 320, bar}, {0.01f, 0.005f, 0.02f, 1});
	video::ui.rect({0, 180 - bar, 320, bar}, {0.01f, 0.005f, 0.02f, 1});
	int from = (int)video::ui.v.size();
	for (auto r : text.runs) { r.from += from; video::ui.runs.push_back(r); }
	video::ui.v.insert(video::ui.v.end(), text.v.begin(), text.v.end());
	float tell = std::min(part(0.7f, 1.0f), 1 - part(3.4f, 3.8f));
	if (tell > 0) font::draw(video::ui, 0, 5, "E: pular", DIM.fade(tell), 312, DIR);
}

// ---------- andamento ----------

/// O mundo muda enquanto a tela está branca: tudo o que barrava o caminho some.
static void change() {
	if (changed) return;
	changed = true;
	World& w = *story::world;
	w.shatter_view();
	w.scar_at = spot + V2(0, -2);
	w.scar = 1.7f;
}

static Task<void> run() {
	World& w = *story::world;
	Player& p = *w.player;
	on = story::busy = story::paused = true;
	game.sky_ready = changed = false;
	t = before = jolt = 0;
	spot = p.pos;
	p.shake = p.swing = p.cast = p.dash = 0;
	make_shards(spot - video::scene.cam + V2(0, -14));
	sfx::hush(true);
	sfx::cue("cosmo");
	bool awake = false, cut_short = false;
	while (t < END) {
		co_await Delay{0};
		before = t;
		t += story::real_dt;
		float heard = sfx::cue_time();               // a imagem segue o som, mesmo se um quadro demorar
		if (heard >= 0 && !cut_short) t = std::max(before, std::fabs(heard - t) > 0.3f ? heard : t + (heard - t) * 0.08f);
		jolt = std::max(0.0f, jolt - story::real_dt * 2.2f);
		if (!cut_short && t > 0.7f && t < 20.3f && (input::pressed(INTERACT) || input::pressed(PAUSE))) {
			cut_short = true;
			sfx::cue_stop();
			sfx::play("cosmo_quebra", 0, -8);
			t = REBUILT + 0.05f;
			before = REBUILT - 0.05f;
			jolt = 1;
		}
		p.hidden = t > 0.5f && t < 20.9f;
		if (passed(0.6f) || cut_short) { p.facing = {0, 1}; p.art.face(p.facing); }
		if (t >= WHITEOUT) change();
		if (t >= REBUILT) w.scar = mix(1.7f, 0.85f, part(REBUILT, END));
		if (t >= 20.95f && !awake) {                 // o mundo volta a andar e os inimigos do mapa caem
			awake = true;
			sfx::hush(false);
			p.safe = 0.2f;
			for (Foe* f : w.foes()) if (auto* b = dynamic_cast<Boss*>(f); !b || b->awake) f->slay();      // chefe dormindo fica para depois
			story::paused = false;
		}
	}
	on = false;
	p.hidden = false;
	story::busy = false;
	story::lock();
}

void play() { if (!on) co::spawn(run()); }
}  // namespace cena
