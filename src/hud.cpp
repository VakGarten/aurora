#include "hud.h"
#include "entrada.h"
#include "cena.h"
#include "historia.h"
#include "jogo.h"
#include "som.h"

Hud hud;
using video::tex;

namespace ui {
void box(const std::string& art, float m, Rect r, Col c) {
	if (art == "ui_window") { m = 20; r = r.grow(3); }
	else if (art == "ui_panel") { m = 13; r = r.grow(2); }
	Tex* t = tex(art);
	const float p = m * 2, mx = std::min(m, std::floor(r.w) / 2), my = std::min(m, std::floor(r.h) / 2);
	const float xs[4] = {0, p, t->w - p, (float)t->w}, ys[4] = {0, p, t->h - p, (float)t->h};
	const float xd[4] = {r.x, r.x + mx, r.x + r.w - mx, r.x + r.w}, yd[4] = {r.y, r.y + my, r.y + r.h - my, r.y + r.h};
	for (int j = 0; j < 3; j++)
		for (int i = 0; i < 3; i++) {
			Rect s{xs[i], ys[j], xs[i + 1] - xs[i], ys[j + 1] - ys[j]}, d{xd[i], yd[j], xd[i + 1] - xd[i], yd[j + 1] - yd[j]};
			if (s.w > 0 && s.h > 0 && d.w > 0 && d.h > 0) video::ui.image(t, s, d, c);
		}
}
void half(const std::string& art, V2 p, Col c, bool flip) {
	Tex* t = tex(art);
	video::ui.image(t, {0, 0, (float)t->w, (float)t->h}, {p.x, p.y, t->w / 2.0f, t->h / 2.0f}, c, flip);
}
void liquid(int kind, Rect r, float value, float ghost) {
	auto snap = [&](float v) { return std::round(r.w * std::clamp(v, 0.0f, 1.0f) * 2) / 2; };
	float full = snap(value), old = snap(ghost), run = std::fmod(std::floor(video::clock * 14) / 2 + kind * 13.0f, 64.0f);
	if (old > full) video::ui.rect({r.x + full, r.y, old - full, r.h}, hex("f0d8a8"));
	for (float x = 0; x < full;) {
		float w = std::min(full - x, 64 - run);
		video::ui.image(tex("hud_liquidos"), {run * 2, kind * 16.0f, w * 2, r.h * 2}, {r.x + x, r.y, w, r.h});
		x += w;
		run = 0;
	}
	if (full > 0.5f && full < r.w) video::ui.rect({r.x + full - 0.5f, r.y, 0.5f, r.h}, Col{1, 1, 1, 0.75f});
}
void text(float x, float y, const std::string& s, Col c, float w, Align a) { font::draw(video::ui, x, y, s, c, w, a); }
void window(Rect r) { box("ui_window", 20, r); }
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
	sheet = false;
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

Task<int> Hud::traits(int start) {
	static const Game::Trait ALL[] = {Game::VIGOR, Game::FOLEGO, Game::FORCA, Game::FE};
	Game n = game;
	for (auto k : ALL) n.trait[k]++;
	n.level++;
	story::paused = true;
	options = {format("vida %d > %d", game.max_hp(), n.max_hp()), format("fôlego %d > %d", (int)game.max_stamina(), (int)n.max_stamina()),
		format("ataque %d > %d", game.attack_power(), n.attack_power()),
		format("feitiço %d > %d, magia %d > %d", game.magic_power(), n.magic_power(), game.max_mp(), n.max_mp()), "Voltar"};
	title = format("Nível %d", game.level);
	sheet = true;
	dim = 0.7f;
	sel = std::clamp(start, 0, 4);
	age = 0;
	mode = MENU;
	int r = co_await chosen;
	sheet = false;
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
	if (sheet) return {22, 26, 160, 124};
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
	if (story::world)
		for (Boss* b : story::world->bosses(true)) b->ghost = std::max((float)b->hp / b->max_hp, b->ghost - dt * 0.22f);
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
		int row = (int)std::floor((m.y - b.y - 7) / row_h());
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

static std::string points(int n) {
	std::string s = std::to_string(std::abs(n));
	for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, ".");
	return n < 0 ? "-" + s : s;
}

static void rail(const char* art, float x, float y, float fill, float cap, Col c = WHITE) {
	Tex* t = tex(art);
	float h = (float)t->h, end = t->w - 56.0f;
	video::ui.image(t, {0, 0, 24, h}, {x, y, 12, h / 2}, c);
	for (float at = 0; at < fill - cap;) {
		float w = std::min(16.0f, fill - cap - at);
		video::ui.image(t, {24, 0, w * 2, h}, {x + 12 + at, y, w, h / 2}, c);
		at += w;
	}
	video::ui.image(t, {56, 0, end, h}, {x + 12 + fill - cap, y, end / 2, h / 2}, c);
}

static void quick(float cx, float cy, int icon, const char* key, bool on, int amount = -1) {
	Col c = on ? WHITE : Col{0.4f, 0.38f, 0.45f, 1};
	ui::half(amount >= 0 ? "hud_vaso_grande" : "hud_vaso", {cx - 16, cy - 16.5f});
	if (icon < 0) video::ui.image(tex("items"), {9 * 32.0f, 0, 32, 32}, {cx - 8, cy - 8, 16, 16}, c);
	else video::ui.image(tex("icons"), {icon * 40.0f, 0, 40, 40}, {cx - 10, cy - 10, 20, 20}, c);
	ui::box("ui_key", 3, {cx - 15, cy - 15, 9, 10});
	font::draw(video::ui, cx - 13, cy - 17, key, INK, 0, ESQ, 1, false);
	if (amount >= 0) ui::text(cx - 9, cy + 1, std::to_string(amount), amount > 0 ? PAPER : hex("d8584a"), 19, DIR);
}

static void soul_icon(float x, float y, float s, Col c = WHITE) { video::ui.image(tex("icons"), {37 * 40.0f, 0, 40, 40}, {x, y, s, s}, c); }

void Hud::draw_bars() {
	float jolt = int(hurt * 30) % 2 == 1 ? 1.0f : 0.0f;
	bool low = game.hp * 4 <= game.max_hp(), weak = tired > 0 && int(time * 12) % 2;
	float hp_w = std::min(98.0f, 46.0f + game.max_hp() * 0.7f), mp_w = std::min(92.0f, 34.0f + game.max_mp() * 1.4f), st_w = std::min(88.0f, 20 + game.max_stamina() * 0.42f);
	rail("hud_folego", 36, 23.5f, st_w, 2);
	ui::liquid(2, {48, 29, st_w, 4}, game.stamina / game.max_stamina());
	if (weak) video::ui.rect({48, 29, st_w, 4}, hex("c03020", 0.6f));
	rail("hud_magia", 36, 15, mp_w, 2.5f);
	ui::liquid(1, {48, 20.5f, mp_w, 5}, game.mp / game.max_mp());
	rail("hud_vida", 36, 4, hp_w, 4.5f, hurt > 0 ? Col{1, 0.75f, 0.7f, 1} : WHITE);
	ui::liquid(0, {48, 10, hp_w, 8}, (float)game.hp / game.max_hp(), hp_ghost);
	if (low) video::ui.rect({48, 10, hp_w * game.hp / std::max(1, game.max_hp()), 8}, Col{1, 0.9f, 0.8f, 0.22f + 0.22f * std::sin(time * 7)});
	for (int i = 1; i < 4; i++) video::ui.rect({48 + std::round(hp_w * i / 4), 10, 0.5f, 8}, Col{0.05f, 0, 0.02f, 0.5f});

	ui::half("hud_fundo", {11, 12});
	int mood = hurt > 0 || low ? 3 : 0;
	for (int i = 0; i < 28; i++) {
		float half = std::floor(std::sqrt(std::max(0.0f, 196 - (i - 13.5f) * (i - 13.5f))));
		video::ui.image(tex("face_hero"), {mood * 64.0f + 32 - half * 2, 4 + i * 2.0f, half * 4, 2}, {26 - half + jolt, 13.0f + i, half * 2, 1}, hurt > 0 ? Col{1, 0.6f, 0.55f, 1} : WHITE);
	}
	ui::half("hud_retrato", {0, 0});
	ui::text(6, 41, format("Nv %d", game.level), GOLD, 40, CENTRO);

	bool can = game.souls >= game.level_cost() && game.level < 99;
	std::string souls = points((int)std::lround(soul_count)), gold = points(game.gold);
	float sw = font::width(souls), cx = 66 + sw + 8, all = cx + 11 + font::width(gold) - 48;
	for (int i = 0; i < 12; i++) video::ui.rect({46 + i * (all + 14) / 12, 37, (all + 14) / 12, 13}, Col{0.03f, 0.015f, 0.03f, 0.62f * (1 - i / 12.0f * 0.8f)});
	soul_icon(49, 36, 14);
	ui::text(65, 37, souls, hex("a8e6ea"));
	ui::half("ui_moeda", {cx, 39});
	ui::text(cx + 11, 37, gold, PAPER);
	video::ui.rect({50, 50, 48, 2}, hex("0a0609"));
	ui::liquid(5, {50, 50, 48, 2}, (float)game.souls / game.level_cost());
	if (can) ui::half("hud_sinal4", {cx + 14 + font::width(gold), 36 + std::round(std::sin(time * 5) * 2) / 2}, Col{1, 1, 1, 0.75f + 0.25f * std::sin(time * 5)});
	if (game.count("chave_rei") > 0 && !game.gate_open) video::ui.image(tex("icons"), {item("chave_rei").icon * 40.0f, 0, 40, 40}, {cx + 34, 33, 20, 20});

	Player* pl = story::world ? story::world->player : nullptr;
	bool ill = game.poison > 0;
	if (pl && (pl->toxin > 0 || ill)) {
		rail("hud_folego", 36, 49.5f, 44, 2);
		ui::liquid(3, {48, 55, 44, 4}, ill ? game.poison / 9 : pl->toxin);
		ui::text(108, 51, ill ? "Veneno!" : "Veneno", hex(ill ? "b8f05a" : "8fa85a"));
	}
	std::string on;
	if (admin.god) on += "DEUS ";
	if (admin.endless) on += "INFINITO ";
	if (admin.ghost) on += "FANTASMA ";
	if (!on.empty()) ui::text(4, 62, on, hex("7fd8c8"));
	if (mode != NONE) return;
	quick(242, 160, item(game.weapon()).icon, "J", true);
	if (game.cosmic()) quick(272, 160, item("quebra_mundos").icon, "K", true);
	else quick(272, 160, -1, "K", game.mp >= 3 || admin.endless);
	bool flask = game.count("frasco") > 0 && (game.sips > 0 || !game.count("pocao"));
	quick(302, 160, flask ? 47 : 0, "Q", (flask ? game.sips : game.count("pocao")) > 0, flask ? game.sips : game.count("pocao"));
	if (story::world) {
		auto bosses = story::world->bosses(true);
		int row = 0, many = (int)std::count_if(bosses.begin(), bosses.end(), [](Boss* b) { return !b->dying; });
		for (Boss* b : bosses) {
			if (b->dying) continue;
			float y = 162 - row++ * 25.0f, w = 160;
			rail("hud_vida", 38, y - 6, w, 4.5f);
			ui::liquid(4, {50, y, w, 8}, (float)b->hp / b->max_hp, b->ghost);
			if (many == 1) ui::half("hud_asa", {5, y - 13});
			else video::ui.image(tex("hud_asa"), {52, 0, 60, 64}, {31, y - 13, 30, 32});
			float nw = font::width(b->name), mid = 50 + w / 2;
			ui::half("hud_risca", {mid - nw / 2 - 52, y - 15});
			ui::half("hud_risca", {mid + nw / 2 + 4, y - 15}, WHITE, true);
			ui::text(50, y - 17, b->name, GOLD, w, CENTRO);
			float p = b->stun > 0 ? 1.0f : b->poise / b->poise_max;
			if (p > 0.02f) video::ui.rect({mid - w * p / 2, y + 8.5f, w * p, 1}, hex(b->stun > 0 && int(time * 10) % 2 ? "ffffff" : "ffc040"));
		}
	}
	auto goal = font::wrap(game.objective(), 108);
	float w = 0;
	for (auto& l : goal) w = std::max(w, font::width(l));
	w = std::ceil(w) + 20;
	float h = goal.size() * 12.0f + 5, x = 314 - w;
	ui::box("ui_tag", 5, {x, 4, w, h});
	ui::half("hud_ponta", {x - 1, std::round(4 + h / 2 - 7.5f)});
	ui::half("hud_ponta", {x + w - 8, std::round(4 + h / 2 - 7.5f)}, WHITE, true);
	for (size_t i = 0; i < goal.size(); i++) ui::text(x, 6 + i * 12.0f, goal[i], PAPER, w, CENTRO);
}

void Hud::draw_traits() {
	static const char* NAMES[] = {"Vigor", "Fôlego", "Força", "Fé"};
	video::ui.rect({0, 0, 320, 180}, INK.fade(dim));
	ui::window({14, 16, 292, 158});
	ui::box("ui_plate", 6, {115, 11, 90, 15});
	ui::text(115, 12, "Subir de nível", GOLD, 90, CENTRO);
	int cost = game.level_cost(), left = game.souls - cost;
	bool can = left >= 0 && game.level < 99;
	const Col BLUE = hex("a8e6ea"), RED = hex("ff7a68"), GREEN = hex("a8e07a");
	for (int i = 0; i < 5; i++) {
		float y = 33 + i * 23.0f;
		bool here = i == sel;
		ui::box(here ? "ui_slot_on" : "ui_slot", 4, {24, y, 156, i < 4 ? 22.0f : 15.0f});
		if (i == 4) { ui::text(24, y + 1, "Voltar", here ? GOLD : PAPER, 156, CENTRO); break; }
		ui::half(format("hud_sinal%d", i), {27, y + 2.5f});
		std::string now = format("%s %d", NAMES[i], game.trait[i]);
		ui::text(47, y - 1, now, here ? GOLD : PAPER);
		if (here && can) ui::text(50 + font::width(now), y - 1, format("> %d", game.trait[i] + 1), GREEN);
		ui::text(47, y + 9, options[i], here ? PAPER : DIM);
		std::string price = points(cost);
		ui::text(120, y - 1, price, can ? BLUE : RED, 56, DIR);
		soul_icon(176 - font::width(price) - 13, y, 11);
	}
	ui::box("ui_pane", 3, {186, 33, 110, 107});
	auto line = [](float y, const std::string& a, const std::string& b, Col c) {
		ui::text(192, y, a, DIM);
		ui::text(192, y, b, c, 98, DIR);
	};
	ui::text(186, 38, title, GOLD, 110, CENTRO);
	line(52, "Suas almas", points(game.souls), BLUE);
	line(64, "Custo", points(cost), can ? BLUE : RED);
	line(76, can ? "Vão sobrar" : "Faltam", points(std::abs(left)), can ? GREEN : RED);
	ui::liquid(5, {192, 91, 98, 2}, (float)game.souls / cost);
	ui::text(186, 96, "Depois deste", GOLD, 110, CENTRO);
	Game next = game;
	for (int i = 0; i < 2 && next.level < 98; i++) {
		next.level++;
		line(110 + i * 12.0f, format("Nível %d", next.level + 1), points(next.level_cost()), PAPER);
	}
	int times = 0;
	long long bank = game.souls;
	for (next = game; next.level < 99 && bank >= next.level_cost(); next.level++, times++) bank -= next.level_cost();
	std::string tip = game.level >= 99 ? "Você chegou ao nível máximo." : !can ? "Faltam almas. Volte com mais." : times == 1 ? "Dá para subir 1 nível agora." : format("Dá para subir %d níveis agora.", times);
	ui::text(24, 143, tip, can ? GREEN : RED, 272, CENTRO);
	ui::text(24, 156, "Cada nível custa mais almas que o anterior.", DIM, 272, CENTRO);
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
	if (sheet) return draw_traits();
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
