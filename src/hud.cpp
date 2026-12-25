#include "hud.h"
#include "entrada.h"
#include "cena.h"
#include "historia.h"
#include "jogo.h"
#include "som.h"

Hud hud;
using video::tex;

namespace ui {
void box(const std::string& art, float m, Rect r, Col c, bool tile) {
	Tex* t = tex(art);
	const float xs[4] = {0, m, t->w - m, (float)t->w}, ys[4] = {0, m, t->h - m, (float)t->h};
	const float xd[4] = {r.x, r.x + m, r.x + r.w - m, r.x + r.w}, yd[4] = {r.y, r.y + m, r.y + r.h - m, r.y + r.h};
	for (int j = 0; j < 3; j++)
		for (int i = 0; i < 3; i++) {
			Rect s{xs[i], ys[j], xs[i + 1] - xs[i], ys[j + 1] - ys[j]}, d{xd[i], yd[j], xd[i + 1] - xd[i], yd[j + 1] - yd[j]};
			if (s.w <= 0 || s.h <= 0 || d.w <= 0 || d.h <= 0) continue;
			int nx = tile && i == 1 ? std::max(1, (int)std::lround(d.w / s.w)) : 1, ny = tile && j == 1 ? std::max(1, (int)std::lround(d.h / s.h)) : 1;
			for (int v = 0; v < ny; v++)
				for (int u = 0; u < nx; u++) video::ui.image(t, s, {d.x + d.w * u / nx, d.y + d.h * v / ny, d.w / nx, d.h / ny}, c);
		}
}
void text(float x, float y, const std::string& s, Col c, float w, Align a) { font::draw(video::ui, x, y, s, c, w, a); }
void window(Rect r) { box("ui_window", 11, r, WHITE, true); }
}  // namespace ui

static void panel(Rect r) { ui::box("ui_panel", 8, r); }
static void fill(float x, float y, float w, float h, const char* c, float a = 1) { video::ui.rect({x, y, w, h}, hex(c, a)); }

static std::string face_of(const std::string& who) {
	static const std::map<std::string, std::string> f = {
		{"Ancião Baltazar", "elder"}, {"Mercadora Zilda", "merchant"}, {"Guarda Íris", "guard"}, {"Rei Sombrio", "boss"}, {"Peregrino", "hero"},
		{"Luzia", "luzia"}, {"Tomé", "tome"}, {"Bento", "bento"}, {"Lodo", "lodo"}, {"Ossário", "ossario"}, {"Neva", "neva"}, {"Fole", "fole"}, {"Sol", "sol"}, {"Lua", "lua"},
		{"Peregrino Cinzento", "peregrino"}, {"Baltazar", "baltazar"}, {"A Noite", "noite"}};
	auto it = f.find(who);
	return it == f.end() ? "" : it->second;
}

// ---------- falas e menus ----------

Task<void> Hud::say(std::string w, Lines lines, int ic) {
	for (size_t i = 0; i < lines.size(); i++) co_await page(lines[i].who.empty() ? w : lines[i].who, lines[i].text, Options{}, lines[i].feel, ic);
	close_page();
}

Task<int> Hud::ask(std::string w, std::string t, Options o) {
	int r = co_await page(w, t, o, false, -1);
	close_page();
	co_return r;
}

Task<int> Hud::page(std::string w, std::string t, Options o, bool f, int ic) {
	story::paused = true;
	who = w;
	text = t;
	options = o;
	feel = f;
	icon = ic;
	typed = age = 0;
	sel = 0;
	if (!page_up) rise = 0;                      // a caixa sobe de baixo
	page_up = true;
	mode = PAGE;
	talks(w, true);
	int r = co_await chosen;
	talks(w, false);
	co_return r;
}

void Hud::talks(const std::string& w, bool on) {
	std::string f = face_of(w);
	if (story::world && !f.empty())
		for (Spot* s : story::world->spots()) if (s->kind == f) s->talking = on;
}

void Hud::close_page() {
	page_up = false;
	mode = NONE;
	story::lock();
	story::paused = false;
}

Task<void> Hud::tale(std::vector<std::string> pages) {
	story::paused = true;
	for (auto& p : pages) {
		text = p;
		options.clear();
		typed = age = 0;
		mode = TALE;
		co_await chosen;
	}
	mode = NONE;
	story::lock();
}

Task<void> Hud::death(int lost) {
	dead_souls = lost;
	banner_age = shout_age = 9;
	for (dead_age = 0; dead_age < 4.2f; dead_age += story::real_dt) {
		co_await Delay{0};
		if (dead_age > 1.8f && (input::pressed(INTERACT) || input::pressed(ATTACK))) break;
	}
	co_await fade(1);
	dead_age = -1;
}

void Hud::banner(const std::string& t, Col c) { banner_text = t; banner_color = c; banner_age = 0; }
void Hud::shout(const std::string& w, const std::string& t) { shout_who = w; shout_text = t; shout_age = 0; }

Task<int> Hud::menu(std::string t, std::string s, Options o, float d, int start) {
	story::paused = true;
	title = t;
	sub = s;
	options = o;
	dim = d;
	sel = std::clamp(start, 0, (int)o.size() - 1);
	age = 0;
	mode = MENU;
	int r = co_await chosen;
	story::lock();
	co_return r;
}

Task<void> Hud::open_bag() {
	story::paused = true;
	mode = BAG;
	bag.show(false);
	co_await bag.closed;
	mode = NONE;
	story::lock();
	story::paused = false;
}

Task<bool> Hud::open_shop() {
	story::paused = true;
	mode = BAG;
	bag.show(true);
	co_await bag.closed;
	mode = NONE;
	story::lock();
	story::paused = false;
	co_return bag.bought;
}

Task<void> Hud::show_keys() {
	story::paused = true;
	mode = KEYS;
	age = 0;
	sfx::play("open");
	co_await keys_closed;
	mode = NONE;
	story::lock();
}

Task<void> Hud::fade(float to) {
	while (black != to) {
		co_await Delay{0};
		black = toward(black, to, story::real_dt * 4);
	}
}

void Hud::toast(const std::string& t) { toast_text = t; toast_age = 0; }

Rect Hud::options_box() const {
	float w = 0, n = (float)rows();
	for (auto& o : options) w = std::max(w, font::width(o));
	if (mode == MENU) {
		Rect r{0, 100, std::ceil(w) + 46, n * 12 + 15};
		r.x = std::round(160 - r.w / 2);
		if (!title.empty()) r.y = 168 - r.h;
		return r;
	}
	float h = n * 12 + 13;
	return {172, 119 - h, 140, h};
}

void Hud::update(float dt) {
	time += dt;
	age += dt;
	toast_age += dt;
	banner_age += dt;
	shout_age += dt;
	tired = game.stamina < 4 ? 0.3f : std::max(0.0f, tired - dt);
	soul_count += (game.souls - soul_count) * std::min(1.0f, dt * 7);
	if (std::fabs(game.souls - soul_count) < 1) soul_count = (float)game.souls;
	rise = std::min(1.0f, rise + dt / 0.14f);
	hp_ghost = std::max((float)game.hp / game.max_hp(), hp_ghost - dt * 0.35f);
	if (game.hp < last_hp) hurt = 0.35f;
	last_hp = game.hp;
	hurt = std::max(0.0f, hurt - dt);
	if (mode == NONE) return;
	if (mode == BAG) return bag.update(dt);
	bool ready = age > 0.15f;
	if (mode == KEYS) {
		for (Act a : {INTERACT, ATTACK, PAUSE, BAG_KEY, DASH})
			if (ready && input::pressed(a)) {
				sfx::play("open");
				return keys_closed.emit(0);
			}
		return;
	}
	bool confirm = ready && (input::pressed(INTERACT) || input::pressed(ATTACK));
	if (mode == TALE) {
		float total = (float)font::length(text);
		typed += dt * 32;
		if (!confirm) return;
		if (typed < total) typed = total;
		else {
			mode = NONE;
			chosen.emit(0);
		}
		return;
	}
	if (mode == PAGE) {
		float total = (float)font::length(text);
		bool speaking = typed < total;
		blink -= dt;
		mouth += dt;
		face = speaking && int(mouth * 9) % 2 == 0 ? (feel ? 4 : 2) : blink < 0.13f ? 1 : feel ? 3 : 0;
		if (blink <= 0) blink = rnd(1.6f, 4.2f);
		if (speaking) {
			typed += dt * 50;
			if (confirm) typed = total;
			return;
		}
	}
	if (options.size() > 1) {
		int step = input::pressed(DOWN) ? 1 : input::pressed(UP) ? -1 : 0;
		int was = sel;
		if (step) sel = (sel + step + (int)options.size()) % (int)options.size();
		// o mouse também escolhe
		Rect b = options_box();
		V2 m = input::mouse();
		int row = (int)std::floor((m.y - b.y - 7) / 12);
		bool over = b.has(m) && row >= 0 && row < rows();
		row += first_row();
		if (over && !(m == last_mouse) && rows() == (int)options.size()) sel = row;
		if (int w = input::wheel_steps()) sel = std::clamp(sel - w, 0, (int)options.size() - 1);
		last_mouse = m;
		if (sel != was) sfx::play("select");
		if (input::clicked()) {
			if (over) sel = row;
			else confirm = false;
		}
	}
	if (confirm) {
		sfx::play("select");
		mode = NONE;
		chosen.emit(sel);
	}
}

// ---------- desenho ----------

/// Barra com três tons chapados: brilho, cor e sombra.
static void bar(float x, float y, float w, float h, float value, const char* a, const char* b, const char* c, float ghost = 0) {
	fill(x - 2, y - 1, w + 4, h + 2, "120b16");
	fill(x - 1, y - 2, w + 2, h + 4, "120b16");
	fill(x - 1, y - 1, w + 2, h + 2, "8c6234");
	fill(x - 1, y - 1, w + 2, 1, "c08a3a");
	fill(x, y, w, h, "1c1210");
	fill(x, y, std::round(w * std::clamp(ghost, 0.0f, 1.0f)), h, "e8c9a0");
	float f = std::round(w * std::clamp(value, 0.0f, 1.0f));
	fill(x, y, f, h, b);
	fill(x, y, f, 1, a);
	if (h > 3) fill(x, y + h - 1, f, 1, c);
}

static void quick(float x, float y, int icon, const char* key, bool on, int amount = -1) {
	Col c = on ? WHITE : Col{0.4f, 0.38f, 0.45f, 1};
	ui::box("ui_slot", 3, {x, y, 22, 22});
	if (icon < 0) video::ui.image(tex("items"), {9 * 32.0f, 0, 32, 32}, {x + 3, y + 3, 16, 16}, c);
	else video::ui.image(tex("icons"), {icon * 40.0f, 0, 40, 40}, {x + 1, y + 1, 20, 20}, c);
	video::ui.whole(tex("ui_key"), {x - 3, y - 5});
	font::draw(video::ui, x - 1, y - 7, key, INK, 0, ESQ, 1, false);
	if (amount >= 0) ui::text(x + 1, y + 10, std::to_string(amount), amount > 0 ? PAPER : hex("d8584a"), 19, DIR);
}

void Hud::draw_bars() {
	float jolt = int(hurt * 30) % 2 == 1 ? 1.0f : 0.0f;
	ui::box("ui_slot", 3, {4, 4, 32, 32});
	fill(7, 7, 26, 26, hurt > 0 ? "6b2230" : "3a2620");
	int mood = hurt > 0 || game.hp * 4 <= game.max_hp() ? 3 : 0;
	video::ui.image(tex("face_hero"), {mood * 64.0f + 22, 13, 26, 26}, {7 + jolt, 7, 26, 26});
	ui::box("ui_tag", 3, {4, 34, 32, 14});
	ui::text(4, 34, format("Nv %d", game.level), GOLD, 32, CENTRO);
	bar(41, 7, std::min(110.0f, 50.0f + game.max_hp()), 6, (float)game.hp / game.max_hp(), "e0685a", "a52a34", "651524", hp_ghost);
	bar(41, 18, std::min(110.0f, 34.0f + game.max_mp() * 2), 4, game.mp / game.max_mp(), "7fb4dc", "3a6aa8", "24406e");
	bool weak = tired > 0 && int(time * 12) % 2;
	bar(41, 27, std::min(110.0f, 20 + game.max_stamina() * 0.55f), 3, game.stamina / game.max_stamina(), weak ? "ffb090" : "b8e07a", weak ? "b05038" : "6a9a3c", "3c5a22");
	video::ui.image(tex("icons"), {37 * 40.0f, 0, 40, 40}, {39, 34, 14, 14});
	std::string souls = std::to_string((int)std::lround(soul_count));
	ui::text(53, 34, souls, hex("a8e6ea"));
	float cx = 60 + font::width(souls);
	video::ui.whole(tex("ui_coin"), {cx, 36});
	ui::text(cx + 11, 34, std::to_string(game.gold), PAPER);
	if (game.count("chave_rei") > 0 && !game.gate_open) video::ui.image(tex("icons"), {item("chave_rei").icon * 40.0f, 0, 40, 40}, {cx + 34, 28, 20, 20});
	Player* pl = story::world ? story::world->player : nullptr;
	if (pl && (pl->toxin > 0 || game.poison > 0)) {      // veneno juntando, ou já agindo
		bool ill = game.poison > 0;
		ui::text(41, 46, ill ? "Veneno!" : "Veneno", hex(ill ? "b8f05a" : "8fa85a"));
		bar(84, 52, 44, 2, ill ? game.poison / 9 : pl->toxin, "d0f07a", ill ? "8fc83a" : "5f7a34", "3c5a22");
	}
	std::string on;                              // o que o admin deixou ligado
	if (admin.god) on += "DEUS ";
	if (admin.endless) on += "INFINITO ";
	if (admin.ghost) on += "FANTASMA ";
	if (!on.empty()) ui::text(4, 58, on, hex("7fd8c8"));
	if (mode != NONE) return;
	quick(243, 154, item(game.weapon()).icon, "J", true);
	if (game.cosmic()) quick(268, 154, item("quebra_mundos").icon, "K", true);
	else quick(268, 154, -1, "K", game.mp >= 3 || admin.endless);
	bool flask = game.count("frasco") > 0 && (game.sips > 0 || !game.count("pocao"));
	quick(293, 154, flask ? 47 : 0, "Q", (flask ? game.sips : game.count("pocao")) > 0, flask ? game.sips : game.count("pocao"));
	if (story::world) {
		int row = 0;
		for (Boss* b : story::world->bosses(true)) {
			if (b->dying) continue;
			float y = 168 - row++ * 23.0f;
			ui::text(40, y - 16, b->name, GOLD, 190, CENTRO);
			bar(40, y, 190, 5, (float)b->hp / b->max_hp, "d0588a", "8a1f4a", "4c1030");
			float p = b->stun > 0 ? 1.0f : b->poise / b->poise_max;       // postura: cheia, o chefe cai atordoado
			if (p > 0.02f) fill(40 + 95 * (1 - p), y + 7, 190 * p, 1, b->stun > 0 && int(time * 10) % 2 ? "ffffff" : "f0b040");
		}
	}
	auto goal = font::wrap(game.objective(), 108);
	float w = 0;
	for (auto& l : goal) w = std::max(w, font::width(l));
	w = std::ceil(w) + 14;
	ui::box("ui_tag", 3, {316 - w, 4, w, goal.size() * 12.0f + 4});
	for (size_t i = 0; i < goal.size(); i++) ui::text(316 - w, 6 + i * 12.0f, goal[i], PAPER, w, CENTRO);
}

void Hud::draw_page() {
	float y = std::round(182 - 60 * (1 - (1 - rise) * (1 - rise)));
	panel({4, y, 312, 54});
	std::string f = face_of(who);
	bool framed = !f.empty() || icon >= 0;
	float left = framed ? 88.0f : 16.0f;
	if (framed) {
		panel({9, y - 20, 72, 72});
		fill(13, y - 16, 64, 64, "3a2620");
		fill(13, y + 24, 64, 24, "281915");      // faixa mais escura atrás dos ombros
		bool speaking = typed < font::length(text);
		float nod = speaking && int(mouth * 5) % 2 == 0 ? 1.0f : 0.0f;
		if (icon >= 0) video::ui.image(tex("icons"), {icon * 40.0f, 0, 40, 40}, {15, y - 14, 60, 60});
		else video::ui.image(tex("face_" + f), {face * 64.0f, 0, 64, 64 - nod}, {13, y - 16 + nod, 64, 64 - nod});
	}
	if (!who.empty()) {
		float w = std::ceil(font::width(who)) + 18;
		ui::box("ui_plate", 6, {left, y - 8, w, 15});
		ui::text(left, y - 7, who, GOLD, w, CENTRO);
	}
	int letters = (int)typed;
	float ty = y + 11;
	for (auto& l : font::wrap(text, 306 - left)) {
		if (letters <= 0) break;
		ui::text(left, ty, font::head(l, letters), PAPER);
		letters -= font::length(l) + 1;
		ty += 12;
	}
	if (typed < font::length(text)) return;
	if (options.empty()) {
		video::ui.whole(tex("ui_next"), {300, y + 42 + (int(time * 3) % 2 == 0 ? 1 : 0)});
		return;
	}
	Rect r = options_box();
	panel(r);
	for (size_t i = 0; i < options.size(); i++) ui::text(r.x + 19, r.y + 6 + i * 12, options[i], (int)i == sel ? GOLD : PAPER);
	video::ui.whole(tex("ui_cursor"), {r.x + 8, r.y + 9 + sel * 12.0f});
}

void Hud::draw_menu() {
	video::ui.rect({0, 0, 320, 180}, INK.fade(dim));
	if (title.empty()) {
		video::ui.whole(tex("logo"), {55, 14});
		ui::box("ui_plate", 6, {124, 5, 72, 15});
		ui::text(124, 6, "A Lenda de", GOLD, 72, CENTRO);
	} else {
		font::draw(video::ui, 10, 24, title, GOLD, 300, CENTRO, 2);
		float y = 58;
		for (auto& l : font::wrap(sub, 288)) { ui::text(16, y, l, PAPER, 288, CENTRO); y += 12; }
	}
	Rect r = options_box();
	panel(r);
	int top = first_row(), n = rows();
	for (int i = top; i < top + n; i++) ui::text(r.x, r.y + 7 + (i - top) * 12, options[i], i == sel ? GOLD : PAPER, r.w, CENTRO);
	video::ui.whole(tex("ui_cursor"), {std::round(r.x + (r.w - font::width(options[sel])) / 2) - 13, r.y + 10 + (sel - top) * 12.0f});
	if (n < (int)options.size()) {                       // barra de rolagem
		float h = r.h - 14, all = (float)options.size();
		video::ui.rect({r.x + r.w - 8, r.y + 7, 2, h}, hex("2a1c1a"));
		video::ui.rect({r.x + r.w - 8, r.y + 7 + h * top / all, 2, h * n / all}, GOLD);
	}
}

void Hud::draw_tale() {
	video::ui.rect({0, 0, 320, 180}, hex("07050f"));
	for (int i = 0; i < 90; i++) {                       // céu parado, estrelas que piscam
		float x = std::fmod(i * 73.7f, 320.0f), y = std::fmod(i * 41.3f + i * i * 0.37f, 180.0f), k = 0.35f + 0.35f * std::sin(time * (0.6f + i % 5 * 0.3f) + i);
		video::ui.rect({std::floor(x), std::floor(y), i % 11 ? 1.0f : 2.0f, i % 11 ? 1.0f : 2.0f}, (i % 3 ? hex("c8d0ff") : hex("ffe0b0")).fade(k));
	}
	auto all = font::wrap(text, 250);
	float y = std::round(88 - all.size() * 7.0f);
	int letters = (int)typed;
	for (auto& l : all) {
		if (letters <= 0) break;
		float x = std::round(160 - font::width(l) / 2);
		ui::text(x, y, font::head(l, letters), PAPER);
		letters -= font::length(l) + 1;
		y += 14;
	}
	if (typed >= font::length(text)) video::ui.whole(tex("ui_next"), {157, 158.0f + (int(time * 3) % 2 == 0 ? 1 : 0)});
}

void Hud::draw_banner() {
	float a = std::min({1.0f, banner_age / 0.35f, (3.4f - banner_age) / 0.6f});
	if (a <= 0) return;
	bool big = font::width(banner_text) * 2 < 300;
	for (int i = 0; i < 40; i++) video::ui.rect({i * 8.0f, 54, 8, 30}, INK.fade(0.72f * a * std::sin((i + 0.5f) / 40 * PI)));       // faixa que some nas pontas
	float half = std::round(130 * std::min(1.0f, banner_age / 0.7f));
	video::ui.rect({160 - half, 55, half * 2, 1}, banner_color.fade(a * 0.6f));
	video::ui.rect({160 - half, 82, half * 2, 1}, banner_color.fade(a * 0.6f));
	font::draw(video::ui, 10, big ? 57.0f : 63.0f, banner_text, banner_color.fade(a), 300, CENTRO, big ? 2 : 1);
}

void Hud::draw_keys() {
	struct Row { std::vector<std::string> keys; std::string what, pad; };
	static const std::vector<std::pair<std::string, std::vector<Row>>> GROUPS = {
		{"Movimento", {{{"W", "A", "S", "D"}, "Andar", "Direcional"}, {{"L", "Shift"}, "Esquivar", "B"}}},
		{"Combate", {{{"J", "Espaço"}, "Espada", "A"}, {{"K"}, "Bola de fogo", "X"}, {{"Q"}, "Beber frasco", "LB"}}},
		{"Aventura", {{{"E", "Enter"}, "Falar e abrir", "Y"}, {{"I", "Tab"}, "Inventário", "Back"}, {{"Esc", "P"}, "Pausa", "Start"}}},
	};
	video::ui.rect({0, 0, 320, 180}, {0.04f, 0.02f, 0.03f, 0.78f});
	ui::window({14, 3, 292, 174});
	ui::box("ui_plate", 6, {115, 8, 90, 15});
	ui::text(115, 9, "Controles", GOLD, 90, CENTRO);
	ui::text(216, 11, "Joystick", DIM, 76, CENTRO);
	float y = 24;
	for (auto& [name, rows] : GROUPS) {
		float h = rows.size() * 14.0f + 3;
		ui::box("ui_pane", 3, {22, y, 276, h});
		ui::text(28, y + 2, name, GOLD);
		for (size_t i = 0; i < rows.size(); i++) {
			float ry = y + 2 + i * 14, x = 92;
			for (auto& k : rows[i].keys) {
				float w = std::ceil(font::width(k)) + 7;
				ui::box("ui_key", 3, {x, ry, w, 13});
				font::draw(video::ui, x + 4, ry - 1, k, INK, 0, ESQ, 1, false);
				x += w + 2;
			}
			ui::text(160, ry, rows[i].what, PAPER);
			ui::text(232, ry, rows[i].pad, DIM, 60, CENTRO);
		}
		y += h + 1;
	}
	ui::text(14, 147, "Mouse: esquerdo ataca, direito lança magia", PAPER, 292, CENTRO);
	ui::text(14, 158, "F1: console de admin    F11: tela cheia    E: voltar", DIM, 292, CENTRO);
}

void Hud::draw() {
	if (cena::on) return;                        // a cutscene desenha as próprias legendas
	if (bars) draw_bars();
	if (toast_age < 2.22f) {
		float w = std::ceil(font::width(toast_text)) + 22, a = std::min(1.0f, (2.22f - toast_age) / 0.3f);
		float y = std::round(46 + 8 * std::min(1.0f, toast_age / 0.12f));
		Rect r{std::round(160 - w / 2), y, w, 16};
		ui::box("ui_plate", 6, r, WHITE.fade(a));
		ui::text(r.x, y + 1, toast_text, GOLD.fade(a), w, CENTRO);
	}
	if (banner_age < 3.4f && mode == NONE) draw_banner();
	if (shout_age < 3.6f && mode == NONE && !shout_text.empty()) {
		float a = std::min({1.0f, shout_age / 0.2f, (3.6f - shout_age) / 0.4f}), y = 128;
		if (story::world && story::world->bosses(true).size() > 1) y = 105;
		auto lines = font::wrap(shout_text, 260);
		y -= 12.0f * (lines.size() - 1);
		for (auto& l : lines) { ui::text(10, y, l, hex("ffd8f0").fade(a), 300, CENTRO); y += 12; }
	}
	if (dead_age >= 0) {
		float a = std::min(1.0f, dead_age / 1.3f);
		video::ui.rect({0, 0, 320, 180}, Col{0.05f, 0.0f, 0.02f, 0.72f * a});
		for (int i = 0; i < 40; i++) video::ui.rect({i * 8.0f, 62, 8, 46}, Col{0, 0, 0, 0.8f * a * std::sin((i + 0.5f) / 40 * PI)});
		font::draw(video::ui, 10, 64, "VOCÊ MORREU", Col{0.72f, 0.10f, 0.13f, a}, 300, CENTRO, 3);
		if (dead_age > 1.2f) ui::text(10, 114, dead_souls > 0 ? format("%d almas ficaram onde você caiu", dead_souls) : "A brasa chama você de volta", hex("a8e6ea").fade(std::min(1.0f, dead_age - 1.2f)), 300, CENTRO);
	}
	if (page_up) draw_page();
	if (mode == TALE) draw_tale();
	if (mode == MENU) draw_menu();
	if (mode == BAG) bag.draw();
	if (mode == KEYS) draw_keys();
	if (black > 0) video::ui.rect({0, 0, 320, 180}, INK.fade(black));
}
