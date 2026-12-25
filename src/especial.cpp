// Cutscenes dos golpes especiais: a câmera chega no chefe, três planos só dele, e o nome do golpe.
// Tudo é pintura 2D em peças soltas (ferramentas/Tela.cs é o pincel, Pinta<Chefe>.cs são os desenhos): cada peça anda de meio em meio ponto da tela.
// O tempo "t" manda em tudo; "u" é o tempo dentro de cada plano. Os sons estão em ferramentas/CosmosSom.cs, nos mesmos tempos.
#include "cena.h"
#include "corrotina.h"
#include "entrada.h"
#include "historia.h"
#include "jogo.h"
#include "pincel.h"
#include "som.h"
#include <cstring>
#include <sstream>

namespace cena {
/// Os tempos, em segundos: chegada, plano aberto (scene), close (cut2), golpe (cut3), nome (card), volta à luta (back).
struct Times { float scene, cut2, cut3, card, back, end; };
static constexpr Times FULL{0.8f, 2.6f, 4.1f, 6.4f, 7.9f, 8.4f}, BRIEF{0.55f, 0.55f, 0.55f, 0.55f, 1.65f, 2.0f};

/// As cores de cada um: acento (véu e clarão), papel (claro) e tinta (escuro). As duas últimas fazem os quadros de impacto.
struct Tones { int trim, paper, ink; };
/// "pieces" são as folhas art/cena_<id>_*.png. As três primeiras (fundo do cartão, nome, retrato) bastam para a versão curta.
struct Look { const char* id; Tones c; void (*play)(int, float); const char *say, *pieces; };
static void rei(int, float), lodo(int, float), ossario(int, float), neva(int, float), fole(int, float), gemeos(int, float), peregrino(int, float), baltazar(int, float), noite(int, float);
static const char* const TWINS = "fundo nome retrato ceu ruinas moldura disco solo lua rosto olhos fenda coroa fusao";
static const Look LOOKS[] = {
	{"rei", {0xe8b04a, 0xffe8d8, 0x120616}, rei, "Ninguém o coroou.", "salao nome retrato campo corpo frente rosto olhos erguida lamina golpe impacto"},
	{"lodo", {0xc8f04a, 0xf4f0d0, 0x08120a}, lodo, "Não siga a luz.", "brejo nome retrato agua margem isca corpo olho fora mandibula rugido"},
	{"ossario", {0xb8ff5a, 0xf0e4c0, 0x060e14}, ossario, "A corte inteira, de joelhos.", "cripta nome retrato corpo corte frente rosto orbita golpe rei cabeca alma arco"},
	{"neva", {0xf4faff, 0xffffff, 0x141c38}, neva, "Escute.", "convento nome retrato longe heroi ramo rosto venda golpe corte gelo gelo2"},
	{"fole", {0xffe08a, 0xfff0a8, 0x140608}, fole, "O fogo bate como um coração.", "fundicao nome retrato corpo corrente rosto fresta golpe racha fogo"},
	{"sol", {0xffe9a0, 0xfff6d8, 0x120c1e}, gemeos, "Nasceram costas com costas.", TWINS},
	{"lua", {0xdfe6fa, 0xf4f8ff, 0x0a0e24}, gemeos, "Nasceram costas com costas.", TWINS},
	{"peregrino", {0xe84a2a, 0xe8dcc0, 0x140d12}, peregrino, "Não pisque.", "estrada nome retrato trilha pes pegada vulto rosto olhar corre talho bainha partido"},
	{"baltazar", {0xf4c94e, 0xf7f0e2, 0x0c0718}, baltazar, "Que horas são?", "torre nome retrato roda1 roda2 corpo rosto cajado olho relogio hora ponteiro golpe vazio quebra"},
	{"noite", {0xffd070, 0xf0e8f6, 0x06040e}, noite, "Alguém apagou as luzes.", "ceu nome retrato casas corpo heroi rosto olhar golpe escuro mao"}};

static bool live = false, whole = true;
static float t = 0, before = 0;
static Times at;
static Boss* boss = nullptr;
static const Look* look = LOOKS;
static std::string line_;
static V2 spot, cam0, cam1;                    // o pé do chefe; a câmera antes e em cima dele
static float jolt = 0;                         // tremor deste quadro, em pontos da tela

float special_now() { return live ? t : -1; }
static float part(float a, float b) { return std::clamp((t - a) / (b - a), 0.0f, 1.0f); }
static float span(float u, float a, float b) { return std::clamp((u - a) / (b - a), 0.0f, 1.0f); }
static float pulse(float a, float len) { return t < a ? 0.0f : std::max(0.0f, 1 - (t - a) / len); }
static bool is(const char* id) { return !strcmp(look->id, id); }
static Col ink(int rgb, float a = 1) { return {(rgb >> 16) / 255.0f, (rgb >> 8 & 255) / 255.0f, (rgb & 255) / 255.0f, a}; }

// ---------- a tesoura e a cola ----------

/// O chefe, em qualquer tamanho, no quadro "k" do primeiro destes golpes que ele tiver.
static void who(Batch& b, std::vector<const char*> clips, float k, V2 p, float size) {
	static std::map<std::string, Anim> all;
	const std::string id = boss->art.sheet->id;
	Anim& a = all[id];
	if (!a.sheet) a.setup(id);
	for (const char* n : clips) {
		bool has = false;
		for (auto& q : a.sheet->clips) has |= !strcmp(q.name, n);
		if (!has) continue;
		a.dir = a.sheet->dirs == 1 ? 0 : boss->art.dir;
		a.pose(n, std::min(k, 0.999f));
		break;
	}
	figure(b, a.tex, a.src, a.foot, p, size, WHITE, 0, boss->art.flip);
}
static void bright(float k) { cine.b.fx.r = std::max(cine.b.fx.r, k); }
static void caption(const std::string& s, float a, float b) {
	if (t < a || t > b) return;
	font::draw(video::ui, 0, 163, s, PAPER.fade(std::min(part(a, a + 0.15f), 1 - part(b - 0.2f, b))), 320, CENTRO);
}
static std::string piece(const std::string& n) {
	if (n == "veu" || n == "riscosk") return "cena_" + n;                  // iguais para todos
	return "cena_" + std::string(is("lua") && n != "retrato" ? "sol" : look->id) + "_" + n;
}
static int wash = -1;                          // num quadro de impacto, todo recorte sai nesta cor
static float clip0 = -999, clip1 = 999, slide = 0;                             // só uma faixa da tela, deslocada (o corte da Neva)
/// O quadro "f" de uma folha com quadros de w x h pontos da tela, com o canto em "p". "solid" troca as cores por uma só.
/// O desenho tem o dobro disso: cada ponto dele é meio ponto da tela, 640x360 no total.
static void cut(Batch& b, const char* n, int f, float w, float h, V2 p, Col c = WHITE, float solid = 0) {
	Tex* x = video::tex(piece(n));
	int cols = std::max(1, (int)(x->w / (w * 2)));
	float px = std::round(p.x * 2) / 2, py = std::round(p.y * 2) / 2, sx = f % cols * w, sy = f / cols * h;
	if (py < clip0) { sy += clip0 - py; h -= clip0 - py; py = clip0; }
	h = std::min(h, clip1 - py);
	if (h <= 0) return;
	if (wash >= 0) { c = ink(wash); solid = 1; }
	figure(b, x, {sx * 2, sy * 2, w * 2, h * 2}, {}, {px + slide, py}, 0.5f, c, 0, false, solid, 0);
}
static void fill(Batch& b, Col c) { b.rect({-20, -20, 360, 220}, c); }
static float grid(float v) { return std::floor(v * 2) / 2; }                   // encaixa na grade do desenho
static void slab(Batch& b, float x, float y, float w, float h, int rgb) {      // um retângulo que respeita o corte e o impacto
	float a = std::max(grid(y), clip0), z = std::min(grid(y + h), clip1);
	if (z > a) b.rect({grid(x) + slide, a, grid(w), z - a}, ink(wash >= 0 ? wash : rgb));
}
static int beat(float fps = 7) { return (int)(t * fps) % 3; }                 // o tremido do traço
/// Um brilho de quatro pontas.
static void spark(Batch& b, V2 p, float r, int rgb) {
	p = {grid(p.x), grid(p.y)};
	for (float i = 0; i < r; i += 0.5f) {
		float k = 1 - i / r, w = grid(k * k * r * 0.22f), g = w * 2 + 0.5f;
		slab(b, p.x - w, p.y - i, g, 0.5f, rgb);
		slab(b, p.x - w, p.y + i, g, 0.5f, rgb);
		slab(b, p.x - i, p.y - w, 0.5f, g, rgb);
		slab(b, p.x + i, p.y - w, 0.5f, g, rgb);
	}
}
/// Pontos quadrados que sobem, na grade da arte.
static void sand(float now, Col c, int n) {
	for (int i = 0; i < n; i++) {
		float y = 190 - std::fmod(dice_at(i, 71) * 200 + now * 50 * (0.5f + dice_at(i, 73)), 200.0f), s = i % 4 ? 0.5f : 1.0f;
		cine.top_art.rect({std::floor(dice_at(i, 72) * 330 - 5) + 1.5f * std::sin(now * 3 + i), grid(y), s, s}, c);
	}
}
/// Lascas que voam de "from" e caem; "q" é o tempo desde a pancada.
static void chips(V2 from, float q, int n, float force, int a, int b, int seed, float wide = 20) {
	if (q <= 0 || q > 1.3f) return;
	q = std::floor(q * 24) / 24;
	for (int i = 0; i < n; i++) {
		float an = -PI * (0.12f + 0.76f * dice_at(i, seed)), v = force * (0.35f + 0.65f * dice_at(i, seed + 1)), s = 0.5f + 0.5f * (i % 4);
		V2 p = from + V2(dice_at(i, seed + 2) - 0.5f, 0.3f * (dice_at(i, seed + 3) - 0.5f)) * wide + V2::dir(an) * (v * q) + V2(0, 300 * q * q);
		slab(cine.top_art, p.x, p.y, s, s, i % 2 ? a : b);
	}
}
static void bump(float u, float a, float len, float px) { if (u >= a) jolt = std::max(jolt, px * (1 - span(u, a, a + len))); }
/// Dois quadros de impacto a partir de "a": tinta no papel, papel na tinta. Devolve se está num deles.
static bool blow(float u, float a, int light = -1, int dark = -1) {
	if (u < a || u >= a + 0.1f) return false;
	if (light < 0) light = look->c.paper;
	if (dark < 0) dark = look->c.ink;
	bool first = u < a + 0.05f;
	fill(cine.far_art, ink(first ? light : dark));
	wash = first ? dark : light;
	return true;
}
/// O close: o rosto no escuro, os olhos que acendem em "on", e o detalhe a partir de "near_by".
template <class Back, class Near> static void stare(float u, float on, float near_by, int dark, int lit, Back back, Near close) {
	if (u >= near_by) { bump(u, near_by, 0.12f, 4); close(u - near_by); return; }
	bool open = u >= on, flash = open && u < on + 0.08f;
	fill(cine.far_art, ink(flash ? look->c.trim : open ? lit : dark));
	if (!flash) back(open);
	if (flash) cut(cine.far_art, "riscosk", beat(14), 340, 200, {-10, -10}, ink(look->c.ink), 1);
	if (flash) wash = look->c.ink;
	cut(cine.art, "rosto", open ? 1 + beat(9) : 0, 340, 200, {-10 + (open ? 0 : std::round(8 * (1 - u / on))), -10});
	wash = -1;
	bump(u, on, 0.25f, 5);
}

/// REI: as espadas dos vencidos em volta dele. Cinco outras descem do teto como sentença.
static void rei(int n, float u) {
	if (n == 0) { cut(cine.far_art, "salao", 1, 380, 280, {-56 - 3 * u, -34}, ink(0xa89aa8)); sand(t, ink(0xe8904a), 34); return; }
	if (n == 1) {                                 // dos pes a coroa, no meio das espadas fincadas
		float k = ease(span(u, 0.1f, 1.55f));
		cut(cine.far_art, "salao", 0, 380, 280, {-30 - 3 * u, mix(-88, -14, k)});
		cut(cine.far_art, "campo", beat(6), 400, 150, {-40 - 5 * u, mix(36, 206, k)});
		cut(cine.art, "corpo", (int)(t * 7) % 4, 280, 400, {20, mix(-222, 4, k)});
		cut(cine.top_art, "frente", 0, 450, 170, {-64 + 14 * u, mix(24, 300, k)});
	} else if (n == 2) {
		stare(u, 0.6f, 1.0f, 0x06050c, 0x1c0a1c, [&](bool open) { cut(cine.far_art, "salao", open, 380, 280, {-30, -40 - 3 * u}, ink(open ? 0xffffff : 0x8a8298)); },
			[](float q) { cut(cine.art, "olhos", (int)(q * 9) % 3, 340, 200, {-10 - std::round(8 * q) / 2, -10}); });
	} else {
		static const float X[5] = {-24, 262, 34, 206, 119};
		bool down = u >= 1.02f, flash = blow(u, 1.16f);
		if (!flash) cut(cine.far_art, "salao", 1, 380, 280, {-30, down ? -44.0f : mix(-10, 6, u)}, ink(down ? 0x9c8a98 : 0xb8a8b8));
		if (!down) cut(cine.art, "erguida", (int)(t * 7) % 3, 340, 200, {-10, mix(6, -8, quick(u))});
		else {
			if (!flash) cut(cine.far_art, "campo", beat(6), 400, 150, {-40, 40});
			cut(cine.art, "golpe", flash ? 0 : (int)(t * 9) % 4, 260, 180, {30, 6});
			if (!flash && u > 1.2f) cut(cine.art, "impacto", std::min(5, (int)((u - 1.2f) * 12)), 340, 120, {-10, 56});
		}
		for (int i = 0; i < 5; i++) {              // penduradas no teto, e depois cravadas em volta dele
			float hang = mix(-250, -176 - 5.0f * (i % 3), quick(span(u, 0.25f + i * 0.09f, 0.45f + i * 0.09f))), land = 1.02f + i * 0.035f, y = mix(hang, (i == 4 ? -98.0f : i < 2 ? -70.0f : -84.0f), span(u, land - 0.05f, land));
			cut(i == 4 ? cine.far_art : cine.top_art, "lamina", u >= land && !flash, 80, 240, {X[i], y});
			bump(u, land, 0.3f, 6);
			if (!flash) chips({X[i] + 40, y + 228}, u - land, 14, 190, 0xe8b04a, 0xe8584a, 100 + i * 7);
		}
	}
	wash = -1;
	if (n != 2) sand(t, ink(0xe8904a), 34);
}

/// LODO: um lampião sozinho no pântano. Debaixo dele havia uma aldeia, e debaixo da aldeia, ele.
static void lodo(int n, float u) {
	auto swamp = [&](bool lit, V2 p, int c = 0xffffff) { cut(cine.far_art, "brejo", lit, 420, 200, p, ink(c)); };
	auto water = [&](float y, float x) { cut(cine.top_art, "agua", (int)(t * 7) % 4, 380, 80, {x, y}); };
	auto lamp = [&](V2 p) { cut(cine.art, "isca", (int)(t * 6) % 4, 120, 220, p - V2(60, 157)); };
	if (n == 0) { swamp(true, {-70 - 3 * u, -34}, 0xd0e0d0); sand(t * 0.5f, ink(0xc8f04a), 24); return; }
	if (n == 1) {
		float k = quick(span(u, 0.95f, 1.35f)), sway = 3 * std::sin(u * 3.2f);
		swamp(k == 0, {-50 - 6 * u, -38});
		if (k > 0) cut(cine.art, "corpo", (u > 1.4f ? 2 : 0) + (int)(t * 6) % 2, 340, 270, {-10, mix(134, -8, k)});
		lamp({161 + sway, 78 - 30 * k});
		water(130, -30);
		if (u > 0.95f) { chips({160, 134}, u - 0.95f, 60, 230, 0x5a8c6a, 0xb4f06e, 21, 260); chips({160, 134}, u - 1.05f, 40, 170, 0x315240, 0x8cc098, 22, 200); }
		cut(cine.top_art, "margem", 0, 420, 200, {-44 - 18 * u, -36});
		bump(u, 0.95f, 0.3f, 3);
		sand(t * 0.5f, ink(0xc8f04a), 24);
	} else if (n == 2) {
		cut(cine.art, "olho", u < 0.12f ? 0 : u < 0.22f ? 1 : u < 0.62f ? 2 : u < 0.67f ? 3 : 4 + beat() % 2, 340, 200, {-10, -10});
		bump(u, 0.62f, 0.4f, 6);
	} else if (u < 0.5f) {                         // ele afunda, para pegar impulso
		float k = quick(u / 0.5f);
		swamp(false, {-60, -38});
		cut(cine.art, "corpo", 2 + (int)(t * 6) % 2, 340, 270, {-10, mix(-24, 14, k)});
		lamp({161 - 10 * u, 34 + 38 * k});
		water(130, -30);
	} else if (u < 1.22f) {                        // de dentro da boca: você, lá fora, e os dentes fechando
		float k = span(u, 0.55f, 1.08f);
		k *= k;
		if (u < 1.13f) {
			cut(cine.far_art, "fora", (int)(t * 7) % 3, 340, 200, {-10, -10});
			cut(cine.top_art, "mandibula", 1, 340, 180, {-10, mix(150, 78, k)});
			cut(cine.top_art, "mandibula", 0, 340, 180, {-10, mix(-138, -54, k)});
		} else fill(cine.far_art, ink(0x0c0408));
		bump(u, 1.08f, 0.14f, 6);
	} else {                                      // o rugido, com quem já foi engolido lá no fundo
		bool flash = blow(u, 1.22f);
		if (!flash) swamp(false, {-60, -38}, 0xa0b0a0);
		if (flash) { cut(cine.art, "mandibula", 1, 340, 180, {-10, 84}); cut(cine.art, "mandibula", 0, 340, 180, {-10, -64}); }
		else cut(cine.art, "rugido", (int)(t * 12) % 3, 340, 270, {-10, mix(4, -26, quick(span(u, 1.22f, 1.4f)))});
		wash = -1;
		if (!flash) { chips({150, 100}, u - 1.32f, 50, 250, 0xa4d878, 0x568a48, 24, 120); chips({160, 90}, u - 1.6f, 30, 200, 0xa4d878, 0xeeffd6, 25, 160); }
		jolt = std::max(jolt, 6 * (1 - span(u, 1.22f, 2.2f)));
	}
}

/// OSSÁRIO: a corte de reis mortos, de joelhos. Uma volta da foice, e nenhum tem mais cabeça.
static void ossario(int n, float u) {
	auto crypt = [](bool lit, V2 p, int c = 0xffffff) { cut(cine.far_art, "cripta", lit, 380, 280, p, ink(c)); };
	if (n == 0) { crypt(true, {-30 - 3 * u, -20}, 0xc0d0c8); sand(t * 0.6f, ink(0x5ce0a0), 26); return; }
	if (n == 1) {                                 // ele se ergue atrás da corte, da galhada até o rosto
		float k = ease(span(u, 0, 1.6f));
		crypt(false, {-30, mix(6, -44, k)});
		cut(cine.art, "corpo", (int)(t * 7) % 4, 300, 420, {10, mix(48, -58, k)});
		cut(cine.top_art, "corte", 0, 460, 150, {-66 - 16 * u, mix(92, 108, k)});
		cut(cine.top_art, "frente", 0, 460, 150, {-20 - 46 * u, mix(136, 142, k)});
	} else if (n == 2) {
		stare(u, 0.6f, 1.0f, 0x0c2226, 0x1d6a5c, [&](bool open) { crypt(open, {-30 - 5 * u, -8}, open ? 0xd0e0d8 : 0x8890a0); },
			[](float q) { cut(cine.art, "orbita", std::min(5, (int)(q * 16)) - (q > 0.32f ? beat(14) : 0), 340, 200, {-10, -10}); });
	} else {
		bool flash = blow(u, 1.08f), after = u >= 1.08f;
		float q = u - 1.18f;
		if (!flash) crypt(after, {-30 - 6 * u, -34});
		cut(cine.art, "golpe", (after ? 2 : 0) + (int)(t * 7) % 2, 360, 230, {after ? mix(-34, -20, quick(span(u, 1.08f, 1.5f))) : 4.0f - 8 * u, -12});
		static const float X[4] = {-18, 48, 184, 250};
		for (int i = 0; i < 4; i++) {
			float y = 86 + (i % 3 ? 16.0f : 0.0f);
			if (q > 0.12f) {                      // a alma sai pelo pescoço, ainda de coroa
				float z = q - 0.12f - i * 0.05f;
				if (z > 0) cut(cine.top_art, "alma", (int)(t * 8 + i) % 4, 60, 110, {X[i] + 15 + 4 * std::sin(z * 5 + i), y - 20 - 74 * z}, ink(0xffffff, std::min(1.0f, z * 5)));
			}
			cut(cine.top_art, "rei", i, 90, 96, {X[i], y});
		}
		for (int i = 0; i < 4; i++) {
			V2 h{X[i] + 13, 50 + (i % 3 ? 16.0f : 0.0f)};
			int f = 0;
			if (q > 0) { h += {(i - 1.5f) * 44 * q, -230 * q + 190 * q * q}; f = (int)(q * 12 + i) % 8; }
			cut(cine.top_art, "cabeca", f, 64, 64, h);
		}
		if (u >= 1.0f && u < 1.42f) cut(cine.top_art, "arco", u < 1.04f ? 0 : u < 1.18f ? 1 : u < 1.3f ? 2 : 3, 340, 120, {-10, 40});
		if (q > 0) for (int i = 0; i < 4; i++) chips({X[i] + 45, 92 + (i % 3 ? 14.0f : 0.0f)}, q, 12, 150, 0x3cd08c, 0xc8ffdc, 40 + i, 60);
		bump(u, 1.08f, 0.6f, 7);
	}
	wash = -1;
	if (n != 2) sand(t * 0.6f, ink(0x5ce0a0), 26);
}

/// NEVA: duas figuras na neve, a lua dentro da rosácea. Um corte sem som, e o gelo só vem depois.
static void neva(int n, float u) {
	auto snow = [](float now, int count) {
		for (int i = 0; i < count; i++) {
			float s = mix(0.6f, 1.6f, dice_at(i, 33)), z = s > 1.3f ? 1.5f : s > 0.9f ? 1.0f : 0.5f;
			auto fall = [&](float base, float speed, float wide) { return std::floor(std::fmod(base * wide + now * speed * s, wide) * 2) / 2 - 10; };
			cine.top_art.rect({fall(dice_at(i, 38), 70, 340), fall(dice_at(i, 37), 90, 200), z, z}, ink(i % 3 ? 0xf4faff : 0x7a9cd0, 0.9f));
		}
	};
	auto abbey = [](V2 p, int c = 0xffffff) { cut(cine.far_art, "convento", 0, 420, 220, p, ink(c)); };
	if (n == 0) { abbey({-52 - 4 * u, -28}, 0xc0d0f0); snow(u + 3, 90); return; }
	if (n == 1) {
		abbey({-44 - 6 * u, -36});
		cut(cine.art, "longe", (int)(t * 7) % 4, 120, 130, {134 - 8 * u, 30});
		cut(cine.top_art, "heroi", (int)(t * 6) % 3, 240, 260, {-70 + 12 * u, 28});
		cut(cine.top_art, "ramo", 0, 240, 160, {176 + 18 * u, -22});
		snow(u, 150);
	} else if (n == 2) {
		stare(u, 0.6f, 0.95f, 0x2c3c60, 0x4a78c8, [&](bool open) { abbey({-76 - 6 * u, -10}, open ? 0x9ab8e8 : 0x5a6a90); },
			[](float q) { cut(cine.art, "venda", q < 0.08f ? 0 : q < 0.18f ? 1 : 2 + beat() % 2, 340, 200, {-10, -10}); });
		snow(1.8f + u * 0.5f, 70);
	} else if (u < 0.86f) {                        // a neve vai parando no ar
		abbey({-74 - 4 * u, -34});
		cut(cine.art, "golpe", (int)(t * 6) % 4, 280, 220, {28, -4 - 5 * u});
		snow(2.7f + 0.12f * u, 150);
		float k = span(u, 0.45f, 0.86f), s = std::sin(PI * k);
		if (s > 0.05f) spark(cine.top_art, {90 + 170 * k, 64 - 5 * u - 3 * k}, 34 * s, 0xffffff);
	} else if (u < 1.05f) {                        // branco: nem ela, nem o chão. Só um traço
		fill(cine.far_art, ink(0xf4faff));
		cine.far_art.rect({0, 90, std::floor(320 * quick(span(u, 0.92f, 0.98f))), 1.5f}, ink(0x0a0f24));
	} else {                                      // a imagem inteira foi cortada; o gelo vem depois
		bool flash = blow(u, 1.45f);
		float q = u - 1.45f, off = q >= 0 ? 0 : std::round(28 * quick(span(u, 1.08f, 1.3f))) / 2, up = quick(span(q, 0, 0.12f));
		for (int half = 0; half < 2; half++) {
			clip0 = half ? 91.0f : -999.0f;
			clip1 = half ? 999.0f : 91.0f;
			slide = half ? off : -off;
			if (!flash) abbey({-30, -34}, 0x8ea6da);
			if (q >= 0) cut(cine.far_art, "gelo2", 0, 380, 150, {-30, mix(180, 20, up)});
			cut(cine.art, "corte", flash ? 0 : (int)(t * 8) % 4, 360, 230, {-20, -26});
		}
		clip0 = -999;
		clip1 = 999;
		slide = 0;
		if (q < 0) cine.top_art.rect({-20, 90, 360, 1.0f + (u < 1.2f)}, ink(0xffffff));
		else cut(cine.top_art, "gelo", 0, 380, 150, {-26, mix(190, 46, up)});
		wash = -1;
		if (q > 0) { chips({160, 130}, q, 80, 300, 0x5c9ac4, 0xf4faff, 34, 300); chips({160, 150}, q - 0.06f, 60, 220, 0x98cce4, 0xffffff, 35, 320); }
		bump(u, 1.45f, 0.7f, 7);
		snow(2.8f + (q > 0 ? q * 0.8f : 0), 150);
	}
	wash = -1;
}

/// FOLE: acorrentado no escuro, e a cada batida do coração a fundição inteira acende. As correntes arrebentam e o martelo abre o chão.
static void fole(int n, float u) {
	auto forge = [](bool lit, V2 p, int c = 0xffffff) { cut(cine.far_art, "fundicao", lit, 420, 220, p, ink(c)); };
	auto fire = [](float y) { cut(cine.far_art, "fogo", (int)(t * 12) % 4, 340, 170, {-10, y}); };
	if (n == 0) { forge(true, {-60 - 4 * u, -34}, 0xe0c8c0); sand(t * 1.4f, ink(0xffb03a), 40); return; }
	if (n == 1) {                                 // da fornalha até o elmo, no compasso das batidas
		float k = ease(span(u, 0.2f, 1.6f));
		int heat = 0;
		for (float b : {0.35f, 1.0f, 1.55f}) { if (u >= b) heat = u < b + 0.22f ? 1 + (int)(t * 12) % 2 : u < b + 0.32f ? 3 : 0; bump(u, b, 0.25f, 3); }
		forge(heat > 0, {-50, mix(-64, -14, k)}, heat ? 0xffffff : 0x9a8a8a);
		cut(cine.art, "corpo", heat, 420, 420, {-50, mix(-180, -34, k)});
	} else if (n == 2) {
		stare(u, 0.72f, 1.12f, 0x1c0806, 0x8a2408, [&](bool open) { forge(open, {-76 - 6 * u, -12}, open ? 0xd0b0a8 : 0x807478); },
			[](float q) { cut(cine.art, "fresta", std::min(3, (int)(q * 12)), 340, 200, {-10, -10}); });
		if (u < 0.72f) cut(cine.top_art, "corrente", 0, 360, 75, {-24, 96 + 1.5f * std::round(2 * std::sin(u * 40) * span(u, 0.3f, 0.72f)) / 2});
		else if (u < 1.12f) { float q = u - 0.72f; cut(cine.top_art, "corrente", 1, 360, 75, {-20, 96 + 420 * q * q}); chips({176, 124}, q, 50, 280, 0xff9030, 0xfff0b0, 41); }
	} else {
		bool down = u >= 1.06f, flash = blow(u, 1.06f);
		float q = u - 1.16f;
		if (!flash) forge(true, {-50 - 6 * u, down ? -22 : mix(-54, -12, ease(span(u, 0, 0.7f)))}, down ? 0xffffff : 0xb0a0a0);
		if (q > 0) fire(mix(180, -8, quick(span(q, 0, 0.2f))) + 60 * span(q, 0.6f, 1.1f));
		cut(cine.art, "golpe", (down ? 2 : 0) + (flash ? 0 : (int)(t * 8) % 2), 320, 240, {0, down ? -20.0f : mix(-66, -10, ease(span(u, 0, 0.7f)))});
		if (down) cut(cine.top_art, "racha", flash ? 0 : 1 + (int)(t * 10) % 2, 360, 90, {-20, 98});
		wash = -1;
		if (q > 0) { chips({160, 150}, q, 60, 320, 0xff9030, 0x543022, 44, 200); chips({160, 156}, q - 0.05f, 40, 240, 0x3a1d17, 0xffd070, 45, 260); }
		bump(u, 1.06f, 0.9f, 8);
	}
	wash = -1;
	sand(t * 1.6f, ink(0xffb03a), 46);
}

/// SOL E LUA: costas com costas num retábulo, metade dia, metade noite. As duas máscaras viram um rosto só, e no eclipse resta um, com as duas metades.
static void gemeos(int n, float u) {
	auto sky = [](int f, V2 p, int c = 0xffffff) { cut(cine.far_art, "ceu", f, 420, 220, p, ink(c)); };
	auto ruins = [](int f, V2 p, int c = 0xffffff) { cut(cine.far_art, "ruinas", f, 420, 220, p, ink(c)); };
	auto orb = [](int f, V2 c) { cut(cine.far_art, "disco", f, 200, 200, c - V2(100, 100)); };
	auto both = [&](int c) { sky(1, {150, -20}, c); sky(0, {-260, -20}, c); };
	if (n == 0) { cut(cine.far_art, "fundo", is("lua"), 420, 220, {-50 - 5 * u, -26}, ink(0xd8ccd0)); sand(t, ink(is("lua") ? 0xb0d8ff : 0xffd080), 26); return; }
	if (n == 1) {
		float k = ease(span(u, 0, 1.0f)), up = ease(span(u, 0, 1.8f)), low = mix(2, -26, up);
		sky(1, {150, -20});
		orb(1, {262, mix(150, 70, up)});
		ruins(1, {160, low});
		sky(0, {-260, -20});
		orb(0, {58, mix(150, 70, up)});
		ruins(0, {-260, low});
		cut(cine.far_art, "moldura", 0, 340, 200, {-10, mix(-16, -10, up)});
		cut(cine.art, "solo", beat(), 240, 300, {mix(-190, -22, k), mix(-34, -52, up)});
		cut(cine.art, "lua", beat(), 240, 300, {mix(270, 102, k), mix(-34, -52, up)});
		if (u > 1.1f) { float q = std::sin(PI * span(u, 1.1f, 1.6f)); spark(cine.top_art, {25, 52}, 44 * q, 0xffffff); spark(cine.top_art, {301, 52}, 44 * q, 0xffffff); }
		bump(u, 1.15f, 0.3f, 3);
		sand(t, ink(0xfff6d8), 30);
	} else if (n == 2) {
		bool open = u >= 0.6f, flash = open && u < 0.68f;
		float in = quick(span(u, 0, 0.22f)), apart = open ? 4 * (1 - span(u, 0.6f, 0.9f)) : 0;
		if (u >= 1.1f) cut(cine.art, "olhos", std::min(3, (int)((u - 1.1f) * 10)), 340, 200, {-10, -10});
		else {
			if (flash) { fill(cine.far_art, WHITE); wash = 0x120c1e; } else both(open ? 0xe8d8e0 : 0x5a4c5c);
			cut(cine.art, "rosto", open ? 1 + beat(9) : 0, 340, 200, {-10 - 240 * (1 - in) - apart, -10});
			if (flash) wash = 0x3a56b0;
			cut(cine.art, "rosto", open ? 5 + beat(9) : 4, 340, 200, {-10 + 240 * (1 - in) + apart, -10});
			wash = -1;
		}
		if (in >= 1) cut(cine.top_art, "fenda", beat(14), 40, 200, {140, -10}, ink(open ? 0xffffff : 0x5c4a66));
		bump(u, 0.18f, 0.15f, 3);
		bump(u, 0.6f, 0.35f, 6);
		if (u > 1.1f) jolt = std::max(jolt, 2.0f);
		if (open) chips({160, 90}, u - 0.6f, 40, 170, 0xffd060, 0x9cc4ff, 53, 150);
	} else {
		static const int DUSK[4] = {0xffffff, 0xbc8478, 0x7a5268, 0x443350};
		float meet = ease(span(u, 0, 1.08f));
		int night = std::min(3, (int)(span(u, 0.45f, 1.08f) * 4));
		bool flash = blow(u, 1.08f, 0xfff6d8, 0x0a0614), front = u >= 1.417f;
		V2 c{160, 72};
		if (u < 1.08f) {
			sky(0, {-50, -20}, DUSK[night]);
			orb(0, mix(V2(48, 112), c, meet));
			orb(1, mix(V2(286, 30), c, meet));
			ruins(0, {-50 - 6 * u, -26}, DUSK[night]);
			jolt = std::max(jolt, 2 * span(u, 0.8f, 1.08f));
		} else {
			if (!flash) sky(2, {-50, -20});
			cut(cine.far_art, "coroa", flash ? 0 : beat(14), 340, 240, c - V2(170, 110));
			if (!flash) {
				ruins(2, {-56, -26});
				cut(cine.art, "fusao", beat(), 380, 300, {-30, front ? -44.0f : mix(120, -44, quick(span(u, 1.18f, 1.4f)))}, front ? WHITE : ink(0x07040f), front ? 0.0f : 1.0f);
			}
			bump(u, 1.08f, 0.5f, 6);
			bump(u, 1.417f, 0.4f, 5);
			wash = -1;
			if (front) { chips({110, 150}, u - 1.417f, 34, 300, 0xffd060, 0xfff2b0, 54, 160); chips({210, 150}, u - 1.417f, 34, 300, 0x8fb0ff, 0xf4f8ff, 57, 160); }
		}
		sand(t, ink(front ? 0xe0d0ff : 0xffd8a0), 30);
	}
	wash = -1;
}

/// PEREGRINO: passos, um olhar, e aço. Os cortes só se abrem quando a espada volta à bainha, e aí o quadro inteiro sai do lugar.
static void peregrino(int n, float u) {
	auto road = [](V2 p, int c = 0xffffff) { cut(cine.far_art, "estrada", 0, 380, 220, p, ink(c)); };
	auto papers = [](float now, int k) {          // tiras de papel que o vento leva
		for (int i = 0; i < k; i++) cine.top_art.rect({std::fmod(dice_at(i, 68) * 360 + now * (60 + 60 * dice_at(i, 67)), 360.0f) - 20, 20 + dice_at(i, 69) * 150 + 9 * std::sin(now * 5 + i), i % 3 ? 1.5f : 3.0f, i % 2 ? 1.0f : 1.5f}, ink(i % 3 ? 0xd8382a : 0xeadab0));
	};
	if (n == 0) { road({-74 - 5 * u, -26}, 0xdccccc); papers(t, 22); return; }
	if (n == 1) {
		static const float STEP[4] = {0.225f, 0.675f, 1.125f, 1.575f};
		int s = 0;
		for (float a : STEP) { s += u >= a; bump(u, a, 0.14f, 2); }
		if (u < 1.05f) {                            // só os pés, e o sangue que cada um deixa
			cut(cine.far_art, "trilha", 0, 380, 220, {-30, -44 - 3 * u});
			for (int j = 0; j < s; j++) cut(cine.far_art, "pegada", j % 2, 80, 34, {j % 2 ? 142.0f : 98.0f, 134.0f - 3 * u});
			cut(cine.art, "pes", s % 2, 340, 200, {-10, -40.0f + (s % 2)});
		} else {                                    // de longe; a cada passo ele chega mais perto do que devia
			int k = u < 1.125f ? 0 : u < 1.575f ? 1 : 2;
			static const float Y[3] = {-171, -149, -8};
			road({-30, -20}, k == 2 ? 0xb8a0a0 : 0xffffff);
			cut(cine.art, "vulto", k, 280, 300, {20, Y[k]});
		}
	} else if (n == 2) {
		stare(u, 0.6f, 1.0f, 0x0a0206, 0x5e1016, [&](bool open) { road({-30 - 3 * u, -14}, open ? 0xe0c0c0 : 0x6a5860); },
			[](float q) { cut(cine.art, "olhar", std::min(3, (int)(q * 9)), 340, 200, {-10, -10}); float h = std::floor(34 * quick(span(q, 0, 0.12f))); cine.top_art.rect({-20, 0, 360, 16 + h}, ink(0x070206)); cine.top_art.rect({-20, 164 - h, 360, 40}, ink(0x070206)); });
	} else if (u < 1.08f) {
		static const float AT[6][2] = {{-90, -44}, {-20, -30}, {-40, -56}, {10, -36}, {-70, -30}, {-30, -50}};
		int step = std::min(11, (int)(u * 12)), pose = step / 2;
		bool red = step % 6 > 3;
		if (red) fill(cine.far_art, ink(0xa01a1c)); else road({-30, -20}, 0x9c8488);
		int f = pose % 3 + (pose % 2 ? 3 : 0);
		float dash = 90 * (std::fmod(u * 6, 1.0f) - 0.5f) * (pose % 2 ? -1.0f : 1.0f);
		for (int i = 2; i > 0; i--) cut(cine.art, "corre", f, 420, 220, {AT[pose][0] + dash - i * 26 * (pose % 2 ? -1.0f : 1.0f), AT[pose][1]}, ink(red ? (i == 2 ? 0x7a1216 : 0x4a0a10) : (i == 2 ? 0x340a10 : 0x7a141a)), 1);      // o rastro
		cut(cine.art, "corre", f, 420, 220, {AT[pose][0] + dash, AT[pose][1]});
		cut(cine.top_art, "talho", step, 340, 200, {-10, -10});
		jolt = std::max(jolt, 4 * (1 - std::fmod(u * 6, 1.0f)));
	} else {
		bool shut = u >= 1.83f, flash = blow(u, 1.83f, 0xffe8d8, 0x140408);
		if (!flash) {
			if (shut) cut(cine.far_art, "partido", u < 1.99f ? 0 : u < 2.05f ? 1 : 2, 380, 220, {-30, -20});
			else { road({-30, -20}); cut(cine.far_art, "talho", 12, 340, 200, {-10, -10}); }
		} else cut(cine.far_art, "talho", 12, 340, 200, {-10, -10}, WHITE, 1);
		cut(cine.art, "bainha", shut ? (u < 2.05f ? 4 : 5) : std::min(3, (int)(span(u, 1.14f, 1.83f) * 4)), 340, 240, {24, -8});
		if (u > 1.7f && !flash) spark(cine.top_art, {150, 124}, 40 * (1 - span(u, 1.93f, 2.2f)) * span(u, 1.7f, 1.8f), 0xffffff);
		wash = -1;
		papers(u, 34);
		if (shut) { chips({80, 90}, u - 1.83f, 40, 220, 0xd8382a, 0x5e0c14, 61, 200); chips({240, 100}, u - 1.83f, 40, 220, 0xf87848, 0x84101a, 64, 200); }
		bump(u, 1.08f, 0.2f, 4);
		bump(u, 1.83f, 0.45f, 8);
	}
	wash = -1;
}

/// BALTAZAR: desce pelas correntes da torre como um peso, um tranco por tique. O olho dele é o relógio, e à meia-noite tudo para.
static void baltazar(int n, float u) {
	const int tick = (int)((t - 0.8f) / 0.2f + 0.001f), go = tick & 3;
	auto tower = [](V2 p, int c = 0xffffff) { cut(cine.far_art, "torre", 0, 380, 220, p, ink(c)); };
	if (n == 0) { tower({-66 - 5 * u, -26}, 0xc8bcc8); sand(t, ink(0xffc23c), 34); return; }
	if (n == 1) {
		int s = (int)(u / 0.2f + 0.001f);
		auto rope = [](int k) { return mix(-290, -41, ease(span((float)k, 0, 7))); };
		float slip = quick(span(u - s * 0.2f, 0, 0.09f));
		tower({-30 - 3 * u, -20});
		cut(cine.far_art, "roda2", go, 150, 150, {226 - 8 * u, 88}, ink(0xa89ab8));
		cut(cine.art, "corpo", go, 300, 320, {10, mix(rope(s - 1), rope(s), slip)});
		cut(cine.top_art, "roda1", go, 240, 240, {-158 - 14 * u, 62}, ink(0x4a3a58));      // na frente da câmera, no escuro
		cut(cine.top_art, "roda2", 3 - go, 150, 150, {254 - 10 * u, -74}, ink(0x4a3a58));
		if (u - s * 0.2f < 0.05f) jolt = std::max(jolt, 1.0f);
	} else if (n == 2) {
		stare(u, 0.6f, 1.02f, 0x05030f, 0x1a1040, [&](bool open) {
			tower({-30 - 3 * u, -16}, open ? 0x9a8cb0 : 0x4c4468);
			cut(cine.top_art, "cajado", beat(), 100, 220, {-14.0f - (open ? 0 : 10 * (1 - u / 0.6f)), -2}, ink(open ? 0xffffff : 0x6a6088));
		}, [](float q) { cut(cine.art, "olho", std::min(5, (int)(q / 0.075f)), 340, 200, {-10, -10}); if (q > 0.37f) jolt = std::max(jolt, 3.0f); });
	} else {
		auto dial = [](Col c = WHITE, float solid = 0) { cut(cine.far_art, "relogio", 0, 220, 220, {50, -18}, c, solid); };
		if (u < 1.08f) {                            // os ponteiros disparam até as doze
			int m = u > 0.98f ? 0 : (int)(u * u * 44) % 12, h = u > 0.98f ? 0 : 9 + (int)(u * 3);
			tower({-30, 2}, 0x786c90);
			dial();
			cut(cine.far_art, "hora", h % 12, 180, 180, {70, 2});
			cut(cine.far_art, "ponteiro", m, 180, 180, {70, 2});
			cut(cine.art, "golpe", beat(), 320, 200, {0, mix(150, -10, quick(span(u, 0.42f, 0.7f)))});
			jolt = std::max(jolt, 2.5f * span(u, 0.6f, 1.05f));
		} else if (blow(u, 1.08f, 0xfffbe0, 0x05030f)) {
			int king = wash;
			wash = -1;
			dial(ink(u < 1.13f ? 0xf4a83c : 0x4c3092), 1);
			cut(cine.art, "golpe", 0, 320, 200, {0, -10}, ink(king), 1);
		} else {                                   // o vidro parte, a palma se abre, e o tempo para com os cacos no ar
			float q = u - 1.18f;
			bool still = q > 0.72f;
			Col c = still ? ink(0x8a7cc0) : WHITE;
			tower({-30, 2}, still ? 0x3c3460 : 0x685c80);
			cut(cine.far_art, "vazio", 0, 220, 220, {50, -18}, c);
			cut(cine.far_art, "quebra", std::min(11, (int)(q * 16)), 340, 200, {-10, -14}, c);
			cut(cine.art, "golpe", 3 + (still ? 0 : beat()), 320, 200, {0, -10}, c);
			jolt = std::max(jolt, 6 * (1 - span(q, 0, 0.4f)));
		}
	}
	if (n == 1 || (n == 3 && (u < 1.08f || u > 1.18f))) sand(n == 3 && u > 1.9f ? at.cut3 + 1.9f : t, ink(0xffc23c), 40);
}

/// NOITE: as janelas da vila viram as velas do halo dela. Quando não sobra luz nenhuma, ela estende a mão.
static void noite(int n, float u) {
	auto sky = [](V2 p, int c = 0xffffff) { cut(cine.far_art, "ceu", 0, 380, 220, p, ink(c)); };
	if (n == 0) { sky({-60 - 4 * u, -26}, 0xd8d0f0); cut(cine.far_art, "casas", 10, 420, 150, {-52 - 8 * u, 20}, ink(0xb8b0d8)); sand(t, ink(0xb090ff), 30); return; }
	if (n == 1) {
		float k = ease(span(u, 0.15f, 1.45f)), y = mix(95, -42, k);
		int step = u < 0.8f ? 0 : u < 1.25f ? 1 : u < 1.55f ? 2 : 3;
		static const int DIMS[4] = {0x342e58, 0x645c98, 0xa49cd0, 0xffffff};      // a vista acostuma com o escuro
		sky({-30 - 2 * u, -20});
		cut(cine.far_art, "corpo", step, 340, 400, {-10, y}, ink(DIMS[step]));
		cut(cine.art, "casas", u < 0.2f ? 0 : std::min(10, (int)((u - 0.2f) / 0.13f) + 1), 420, 150, {-40 - 6 * u, 24});
		for (int i = 0; i < 60; i++) {               // cada janela que se apaga vira uma fagulha que sobe até o halo
			float x = dice_at(i, 81) * 330 - 5, gone = 1.5f - std::min(1.0f, std::fabs(x - 160) / 160) * 1.3f + dice_at(i, 83) * 0.1f, q = span(u, gone, gone + 0.5f);
			if (q <= 0 || q >= 1) continue;
			V2 a{x, 116 + dice_at(i, 82) * 40}, b{124 + dice_at(i, 84) * 72, y + 83 + dice_at(i, 85) * 26};
			for (int j = 0; j < 3; j++) { float p = std::max(0.0f, q - j * 0.05f); V2 at_ = a + (b - a) * (p * p) + V2(9 * std::sin(p * 8 + i) * (1 - p), 0); slab(cine.top_art, at_.x, at_.y, j ? 1.0f : 1.5f, j ? 1.0f : 1.5f, j == 0 ? 0xffe8b0 : j == 1 ? 0xff9a30 : 0x8a3410); }
		}
		cut(cine.top_art, "heroi", beat(), 140, 150, {-6 - 5 * u, 36});
		bump(u, 1.55f, 0.25f, 3);
	} else if (n == 2) {
		stare(u, 0.6f, 1.0f, 0x03020c, 0x1a1048, [&](bool open) { sky({-30 - 3 * u, -24}, open ? 0xffffff : 0x746c98); }, [](float q) { cut(cine.art, "olhar", q > 0.33f ? 3 + beat() : (int)(q / 0.11f), 340, 200, {-10, -10}); });
	} else if (u < 1.06f) {                        // toda luz que resta vai para o broche dela
		float y = mix(6, -38, ease(span(u, 0, 0.6f)));
		sky({-30, -20}, u > 0.7f ? 0x5a5088 : 0xa8a0c8);
		cut(cine.art, "golpe", beat(), 340, 240, {-10, y});
		for (int i = 0; i < 70; i++) {
			float q = std::fmod(u * 1.3f + dice_at(i, 84), 1.0f), a = dice_at(i, 85) * TAU;
			for (int j = 0; j < 4; j++) {
				float p = std::max(0.0f, q - j * 0.018f);
				V2 at_ = V2(160, y + 164) + V2::dir(a + p * p * 2.4f) * (210 * (1 - p));
				slab(cine.top_art, at_.x, at_.y, j ? 1.0f : 1.5f + i % 2, j ? 1.0f : 1.5f + i % 2, j == 0 ? (i % 3 ? 0xffe8b0 : 0xf4e8ff) : j < 3 ? (i % 3 ? 0xff9a30 : 0xa070ff) : (i % 3 ? 0x8a3410 : 0x4a20a0));
			}
		}
		jolt = std::max(jolt, 2.5f * span(u, 0.5f, 1.06f));
	} else if (u < 1.38f) cut(cine.art, "escuro", u >= 1.12f && u <= 1.33f, 340, 200, {-10, -10});      // apagou tudo: só o olhar
	else {                                        // e a mão
		bool flash = blow(u, 1.38f, 0xf4e8ff, 0x06020f);
		int f = u < 1.62f ? 0 : u < 1.84f ? 1 : std::min(4, 2 + (int)((u - 1.84f) / 0.13f)), hand = wash;
		wash = -1;
		if (!flash) sky({-30, -20}, 0x5a5088);
		cut(cine.far_art, "golpe", flash ? 0 : beat(), 340, 240, {-10, -38}, ink(flash ? (u < 1.43f ? 0xa078e0 : 0x3a2478) : 0x6e64a8), flash ? 1.0f : 0.0f);
		wash = hand;
		cut(cine.art, "mao", f, 340, 240, {-10, f == 0 ? mix(100, 4, quick(span(u, 1.38f, 1.55f))) : f == 1 ? -48.0f : -30.0f});
		bump(u, 1.38f, 0.5f, 6);
		bump(u, 1.62f, 0.15f, 4);
		bump(u, 1.84f, 0.3f, 6);
		if (u > 2.24f) fill(cine.top_art, ink(0x020106));
	}
	wash = -1;
}

/// A chegada: a luta escurece em degraus, só ele fica aceso, e o véu de espinhos fecha em volta.
static void approach() {
	float k = t / at.scene;
	int step = k < 0.35f ? 0 : k < 0.7f ? 1 : 2;
	cine.near_by = 1.0f + step;
	V2 half{160 / cine.near_by, 90 / cine.near_by}, o = video::scene.cam;
	cine.look = step ? spot + V2(0, -boss->tall) : o + V2(160, 90);
	cine.look = {std::clamp(cine.look.x, o.x + half.x, o.x + 320 - half.x), std::clamp(cine.look.y, o.y + half.y, o.y + 180 - half.y)};
	cine.b.world = {0.5f - 0.25f * step, 0.6f - 0.22f * step, 1, 0};
	int f = k < 0.3f ? -1 : std::min(3, (int)((k - 0.3f) / 0.7f * 5));
	who(cine.top_art, {"raise", "warn", "wind", "cast"}, k, cine.at(spot), 0.5f * cine.near_by);
	if (f >= 0) cut(cine.top_art, "veu", f, 340, 200, {-10, -10}, ink(look->c.trim));
	if (t > at.scene - 0.09f) fill(cine.top_art, ink(0x040308));
}

/// O cartão pintado: o lugar no escuro, a marca do chefe, o retrato que chega e a placa entalhada com o nome do golpe.
static void plaque() {
	float u = t - at.card, in = quick(std::min(1.0f, u / 0.22f)), out = part(at.back - 0.16f, at.back), slam = quick(std::clamp((u - 0.12f) / 0.16f, 0.0f, 1.0f));
	fill(cine.far_art, ink(look->c.ink));
	look->play(0, u);                            // o fundo de cada um
	float x = 74 + 250 * (1 - in) - 7 * u + 320 * out * out;
	cut(cine.art, "retrato", (int)(t * 7) % 3, 320, 200, {x, -4});
	if (u < 0.05f) { wash = look->c.ink; fill(cine.top_art, ink(look->c.paper)); cut(cine.top_art, "retrato", 0, 320, 200, {74, -4}); wash = -1; }
	float half = std::floor(160 * slam * (1 - out));      // a placa abre do meio para os lados
	if (half > 0) { Tex* p = video::tex(piece("nome")); figure(cine.top_art, p, {320 - half * 2, 0, half * 4, (float)p->h}, {}, {160 - half, 98}, 0.5f, WHITE, 0, false, 0, 0); }
	if (out == 0 && u > 0.3f) font::draw(video::ui, 0, 163, font::head(line_, (int)((u - 0.3f) * 90)), PAPER, 320, CENTRO);
	float shake = 4 * pulse(at.card + 0.1f, 0.25f);
	cine.look += {rnd(-shake, shake), rnd(-shake, shake)};
	bright(out);
}

bool special_draw() {
	if (!live) return false;
	cine.b = {};
	cine.space = false;
	cine.world = t < at.scene || t >= at.back;
	cine.near_by = 1;
	cine.roll = 0;
	cine.look = video::scene.cam + V2(160, 90);
	jolt = 0;
	if (t < at.scene) approach();
	else if (t < at.card) {
		int n = t < at.cut2 ? 1 : t < at.cut3 ? 2 : 3;
		float from = n == 1 ? at.scene : n == 2 ? at.cut2 : at.cut3;
		cine.b.fx.a = 0.0025f;
		look->play(n, t - from);
		cine.look += {rnd(-jolt, jolt), rnd(-jolt, jolt)};
		cine.b.fx.b = std::max(cine.b.fx.b, 0.10f * pulse(from, 0.10f));          // o tranco de cada corte
		caption(look->say, at.scene + 0.15f, at.cut2 - 0.05f);
		if (float dark = std::ceil(4 * pulse(at.scene, 0.22f)) / 4; dark > 0) fill(cine.top_art, ink(0x040308, dark));
	} else if (t < at.back) plaque();
	else {                                       // de volta à luta, com o golpe já armado
		float k = ease(part(at.back, at.end));
		cine.near_by = mix(1.5f, 1, k);
		cine.look = mix(spot + V2(0, -boss->tall), video::scene.cam + V2(160, 90), k);
		cine.b.world = {mix(0.3f, 1, k), mix(0.6f, 1, k), 1, 0};
		bright(0.45f * pulse(at.back, 0.35f));
	}
	if (cine.world) {                            // perto da beirada, a câmera não mostra o que está fora da tela
		V2 half{160 / cine.near_by, 90 / cine.near_by}, o = video::scene.cam;
		cine.look = {std::clamp(cine.look.x, o.x + half.x, o.x + 320 - half.x), std::clamp(cine.look.y, o.y + half.y, o.y + 180 - half.y)};
	}
	// fora do mundo não há câmera: o tremor vira deslocamento de lente
	if (!cine.world) { V2 d = cine.look - (video::scene.cam + V2(160, 90)); d = {std::round(d.x), std::round(d.y)}; for (Batch* b : {&cine.far_art, &cine.far_light, &cine.art, &cine.light, &cine.top_art, &cine.top_light}) for (Vertex& v : b->v) v.pos += d; }
	if (cine.b.fx.g > 0) cine.b.fx.r = 0;       // o quadro em negativo não pode estourar em branco
	cine.b.view = {160, 90, t, 0.03f * (1 - part(at.back, at.end))};
	if (t < at.back) cine.b.view.a = -1;          // sem brilho, sem vinheta, sem grão: só as cores do desenho
	float bar = std::round(18 * ease(part(0, 0.3f)) * (1 - part(at.back, at.end)));
	Batch text;
	std::swap(text, video::ui);                  // as faixas ficam embaixo das legendas
	video::ui.rect({0, 0, 320, bar}, {0.01f, 0.005f, 0.02f, 1});
	video::ui.rect({0, 180 - bar, 320, bar}, {0.01f, 0.005f, 0.02f, 1});
	int from = (int)video::ui.v.size();
	for (auto r : text.runs) { r.from += from; video::ui.runs.push_back(r); }
	video::ui.v.insert(video::ui.v.end(), text.v.begin(), text.v.end());
	if (whole && t < 3.6f) font::draw(video::ui, 0, 4, "E: pular", DIM.fade(std::min(part(0.4f, 0.6f), 1 - part(3.3f, 3.6f))), 312, DIR);
	return true;
}

// ---------- andamento ----------

static Task<void> run() {
	Player& p = *story::world->player;
	on = live = story::busy = story::paused = true;
	t = before = 0;
	p.shake = 0;
	p.swing = p.cast = p.dash = 0;
	sfx::hush(true);
	if (whole) sfx::cue(std::string("esp_") + (is("lua") ? "sol" : look->id), -3);
	else sfx::play("esp_nome", 0, -4);
	std::vector<std::string> need;               // os desenhos entram na placa de vídeo um por quadro, durante a chegada
	std::istringstream list("veu " + std::string(look->pieces) + " riscosk");
	for (std::string s; list >> s;) need.push_back(piece(s));
	size_t ready = 0, enough = whole ? need.size() : 4;
	while (t < at.end) {
		co_await Delay{0};
		if (ready < enough) video::tex(need[ready++]);
		before = t;
		story::world->cam = t < at.back ? mix(cam0, cam1, ease(part(0, at.scene * 0.7f))) : mix(cam1, cam0, ease(part(at.back, at.end)));
		t += story::real_dt;
		if (float heard = sfx::cue_time(); whole && heard >= 0) t = std::max(before, std::fabs(heard - t) > 0.25f ? heard : t + (heard - t) * 0.08f);      // a imagem segue o som
		if (whole && t > 0.3f && t < at.back && (input::pressed(INTERACT) || input::pressed(PAUSE))) {
			sfx::cue_stop();
			whole = false;
			before = t = at.back;
		}
	}
	on = live = false;
	for (auto& n : need) video::forget(n);
	story::world->cam = cam0;
	sfx::hush(false);
	p.safe = std::max(p.safe, 0.5f);
	p.shake = 3;
	story::world->wave(boss->center(), 1.3f);
	story::busy = story::paused = false;
	story::lock();
}

void special(Boss* b, const std::string& line) {
	if (on || story::busy) return;
	boss = b;
	look = LOOKS;
	for (auto& l : LOOKS) if (b->id == l.id) look = &l;
	line_ = line;
	spot = b->pos;
	cam0 = story::world->cam;
	cam1 = story::world->hold(b->pos + V2(0, -b->tall));
	std::string seen = is("lua") ? "cena:sol" : "cena:" + std::string(look->id);      // a dupla divide a mesma cena
	whole = !game.did(seen);
	game.mark(seen);
	at = whole ? FULL : BRIEF;
	co::spawn(run());
}
}  // namespace cena
