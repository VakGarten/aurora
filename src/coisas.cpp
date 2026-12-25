// O que se põe nas áreas do segundo ato: enfeites, fogueiras, portas, névoa, paredes falsas e marcas de golpe no chão.
#include "historia.h"
#include "jogo.h"
#include "mundo.h"
#include "som.h"

static V2 cell_pos(V2i c) { return {c.x * T + 8, c.y * T + 12}; }
static V2i pos_cell(V2 p) { return {(int)std::floor(p.x / T), (int)std::floor(p.y / T)}; }
static int hash_at(V2i c) { return (int)(std::llabs((long long)c.x * 73856093LL ^ (long long)c.y * 19349663LL) % 1000); }
static const V2i AROUND[] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
static const Col FIRE{1.0f, 0.60f, 0.28f};

// ---------- enfeites ----------

void World::dress_deep(V2i c) {
	char g = at(c);
	int h = hash_at(c);
	V2 base{c.x * T + 8, c.y * T + 14};
	if (auto e = exits.find(c); e != exits.end()) {
		bool first = at(c + V2i{-1, 0}) != g && at(c + V2i{0, -1}) != g;
		if (first && g != 'E') lamp(base, {0.60f, 0.66f, 0.90f}, 0.9f, 1.4f, false, false);
		return;
	}
	if (g == 't') {
		V2 p{c.x * T + 8, c.y * T + 6};
		bool ice = info->id == "mosteiro", star = info->id == "observatorio";
		Col c1 = ice ? Col{0.55f, 0.80f, 1.15f} : star ? Col{0.72f, 0.56f, 1.15f} : FIRE;
		torches.push_back(p + V2(0, 6));
		Emitter e{p, {1.6f, 0.6f}, 22, 0.55f, 9, 19, 1.0f, 2.4f, 14 * PI / 180, 0, {0, -1}, hex("ffd070"), {0.8f, 0.2f, 0.05f, 0}, true};
		if (ice) { e.from = {0.85f, 0.97f, 1.2f, 1}; e.to = {0.15f, 0.35f, 0.9f, 0}; }
		if (star) { e.from = {1.0f, 0.88f, 1.2f, 1}; e.to = {0.40f, 0.10f, 0.9f, 0}; }
		emitters.push_back(e);
		lamp(p + V2(0, 7), c1, 1.15f, 1.55f, true, true);
	} else if (g == 'T') {
		V2 p = base + V2(h % 5 - 2.0f, h / 5 % 6 - 3.0f);
		Thing& s = prop("grandes", {info->arvore * 96.0f, 0, 96, 128}, {48, 116}, p);
		s.art.flip = h % 2 == 0;
		s.art.sway = info->arvore == 3 ? 0.0f : 1.4f;
		s.shade = 16;
		s.shade_long = 0.8f;
		tall.push_back({stills.size() - 1, {p.x - 18, p.y - 52, 36, 46}});
		if (info->arvore == 3) lamp(p + V2(0, -26), {0.55f, 0.42f, 1.0f}, 0.7f, 0.9f, false, true);
	} else if (g == 'f') {                              // parede falsa: um fio de poeira denuncia
		emitters.push_back({base + V2(0, -4), {7, 3}, 2.2f, 1.6f, 3, 8, 0.5f, 1.0f, 0.8f, 0, {0, 1}, {0.85f, 0.78f, 0.66f, 0.55f}, {0.8f, 0.7f, 0.6f, 0}, true});
	} else if (g == '~' && info->liquido.tipo == 2) {
		if ((c.x * 2 + c.y) % 5 == 0) lamp(base + V2(0, -6), {1.0f, 0.42f, 0.14f}, 0.85f, 1.35f, false, true);
		if (h < 160) emitters.push_back({base + V2(0, -6), {7, 6}, 1.1f, 1.2f, 12, 30, 0.6f, 1.5f, 0.4f, 0, {0, -1}, {1.2f, 0.75f, 0.25f, 1}, {0.9f, 0.15f, 0.05f, 0}, true});
	} else if (g == '.' && info->enfeite > 0 && h < info->enfeite && info->linhas[c.y][c.x] == '.') {
		const std::string& e = info->enfeites[(h * 7) % info->enfeites.size()];
		int i = std::atoi(e.c_str() + e.find(':') + 1);
		Thing& s = prop(e[0] == 'p' ? "props" : "coisas", {i * 48.0f, 0, 48, 64}, {24, 56}, base + V2(h % 9 - 4.0f, -float(h % 4)));
		if (i != 7 && i != 10) s.art.sway = 1.4f;
	}
}

Flame* World::fire(V2 p, const char* art, float scale, Col tint, Col light, float reach) {
	return add(std::make_unique<Flame>(p, art, scale, tint, light, reach));
}

void World::place(const std::string& all, V2i cell) {
	size_t cut = all.find(':');
	std::string what = all.substr(0, cut), arg = cut == std::string::npos ? "" : all.substr(cut + 1);
	V2 p = cell_pos(cell);
	char g = at(cell);
	auto same = [&](V2i d) { return at(cell + d) == g; };
	bool first = !same({-1, 0}) && !same({0, -1});               // de um grupo de blocos iguais, só o primeiro
	auto middle = [&] {                                          // o meio desse grupo
		V2i e = cell;
		while (at(e + V2i{1, 0}) == g) e.x++;
		while (at(e + V2i{0, 1}) == g) e.y++;
		return V2((cell.x + e.x + 1) * T / 2, (cell.y + e.y + 1) * T / 2 + 4);
	};
	auto thing = [&](int i) -> Thing& {
		Thing& t = prop("coisas", {i * 48.0f, 0, 48, 64}, {24, 56}, p + V2(0, 1));
		t.shade = 13;
		t.shade_long = 0.8f;
		return t;
	};
	auto spot_at = [&](const std::string& kind, V2 where, float up) {
		auto s = std::make_unique<Spot>();
		s->kind = kind;
		s->key = cell_key(cell);
		s->pos = where;
		s->up = up;
		return add(std::move(s));
	};
	auto dressed = [&](Spot* s, int i) {
		s->art.tex = video::tex("coisas");
		s->art.src = {i * 48.0f, 0, 48, 64};
		s->art.foot = {24, 56};
		s->shade = 13;
		s->shade_long = 0.7f;
	};
	if (what == "inimigo") add_enemy(arg, p);
	else if (what == "bau") {
		Spot* s = spot_at("chest", p, 24);
		s->chest = true;
		s->body = {-6, -10, 12, 10};
		s->art.cell(video::tex("items"), 30, 6);
		s->art.foot = {16, 26};
		s->shade = 15;
		s->shade_long = 0.6f;
		if (game.opened.count(s->key)) s->open_lid();
	} else if (what == "fogueira") {
		Spot* s = spot_at("fogueira", p, 34);
		dressed(s, 0);
		s->body = {-6, -6, 12, 6};
		if (game.fires.count(s->key)) fire(p + V2(0, -1), "fogo", 0.9f, WHITE, {1.05f, 0.62f, 0.30f}, 2.3f);
	} else if (what == "coisa") {
		int i = std::atoi(arg.c_str());
		thing(i);
		if (i == 19) {                                       // caldeirão
			lamp(p + V2(0, -8), {1.0f, 0.5f, 0.2f}, 0.7f, 0.9f, false, true);
			emitters.push_back({p + V2(0, -14), {4, 1}, 4, 1.6f, 5, 12, 1, 2.6f, 0.3f, 0, {0, -1}, {0.6f, 0.55f, 0.6f, 0.4f}, {0.5f, 0.5f, 0.55f, 0}, false});
		}
		if (i == 18) lamp(p + V2(0, -5), {0.42f, 0.95f, 0.62f}, 0.75f, 0.9f, false, true);
		if (i == 20) lamp(p + V2(0, -8), {0.62f, 0.45f, 1.1f}, 0.9f, 1.1f, false, true);
		if (i == 24) lamp(p + V2(0, -6), {0.55f, 0.75f, 1.0f}, 0.4f, 0.8f, false, false);
	} else if (what == "mole") {
		int i = std::atoi(arg.c_str());
		Thing& t = thing(i);
		t.shade = 0;
		if (i == 17) t.art.sway = 1.6f;
	} else if (what == "grande" || what == "forno" || what == "sino") {
		int i = what == "forno" ? 4 : what == "sino" ? 8 : std::atoi(arg.c_str());
		Thing& t = prop("grandes", {i * 96.0f, 0, 96, 128}, {48, 116}, p + V2(0, 1));
		t.shade = 18;
		t.shade_long = 0.7f;
		tall.push_back({stills.size() - 1, {p.x - 14, p.y - 50, 28, 44}});
		if (i == 4) {
			lamp(p + V2(0, 4), {1.1f, 0.5f, 0.18f}, 1.2f, 1.4f, false, true);
			emitters.push_back({p + V2(0, -50), {3, 1}, 5, 2.4f, 8, 16, 1.2f, 3.2f, 0.3f, 0, {0.2f, -1}, {0.32f, 0.28f, 0.30f, 0.5f}, {0.3f, 0.28f, 0.3f, 0}, false});
		}
	} else if (what == "braseiro" || what == "candelabro") {
		bool big = what == "braseiro";
		thing(big ? 1 : 7);
		if (big) fire(p + V2(0, -9), "fogo", 0.55f, WHITE, FIRE, 1.5f);
		else lamp(p + V2(0, -16), info->id == "observatorio" ? Col{0.85f, 0.68f, 1.1f} : Col{1.0f, 0.72f, 0.40f}, 1.0f, 1.3f, true, true);
	} else if (what == "chama") {
		Spot* s = spot_at("altar", p, 34);
		s->what = arg;
		dressed(s, 22);
		if (game.did("chama:" + arg)) light_flame(arg);
	} else if (what == "pedra") dressed(spot_at("pedra", p, 28), 15);
	else if (what == "alavanca") {
		Spot* s = spot_at("alavanca", p, 26);
		s->what = arg;
		bool done = game.did(format("porta:%s:%s", info->id.c_str(), arg.c_str()));
		dressed(s, done ? 9 : 8);
		s->active = !done;
	} else if (what == "porta" && (g == 'J' || g == 'K') && first) {
		Spot* s = spot_at("porta", middle(), 24);
		s->what = arg;
	} else if (what == "nevoa" && first) {
		Spot* s = spot_at("nevoa", middle(), 22);
		for (V2i d : AROUND) {
			V2i q = pos_cell(s->pos + V2(0, -2));
			for (int n = 0; n < 4 && (at(q) == 'N' || at(q) == '=' || at(q) == '.'); n++) q = q + d;       // às vezes há um corredor curto entre a névoa e a arena
			if (at(q) != '%') continue;
			V2 mid = s->pos;
			s->inside = d.x ? V2(q.x * T + 8 + d.x * 12.0f, mid.y) : V2(mid.x, q.y * T + 8 + d.y * 12.0f);
		}
	} else if (what == "chefe") {
		bool twin = arg == "sol" || arg == "lua";
		if (game.did(twin ? "solelua" : arg)) return;
		auto b = make_boss(arg);
		if (!b) return;
		b->pos = p;
		b->room = arena(cell);
		Boss* q = add(std::move(b));
		if (!boss || arg == "neva") boss = q;                    // o opcional não é o principal
		if (boss == q) boss_room = q->room;
	} else if (what == "gente") {
		if (arg == "merchant" && !game.did("luzia")) return;
		Spot* s = spot_at(arg, p, 40);
		s->body = {-5, -8, 10, 8};
		s->art.setup(arg);
		s->shade = 17;
	}
}

// ---------- portas, paredes falsas e névoa ----------

void World::open_doors(char letter, bool loud) {
	game.mark(format("porta:%s:%c", info->id.c_str(), letter));
	V2 where;
	for (int y = 0; y < size.y; y++)
		for (int x = 0; x < size.x; x++)
			if (ground[y][x] == letter) {
				ground[y][x] = under[y][x];
				where = {x * T + 8, y * T + 10};
				if (loud) burst(where, hex("c9a878"), 8);
			}
	for (auto* s : spots()) if (s->kind == "porta" && s->pos.dist(where) < 40) s->gone = s->hidden = true;
	if (loud) {
		sfx::play("porta", 0);
		player->shake = std::max(player->shake, 2.0f);
	}
	rebuild();
}

void World::open_way(char letter) {
	for (auto& [v, c] : exits)
		if (c == letter && at(v) == 'E') {
			ground[v.y][v.x] = under[v.y][v.x];
			burst(cell_pos(v), hex("c9a878"), 12);
		}
	if (Spot* s = spot(format("fechada%c", letter))) s->gone = s->hidden = true;
	sfx::play("porta", 0);
	rebuild();
}

bool World::reveal(V2 p) {
	V2i c = pos_cell(p);
	if (at(c) != 'f') return false;
	std::vector<V2i> all = {c};
	for (size_t i = 0; i < all.size(); i++)
		for (V2i d : AROUND)
			if (at(all[i] + d) == 'f' && std::find(all.begin(), all.end(), all[i] + d) == all.end()) all.push_back(all[i] + d);
	for (V2i v : all) {
		int i = wall_tile(v);
		Thing t;
		t.pos = {v.x * T + 8, (v.y + 1) * T};
		t.art.tex = video::tex(tiles_);
		t.art.src = {(i % 16) * 32.0f, (i / 16) * 32.0f, 32, 32};
		t.art.foot = {16, 32};
		crumble(t, (cell_pos(v) - player->pos).norm() * 0.6f);
	}
	for (V2i v : all) {
		game.mark("parede:" + cell_key(v));
		ground[v.y][v.x] = '.';
		for (auto& e : emitters) if (e.cell == v) e.rate = 0;
	}
	for (auto& k : copies) if (k.t.art.sky) k.life = 0;           // aqui não há estrelas atrás da parede
	sfx::play("revela", 0);
	player->shake = std::max(player->shake, 2.4f);
	game.toast("Uma passagem escondida!");
	rebuild();
	return true;
}

void World::clear_fog(Rect room) {
	bool any = false;
	for (auto* s : spots()) {
		if (s->kind != "nevoa" || !room.grow(4).has(s->inside)) continue;
		s->gone = s->hidden = any = true;
		for (V2i v : fogs)
			if (at(v) == 'N' && cell_pos(v).dist(s->pos) < 44) {
				ground[v.y][v.x] = under[v.y][v.x];
				burst(cell_pos(v) + V2(0, -8), {0.8f, 0.8f, 0.95f}, 6);
			}
	}
	if (any) rebuild();
}

void World::draw_fog(Rect view) {
	static Tex* haze = nullptr;
	if (!haze) {                                             // manchas que se repetem a cada 64 pixels na vertical
		std::vector<uint8_t> px;
		std::vector<float> n(64 * 64);
		for (int k = 0; k < 46; k++) {
			float x = rnd(0, 64), y = rnd(0, 64), r = rnd(5, 13), a = rnd(0.25f, 0.6f);
			for (int j = 0; j < 64; j++)
				for (int i = 0; i < 64; i++) {
					float dx = std::fabs(i - x), dy = std::fabs(j - y);
					dx = std::min(dx, 64 - dx);
					dy = std::min(dy, 64 - dy) * 1.5f;
					n[j * 64 + i] += a * std::max(0.0f, 1 - std::sqrt(dx * dx + dy * dy) / r);
				}
		}
		for (int j = 0; j < 128; j++)
			for (int i = 0; i < 64; i++) {
				float v = std::floor(std::min(0.99f, n[(j % 64) * 64 + i]) * 5) / 4;
				px.insert(px.end(), {uint8_t(150 + 90 * v), uint8_t(158 + 90 * v), uint8_t(205 + 50 * v), uint8_t(20 + 190 * v)});
			}
		haze = video::make(64, 128, px);
	}
	for (V2i c : fogs) {
		if (at(c) != 'N' || !view.grow(30).has(cell_pos(c))) continue;
		// uma cortina alta: clara embaixo, some em cima em faixas de 2 unidades
		const float top = -18, step = 2;
		for (int layer = 0; layer < 2; layer++)
			for (float y = top; y < T; y += step) {
				float k = (y - top) / (T - top), slide = std::floor(std::fmod(time * (layer ? 15.0f : 8.0f), 64.0f)), u = float((c.x * 32 + layer * 20) % 64);
				float wave = std::round(std::sin(time * 1.6f + y * 0.22f + layer * 2) * 1.4f);
				Vertex q[4];
				for (int i = 0; i < 4; i++) {
					bool right = i % 2, low = i / 2;
					q[i].pos = {c.x * T + (right ? T : 0), c.y * T + y + (low ? step : 0)};
					q[i].uv = {(u + wave + (right ? 32 : 0)) / 64, (std::fmod(slide + (y - top) * 2, 64.0f) + (low ? step * 2 : 0)) / 128};
					q[i].color = {0.95f, 0.95f, 1.1f, std::min(1.0f, k * 1.5f) * (layer ? 0.6f : 0.95f)};
					q[i].fx[0] = 2;
				}
				video::world.quad(haze, q);
			}
	}
}

// ---------- chamas ----------

Flame::Flame(V2 p, const char* name, float scale, Col tint, Col light, float reach) {
	pos = p;
	bump = 0.1f;
	art.tex = video::tex(name);
	art.src = {0, 0, 48, 64};
	art.foot = {24, 56};
	art.scale = 0.5f * scale;
	art.mod = tint;
	art.glow = true;
	glow = light;
	lights.push_back({{0, -8}, light, 1.25f, reach * 64, true, true, rnd() * 10});
}
void Flame::idle(float dt) {
	t += dt * 11;
	art.src.x = 48.0f * ((int)t % 8);
}

void World::light_flame(const std::string& which) {
	for (auto* list : {&things, &fresh})
		for (auto& t : *list) {
			auto* s = dynamic_cast<Spot*>(t.get());
			if (!s || s->kind != "altar" || s->what != which) continue;
			Col tint = which == "verde" ? Col{0.45f, 1.15f, 0.35f} : which == "azul" ? Col{0.40f, 0.85f, 1.35f} : which == "rubra" ? Col{1.25f, 0.42f, 0.32f} : WHITE;
			Col light = which == "verde" ? Col{0.40f, 1.0f, 0.35f} : which == "azul" ? Col{0.40f, 0.70f, 1.2f} : which == "rubra" ? Col{1.2f, 0.32f, 0.22f} : Col{0.75f, 0.45f, 1.2f};
			s->active = false;
			auto f = std::make_unique<Flame>(s->pos + V2(0, -12), which == "violeta" ? "fogo_noite" : "fogo", 0.6f, tint, light, 1.5f);
			f->world = this;
			f->bump = 13;
			fresh.push_back(std::move(f));
			return;
		}
}

// ---------- almas ----------

namespace {
struct Wisp : Thing {
	V2 vel;
	float age = 0;
	void update(float dt) override {
		age += dt;
		V2 to = world->player->center() - pos;
		vel = vel * std::exp(-2.5f * dt) + to.norm() * (age * 900 * dt);
		pos += vel * dt;
		art.mod.a = std::min(1.0f, age * 4);
		if (age > 0.25f && to.len() < 8) {
			gone = true;
			world->burst(pos, {0.7f, 0.95f, 1.1f}, 3);
		}
		if (age > 3) gone = true;
	}
};
}  // namespace

void World::soul(V2 p, int n) {
	int all = std::max(1, int(n * (1 + game.bonus(&Item::almas)) * (1 + 0.5f * game.cycle)));
	game.add_souls(all);
	popup(format("+%d", all), p + V2(0, -8), hex("a8e6ea"));
	sfx::play("alma", 0.12f, -10);
	for (int i = 0; i < std::min(10, 1 + all / 40); i++) {
		auto w = std::make_unique<Wisp>();
		w->pos = p;
		w->vel = V2::dir(rnd(0, TAU)) * rnd(40, 110);
		w->bump = 200;
		w->art.cell(video::tex("items"), 30, 25);
		w->art.scale = 0.28f;
		w->art.glow = true;
		add(std::move(w));
	}
}

void World::drop_lost() {
	if (game.lost <= 0 || game.lost_map != info->id) return;
	auto s = std::make_unique<Spot>();
	s->kind = "almas";
	s->pos = game.lost_at;
	s->up = 24;
	s->art.cell(video::tex("items"), 30, 27);
	s->art.at.y = -8;
	s->art.glow = true;
	s->lights.push_back({{0, -8}, {0.5f, 0.95f, 1.0f}, 1.0f, 60, false, true, rnd() * 10});
	add(std::move(s));
	emitters.push_back({game.lost_at + V2(0, -4), {5, 2}, 7, 1.2f, 6, 16, 0.6f, 1.4f, 0.5f, 0, {0, -1}, {0.65f, 1.0f, 1.1f, 0.9f}, {0.2f, 0.6f, 0.9f, 0}, true, {-9, -9}});
}

// ---------- marcas de golpe no chão ----------

static Col look_color(const std::string& l) {
	static const std::map<std::string, Col> c = {
		{"lodo", {0.55f, 0.85f, 0.25f}}, {"osso", {0.95f, 0.86f, 0.62f}}, {"gelo", {0.55f, 0.90f, 1.25f}}, {"fogo", {1.25f, 0.50f, 0.18f}},
		{"sol", {1.3f, 0.95f, 0.38f}}, {"lua", {0.72f, 0.78f, 1.3f}}, {"noite", {0.70f, 0.42f, 1.25f}}, {"raio", {0.95f, 0.95f, 1.2f}}, {"chao", {1.0f, 0.72f, 0.42f}}};
	auto it = c.find(l);
	return it == c.end() ? WHITE : it->second;
}

/// Desenhos feitos na hora e guardados: 2 pixels por unidade, sem suavizar.
static Tex* shape_tex(const std::string& key, int w, int h, const std::function<int(float, float)>& alpha) {
	static std::map<std::string, Tex*> all;
	Tex*& t = all[key];
	if (t) return t;
	std::vector<uint8_t> px((size_t)w * h * 4, 255);
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) px[((size_t)y * w + x) * 4 + 3] = (uint8_t)alpha(x + 0.5f, y + 0.5f);
	return t = video::make(w, h, px);
}
static int dots(float x, float y) { return ((int)x + (int)y) % 2 ? 120 : 62; }

static void shape_of(Sprite& s, Zone::Shape kind, bool edge, float r, float wide) {
	float R = r * 2;
	if (kind == Zone::LINE) {
		int w = std::max(4, (int)R), h = std::max(4, (int)(wide * 2));
		s.tex = shape_tex(format("L%d,%d,%d", w, h, edge), w, h, [=](float x, float y) {
			bool rim = x < 2 || y < 2 || x > w - 2 || y > h - 2;
			return edge ? (rim ? 230 : 0) : dots(x, y);
		});
		s.foot = {0, h / 2.0f};
	} else {
		int n = (int)std::ceil(R) + 2;
		float half = kind == Zone::CONE ? wide : 9;
		s.tex = shape_tex(format("C%d,%d,%d,%d", kind == Zone::RING ? 1 : 0, (int)R, (int)(half * 60), edge), n * 2, n * 2, [=](float x, float y) {
			float dx = x - n, dy = y - n, d = std::sqrt(dx * dx + dy * dy);
			if (kind == Zone::RING) return !edge ? 0 : d < R && d > R - 3 ? 255 : d <= R - 3 && d > R - 13 ? dots(x, y) : 0;
			float a = std::fabs(std::atan2(dy, dx));
			bool in = d < R && a < half;
			if (!in) return 0;
			bool rim = d > R - 2 || (half < 4 && (half - a) * d < 2);
			return edge ? (rim ? 235 : 0) : dots(x, y);
		});
		s.foot = {(float)n, (float)n};
	}
	s.src = {0, 0, (float)s.tex->w, (float)s.tex->h};
}

Zone* World::zone(Zone::Shape sh, V2 p, float r, float warn, int damage, const std::string& look, const Foe* owner) {
	auto z = std::make_unique<Zone>();
	z->shape = sh;
	z->pos = p;
	z->r = r;
	z->warn = warn;
	z->damage = damage;
	z->look = look;
	z->owner = owner;
	if (owner) z->pace = owner->haste;
	z->bump = -4000;                                     // sempre embaixo de todo mundo
	return add(std::move(z));
}

bool Zone::covers(V2 p, float pad) const {
	V2 d = p - pos;
	if (shape == CIRCLE) return d.len() < r + pad;
	if (shape == RING) return std::fabs(d.len() - r) < 5 + pad;
	if (shape == LINE) return d.dot(dir) > -pad && d.dot(dir) < r + pad && std::fabs(d.dot(dir.side())) < wide / 2 + pad;
	return d.len() < r + pad && (d.len() < 6 || std::fabs(std::remainder(d.angle() - dir.angle(), TAU)) < wide + pad / std::max(8.0f, d.len()));
}

void Zone::update(float dt) {
	Col c = look_color(look);
	if (!struck) dt *= pace;                             // no mesmo ritmo do dono
	age += dt;
	if (owner && !struck) {
		bool alive = false;
		for (Foe* f : world->foes()) alive |= f == owner;
		if (!alive) { gone = true; return; }
	}
	if (shape == RING) r = std::max(4.0f, std::round((r + (age > warn ? grow * dt : 0)) * 32) / 32);
	shape_now();
	if (shape == LINE || shape == CONE) art.rot = edge.rot = dir.angle();
	art.glow = edge.glow = true;
	if (age < warn) {
		float k = age / warn;
		bool blink = k > 0.75f && int(age * 24) % 2;
		edge.mod = {c.r, c.g, c.b, blink ? 1.0f : 0.45f + 0.35f * k};
		art.mod = {c.r, c.g, c.b, 0.35f + 0.5f * k};
		if (shape == CIRCLE) art.scale = 0.5f * k;
		return;
	}
	if (!struck) {
		struck = true;
		if (!quiet) {
			static const std::map<std::string, const char*> SOUND = {{"lodo", "lodo"}, {"osso", "impacto"}, {"gelo", "gelo"}, {"fogo", "fogo"}, {"sol", "raio"}, {"lua", "magia"}, {"noite", "magia"}, {"raio", "raio"}, {"chao", "impacto"}};
			auto it = SOUND.find(look);
			sfx::play(it == SOUND.end() ? "impacto" : it->second, 0.1f, -9);
			if (r > 26 && shape == CIRCLE) world->player->shake = std::max(world->player->shake, 2.6f);
		}
		int n = shape == LINE ? (int)(r / 6) : shape == RING ? 0 : (int)std::min(26.0f, r * 0.7f);
		for (int i = 0; i < n; i++) {
			V2 at = shape == LINE ? pos + dir * rnd(0, r) + dir.side() * rnd(-wide / 2, wide / 2)
				: pos + V2::dir(shape == CONE ? dir.angle() + rnd(-wide, wide) : rnd(0, TAU)) * (r * std::sqrt(rnd()));
			world->burst(at, c, 2, {0, -1});
		}
		if (then) then();
	}
	float past = age - warn;
	art.scale = 0.5f;
	bool active = shape == RING ? r < wide : past < live;
	if (active) {
		Player* pl = world->player;
		const Enemy* minion = nullptr;                       // golpe de inimigo comum não atravessa parede
		for (Foe* f : world->foes()) if (f == owner) minion = dynamic_cast<Enemy*>(f);
		if (!pl->dead && damage > 0 && covers(pl->pos + V2(0, -2), 1.5f * admin.body) && (!minion || world->clear(minion->pos, pl->pos))) {
			pl->hurt(damage, shape == LINE ? pl->center() - dir : pos);
			if (look == "lodo") pl->poison(stays ? 0.15f : 0.3f);
			if (look == "gelo") pl->slowed = 1.6f;
		}
	}
	if (shape == RING) {
		edge.mod = {c.r, c.g, c.b, std::clamp((wide - r) / 30, 0.0f, 1.0f)};
		if (!active) gone = true;
		return;
	}
	if (stays && active) {
		float a = std::min(1.0f, (live - past) * 2);
		edge.mod = {c.r, c.g, c.b, 0.55f * a};
		art.mod = {c.r * 0.8f, c.g * 0.8f, c.b * 0.8f, (0.75f + 0.12f * std::sin(age * 6)) * a};
		if (rnd() < dt * 7) world->burst(pos + V2(rnd(-r, r) * 0.6f, rnd(-r, r) * 0.6f), c, 1, {0, -1});
		return;
	}
	float a = std::max(0.0f, 1 - (past - (stays ? live : 0)) / 0.32f);
	edge.mod = {c.r * 1.3f, c.g * 1.3f, c.b * 1.3f, a};
	art.mod = {c.r * 1.5f, c.g * 1.5f, c.b * 1.5f, a * 1.9f};
	if (a <= 0 && !active) gone = true;
}

void Zone::shape_now() {
	float rr = shape == RING ? std::round(r / 2) * 2 : r;
	if (rr == drawn) return;
	drawn = rr;
	shape_of(edge, shape, true, rr, wide);
	if (shape == RING) return;
	shape_of(art, shape, false, rr, wide);
	if (shape != CIRCLE) art.rot = edge.rot = dir.angle();
}

bool World::in_danger(V2 p, float soon) const {
	for (auto& t : things) {
		if (t->gone) continue;
		if (auto* z = dynamic_cast<const Zone*>(t.get())) {
			if (z->damage <= 0) continue;
			if (z->shape == Zone::RING) {
				float d = z->pos.dist(p), ahead = z->grow * soon;
				if (z->age > z->warn && d > z->r - 6 && d < z->r + ahead + 6) return true;
			} else if ((z->warn - z->age) / z->pace < soon && z->age < z->warn + z->live && z->covers(p, 5)) return true;
		} else if (auto* s = dynamic_cast<const Shot*>(t.get())) {
			if (s->friendly) continue;
			V2 d = p - s->pos, v = s->vel.norm();
			float along = d.dot(v);
			if (along > -4 && along < s->vel.len() * soon + 6 && std::fabs(d.dot(v.side())) < 11) return true;
		}
	}
	return false;
}
