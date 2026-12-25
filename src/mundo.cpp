#include "mundo.h"
#include "cena.h"
#include "historia.h"
#include "jogo.h"
#include "som.h"
#include <tuple>

// Letras que só existem no terreno pronto: p e Q coisas sólidas (Q para tiros), f parede falsa, J e K portas,
// E passagem fechada, N névoa.
static const std::string SOLID = "TFRHWDwlx+u~#toGpQfJKEN", SHOT_BLOCK = "TRHWD#toGQfJKEN", WALL = "#tGfJKE";
static constexpr float COURSE = 4, TOP = 7;           // parede: a fileira a mais de tijolos e a grossura do topo, em unidades
static const std::string KNOWN = ".,*=~BTFRHWDwlx+u:#to%G";
static bool in(const std::string& s, char c) { return c && s.find(c) != std::string::npos; }
static V2 cell_pos(V2i c) { return {c.x * T + 8, c.y * T + 12}; }
static V2i pos_cell(V2 p) { return {(int)std::floor(p.x / T), (int)std::floor(p.y / T)}; }
static int hash_at(V2i c) { return (int)(std::llabs((long long)c.x * 73856093LL ^ (long long)c.y * 19349663LL) % 1000); }

// ---------- montagem ----------

World::World(const std::string& id, const std::string& arrival) {
	info = &map_info(id);
	size = {(int)info->linhas[0].size(), (int)info->linhas.size()};
	read_ground();
	make_mask();
	if (game.gate_open) set_gate(false);
	arte = info->arte.empty() ? "" : "_" + info->arte;
	floor_ = arte.empty() ? (id == "caverna" ? "cave_floor" : "grass") : "chao" + arte;
	path_ = arte.empty() ? "dirt" : "trilha" + arte;
	arena_ = arte.empty() ? "boss_floor" : "arena" + arte;
	tiles_ = "tiles" + arte;
	for (int y = 0; y < size.y; y++)
		for (int x = 0; x < size.x; x++) {
			size_t a = stills.size(), b = lamps.size(), e = emitters.size();
			dress({x, y});
			adorn({x, y});
			for (size_t i = a; i < stills.size(); i++) stills[i].cell = {x, y};
			for (size_t i = b; i < lamps.size(); i++) lamps[i].cell = {x, y};
			for (size_t i = e; i < emitters.size(); i++) emitters[i].cell = {x, y};
			lift({x, y}, a, b, e);
		}
	make_occluders();
	V2i start{2, 2};
	bool found = false;
	if (sscanf_s(arrival.c_str(), "%d,%d", &start.x, &start.y) == 2) {          // "coluna,linha", usado pelo console
		start = {std::clamp(start.x, 1, size.x - 2), std::clamp(start.y, 1, size.y - 2)};
		found = true;
	} else if (!arrival.empty() && isdigit((unsigned char)arrival[0])) {        // ao lado de uma passagem
		start = arrive(arrival[0]);
		found = true;
	}
	for (int y = 0; y < size.y; y++)
		for (int x = 0; x < size.x; x++) {
			char c = info->linhas[y][x];
			if (!found && !arrival.empty() && c == arrival[0]) { start = {x, y}; found = true; }
			size_t a = stills.size(), b = lamps.size(), e = emitters.size();
			spawn(c, {x, y});
			lift({x, y}, a, b, e);
		}
	auto p = std::make_unique<Player>();
	p->pos = cell_pos(start);
	p->lights.push_back({{0, -8}, {1.0f, 0.86f, 0.66f}, info->luz_heroi, info->alcance_heroi * 64, id != "vila", false});
	player = add(std::move(p));
	drop_lost();
	if (info->ato == 1 && game.did("noite_caiu") && !game.did("amanhecer")) gloom = 0.7f;        // o sol se apagou
	settle();
	for (auto* s : spots())
		if (s->cell.x >= 0 && (s->chest || s->kind == "pedra" || s->kind == "fogueira") && behind_wall(s->cell)) s->pos.y -= COURSE + TOP - 4;
	for (auto* s : spots()) {                            // névoa só onde ainda há luta
		if (s->kind != "nevoa") continue;
		bool guarded = false;
		for (Boss* b : bosses()) guarded |= b->room.has(s->inside);
		if (!guarded) clear_fog({s->inside.x - 4, s->inside.y - 4, 8, 8});
	}
	settle();
	std::erase_if(things, [](auto& t) { return t->gone; });
	snap_camera();

	// o que flutua no ar acompanha a câmera
	Emitter air{cam, {190, 120}, 6, 5, 3, 9, 0.5f, 1.0f, 70 * PI / 180, 0, V2(0.4f, -1), {0.95f, 0.6f, 0.3f, 0.75f}, {0.9f, 0.4f, 0.2f, 0}, true};
	air.follow = true;
	const std::string& ar = info->ar;
	if (ar == "vagalume") { air.rate = 8; air.from = {0.75f, 0.95f, 0.5f, 0.85f}; air.to = {0.4f, 0.8f, 0.4f, 0}; }
	if (ar == "poeira") { air.rate = 8; air.from = {0.7f, 0.65f, 0.85f, 0.35f}; air.to = {0.6f, 0.55f, 0.8f, 0}; }
	if (ar == "esporo") { air.rate = 12; air.life = 6; air.from = {0.62f, 0.85f, 0.35f, 0.7f}; air.to = {0.35f, 0.6f, 0.2f, 0}; }
	if (ar == "fagulha") { air.rate = 20; air.life = 3.4f; air.vmin = 10; air.vmax = 30; air.spread = 0.5f; air.smax = 1.4f; air.from = {1.0f, 0.62f, 0.2f, 0.95f}; air.to = {0.9f, 0.15f, 0.05f, 0}; }
	if (ar == "neve") { air.rate = 62; air.life = 6; air.vmin = 14; air.vmax = 34; air.smax = 1.6f; air.spread = 0.35f; air.dir = {-0.45f, 1}; air.from = {0.92f, 0.96f, 1.0f, 0.9f}; air.to = {0.85f, 0.9f, 1.0f, 0.15f}; }
	if (ar == "estrela") { air.rate = 12; air.life = 5; air.vmin = 2; air.vmax = 10; air.from = {0.75f, 0.85f, 1.4f, 0.9f}; air.to = {0.7f, 0.4f, 1.2f, 0}; }
	emitters.push_back(air);
	for (int i = 0; i < 100; i++) ambient(0.05f);        // já começa com fumaça e chamas no ar
	sfx::music(info->musica);
}

World::~World() { video::drop(mask); }

V2i World::arrive(char letter) const {
	std::vector<V2i> all;
	for (int y = 0; y < size.y; y++) for (int x = 0; x < size.x; x++) if (info->linhas[y][x] == letter) all.push_back({x, y});
	if (all.empty()) return {2, 2};
	V2i c = all[all.size() / 2], best = c;
	for (V2i d : {V2i{0, 1}, V2i{0, -1}, V2i{1, 0}, V2i{-1, 0}})
		for (int n = 1; n <= 2; n++) {
			V2i q = c + V2i{d.x * n, d.y * n};
			if (!at(q) || in(SOLID, at(q)) || exits.count(q)) break;
			best = q;
		}
	return best;
}

Rect World::arena(V2i c) const {
	std::vector<V2i> open = {c};
	std::set<V2i> seen = {c};
	V2i a = c, b = c;
	while (!open.empty()) {
		V2i p = open.back();
		open.pop_back();
		a = {std::min(a.x, p.x), std::min(a.y, p.y)};
		b = {std::max(b.x, p.x), std::max(b.y, p.y)};
		for (V2i d : {V2i{0, 1}, V2i{0, -1}, V2i{1, 0}, V2i{-1, 0}})
			if (at(p + d) == '%' && seen.insert(p + d).second) open.push_back(p + d);
	}
	return {a.x * T, a.y * T, (b.x - a.x + 1) * T, (b.y - a.y + 1) * T};
}

/// Segundo ato: cada letra vira um terreno que bloqueia (ou não) e um chão que aparece.
void World::read_things() {
	auto starts = [](const std::string& s, const char* a) { return s.rfind(a, 0) == 0; };
	for (int y = 0; y < size.y; y++) {
		const std::string& row = info->linhas[y];
		std::string line, look;
		for (int x = 0; x < size.x; x++) {
			char c = row[x];
			V2i v{x, y};
			auto it = info->coisas.find(c);
			std::string what = it == info->coisas.end() ? "" : it->second;
			if (what.empty() && in(".=%#t~T", c)) { line += c; look += c; continue; }
			// o chão embaixo de uma coisa copia o vizinho
			char g = info->chao;
			if (x > 0 && in(".=%~", look[x - 1])) g = look[x - 1];
			else if (x + 1 < size.x && in(".=%~", row[x + 1])) g = row[x + 1];
			char top = g;
			if (c == 'f') {
				g = '.';
				top = game.did("parede:" + cell_key(v)) ? '.' : 'f';
			} else if (info->saidas.count(c)) {
				const Exit& e = info->saidas.at(c);
				exits[v] = c;
				g = '=';
				top = e.feito.empty() || game.did(e.feito) ? '=' : 'E';
			} else if (starts(what, "porta:")) {
				g = '=';
				top = game.did(format("porta:%s:%c", info->id.c_str(), c)) ? '=' : c;
			} else if (what == "nevoa") {
				g = '=';
				top = 'N';
				fogs.push_back(v);
			} else if (starts(what, "coisa:") || what == "candelabro" || what == "braseiro") {
				int n = starts(what, "coisa:") ? std::atoi(what.c_str() + 6) : 0;
				top = n == 2 || n == 14 || n == 20 || n == 24 || n == 10 ? 'Q' : n == 18 ? g : 'p';
			} else if (starts(what, "grande:") || what == "forno" || what == "sino") top = 'Q';
			else if (starts(what, "chama:")) top = 'p';
			line += top;
			look += g;
		}
		ground.push_back(line);
		under.push_back(look);
	}
}

void World::read_ground() {
	if (info->ato == 2) return read_things();
	for (int y = 0; y < size.y; y++) {
		const std::string& row = info->linhas[y];
		std::string line;
		for (int x = 0; x < size.x; x++) {
			char c = row[x];
			if (in(KNOWN, c)) {
				line += c;
				if (c == 'G') gates.push_back({x, y});
				continue;
			}
			if (info->saidas.count(c)) exits[{x, y}] = c;
			// O chão embaixo de uma "coisa" copia o vizinho, se der para andar nele.
			char g = info->chao;
			if (c == '1') g = '=';
			else if (x > 0 && in("=:%", line[x - 1])) g = line[x - 1];
			else if (x + 1 < size.x && in("=:%", row[x + 1])) g = row[x + 1];
			if (auto e = info->saidas.find(c); e != info->saidas.end() && !e->second.feito.empty() && !game.did(e->second.feito)) g = 'E';
			line += g;
		}
		ground.push_back(line);
	}
	under = ground;
	boss_room = {};
	V2i a{999, 999}, b{-1, -1};
	for (int y = 0; y < size.y; y++)
		for (int x = 0; x < size.x; x++)
			if (ground[y][x] == '%') {
				a = {std::min(a.x, x), std::min(a.y, y)};
				b = {std::max(b.x, x), std::max(b.y, y)};
			}
	if (b.x >= 0) boss_room = {a.x * T, a.y * T, (b.x - a.x + 1) * T, (b.y - a.y + 1) * T};
}

void World::make_mask() {
	std::vector<uint8_t> px;
	for (int y = 0; y < size.y; y++)
		for (int x = 0; x < size.x; x++) {
			char g = ground[y][x], u = under[y][x];
			px.push_back(in("=D", u) ? 255 : 0);
			px.push_back(in("~B", u) ? 255 : 0);
			px.push_back(u == '%' ? 255 : 0);
			px.push_back(in("#tRHWDfJKE", g) ? 255 : g == 'T' ? 140 : g == 'Q' ? 70 : 0);
		}
	mask = video::make(size.x, size.y, px);
}

char World::wall_at(V2i c) const {
	char g = at(c);
	if (in(WALL, g)) return g;
	auto e = exits.find(c);
	return e != exits.end() && info->saidas.at(e->second).tile >= 14 && at(c + V2i{0, -1}) == '#' ? 'E' : g;
}
World::Portal World::portal(V2i c) const {
	Portal p;
	char g = wall_at(c);
	int tile = in("JKE", g) ? wall_tile(c) - 16 : -1;
	if (tile < 13 || tile > 15) return p;
	int left = 0, right = 0;
	while (wall_at(c - V2i{left + 1, 0}) == g && wall_tile(c - V2i{left + 1, 0}) == tile + 16) left++;
	while (wall_at(c + V2i{right + 1, 0}) == g && wall_tile(c + V2i{right + 1, 0}) == tile + 16) right++;
	int all = left + right + 1, first = left / 4 * 4;
	p.kind = tile - 13;
	p.n = std::min(4, all - first);
	p.k = left - first;
	return p;
}
/// Parede vista de frente: tem chão logo abaixo.
bool World::is_front(V2i c) const {
	char g = wall_at(c);
	if (!in(WALL, g)) return false;
	char below = wall_at(c + V2i{0, 1});
	return (g != '#' && g != 'f') || (below && !in(WALL, below));
}
int World::wall_mask(V2i c) const {
	const V2i d[] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
	int m = 0;
	for (int i = 0; i < 4; i++) {
		char g = wall_at(c + d[i]);
		if (g && (!in(WALL, g) || is_front(c + d[i]))) m |= 1 << i;
	}
	return m;
}
/// Paredes com volume: a face ganha uma fileira de tijolos a mais e, quando há chão atrás, o topo aparece.
bool World::has_cap(V2i c) const {
	V2i up = c + V2i{0, -1};
	char g = wall_at(up);
	return in(WALL, wall_at(c)) && g && !in(WALL, g) && !in("RHWD", g) && wall_tile(up) < 0;
}
/// Sobe um pouco o que ficaria tapado pelo topo da parede logo abaixo.
void World::lift(V2i c, size_t still, size_t lamp, size_t emitter) {
	if (at(c) == 'T' || !behind_wall(c)) return;
	const float up = COURSE + TOP - 4;
	for (; still < stills.size(); still++) stills[still].pos.y -= up;
	for (; lamp < lamps.size(); lamp++) lamps[lamp].at.y -= up;
	for (; emitter < emitters.size(); emitter++) emitters[emitter].pos.y -= up;
}
bool World::behind_wall(V2i c) const { return !in(WALL, at(c)) && has_cap(c + V2i{0, 1}); }

/// Montado com pedaços dos quadros de parede da própria área.
void World::draw_cap(V2i c, Tex* tiles) {
	bool front = is_front(c), open = has_cap(c);
	V2i up = c + V2i{0, -1};
	const float x = c.x * T, y = c.y * T, half = TOP / 2;
	auto piece = [&](int tile, Rect src, Rect dst) { video::world.image(tiles, {(tile % 16) * 32.0f + src.x, (tile / 16) * 32.0f + src.y, src.w, src.h}, dst); };
	auto sides = [&](V2i q) { return (in(WALL, wall_at(q + V2i{1, 0})) ? 0 : 2) | (in(WALL, wall_at(q + V2i{-1, 0})) ? 0 : 8); };
	if (!open) {                                         // a parede continua para trás: só a fileira a mais e a borda dela
		if (!in(WALL, at(up)) || is_front(up)) return;
		int m = wall_mask(up) & 10;
		piece(m | 4, {0, 32 - TOP, 32, TOP}, {x, y - COURSE - half, T, half});
	} else {
		piece(sides(c) | 1, {0, 0, 32, TOP}, {x, y - COURSE - TOP, T, half});
		if (front) piece(sides(c) | 4, {0, 32 - TOP, 32, TOP}, {x, y - COURSE - half, T, half});
		else piece(sides(c), {0, 9, 32, 15}, {x, y - COURSE - half, T, COURSE + half});
		if (!front)
			for (int d : {-1, 1})                        // a quina com uma face ao lado
				if (is_front(c + V2i{d, 0})) piece(d < 0 ? 8 : 2, {d < 0 ? 0.0f : 26.0f, 12, 6, 8}, {d < 0 ? x : x + T - 3, y - COURSE, 3, COURSE});
		for (int d : {-1, 1})                            // encontra uma parede mais alta ao lado: apaga a borda dela
			if (in(WALL, at(c + V2i{d, 0})) && in(WALL, at(c + V2i{d, -1})) && !is_front(c + V2i{d, -1}))
				piece(0, {8, 12, 6, 2}, {d < 0 ? x - 3 : x + T, y - COURSE - TOP + 3, 3, 1});
	}
	if (!front) return;
	int h = hash_at(c);
	piece(16 + (at(c) == '#' && h % 5 == 0 ? h % 4 : 0), {0, 24, 32, 8}, {x, y - COURSE, T, COURSE});
	for (int d : {-1, 1}) {
		V2i n = c + V2i{d, 0};
		if (in(WALL, at(n)) && !is_front(n) && !has_cap(n)) piece(d < 0 ? 2 : 8, {d < 0 ? 26.0f : 0.0f, 12, 6, 8}, {d < 0 ? x - 3 : x + T, y - COURSE, 3, COURSE});
	}
	if (int k = wall_ornament(c); k >= 0) video::world.image(video::tex("adornos" + arte), {k * 32.0f, (h / 3 % 2) * 48.0f, 32, 48}, {x, y - 8, 16, 24});
	if (Portal p = portal(c); p.kind >= 0) video::world.image(video::tex("portas" + arte), {(p.n - 1) * 128.0f + p.k * 32.0f, p.kind * 48.0f, 32, 48}, {x, y - 8, 16, 24});
}
void World::adorn(V2i c) {
	static const std::map<std::string, Col> GLASS = {{"", {1.0f, 0.6f, 0.25f}}, {"santuario", {1.0f, 0.6f, 0.25f}}, {"brejo", {0.35f, 1.0f, 0.75f}}, {"catacumba", {0.6f, 1.0f, 0.3f}}, {"mosteiro", {0.5f, 0.8f, 1.1f}},
		{"forja", {1.0f, 0.45f, 0.15f}}, {"cidadela", {1.0f, 0.7f, 0.35f}}, {"observatorio", {0.65f, 0.45f, 1.1f}}, {"vazio", {0.6f, 0.45f, 1.1f}}};
	int k = wall_ornament(c);
	V2 p{c.x * T + 8, c.y * T + 10};
	auto it = GLASS.find(info->arte);
	Col glass = it == GLASS.end() ? Col{1.0f, 0.7f, 0.4f} : it->second;
	const std::string& a = info->arte;
	if (k == 3 || k == 8) lamp(p, {1.0f, 0.70f, 0.36f}, k == 8 ? 0.75f : 0.5f, 0.75f, false, true);
	else if (k == 4) lamp(p + V2(0, 10), glass, 0.8f, 1.0f, false, false);
	else if (k == 10) lamp(p, glass, 0.4f, 0.55f, false, false);
	else if (k == 7 && (a == "forja" || a == "vazio" || a == "observatorio")) lamp(p + V2(0, 4), glass, 0.5f, 0.6f, false, false);
}
int World::wall_ornament(V2i c) const {
	if (at(c) != '#' || !is_front(c)) return -1;
	int h = hash_at(c);
	bool post = c.x % 5 == 2 && is_front(c + V2i{-1, 0}) && is_front(c + V2i{1, 0});
	for (int d : {-1, 1})
		if (char g = wall_at(c + V2i{d, 0}); g != '#' && in(WALL, g)) return -1;
	if (char g = at(c + V2i{0, 1}); in("pQ", g)) return -1;
	const std::string& a = info->arte;
	bool wild = a == "brejo" || a.empty() || a == "vazio";
	if (post && !wild) return 0;
	if (h % 100 >= (wild ? 34 : 46)) return -1;
	static const std::map<std::string, std::vector<int>> KINDS = {
		{"", {7, 7, 5, 2, 10, 8, 3}}, {"santuario", {1, 1, 4, 3, 7, 8, 6}}, {"brejo", {7, 7, 7, 5, 9, 2}}, {"catacumba", {3, 3, 2, 10, 5, 8, 1, 7}}, {"mosteiro", {7, 7, 4, 1, 3, 8}},
		{"forja", {7, 2, 2, 1, 6, 9, 10}}, {"cidadela", {1, 1, 4, 4, 6, 3, 8}}, {"observatorio", {4, 4, 1, 10, 7, 8, 3}}, {"vazio", {7, 7, 5, 10, 9, 4}}};
	auto it = KINDS.find(a);
	if (it == KINDS.end()) return -1;
	return it->second[(h / 7) % it->second.size()];
}
int World::floor_mark(V2i c) const {
	char g = at(c);
	if (!in(".:", g) || exits.count(c)) return -1;
	int h = hash_at(c + V2i{17, 5});
	if (h % 100 >= 13) return -1;
	static const std::map<std::string, std::vector<int>> KINDS = {
		{"", {0, 1, 7, 2, 4}}, {"santuario", {0, 1, 2, 3, 6, 7, 12}}, {"brejo", {2, 3, 13, 5, 4}}, {"catacumba", {4, 0, 1, 12, 7, 6, 15}}, {"mosteiro", {9, 9, 7, 0, 13}},
		{"forja", {10, 10, 0, 14, 7}}, {"cidadela", {0, 1, 5, 12, 15, 7}}, {"observatorio", {11, 6, 0, 1, 11}}, {"vazio", {11, 11, 0, 1, 7}}};
	std::string a = info->arte;
	if (a.empty() && g == '.') {
		static const std::vector<int> GRASS = {13, 13, 5, 7, 3};
		return GRASS[(h / 7) % GRASS.size()];
	}
	auto it = KINDS.find(a);
	return it == KINDS.end() ? -1 : it->second[(h / 7) % it->second.size()];
}
int World::wall_tile(V2i c) const {
	char g = at(c);
	if (g == 'G') return 16 + ((std::find(gates.begin(), gates.end(), c) - gates.begin()) % 2 == 0 ? 5 : 6);
	if (g == 't') return 16 + 4;
	if (g == 'f' && is_front(c)) return 16 + 12;
	if (g == 'J' || g == 'K') return 16 + 13;
	if (g == '#' || g == 'f') {
		if (!is_front(c)) return wall_mask(c) & (has_cap(c) ? ~1 : ~0);
		int v = hash_at(c);
		return 16 + (v < 640 ? 0 : 1 + v % 3);
	}
	if (g == 'B') return 16 + 11;
	auto e = exits.find(c);
	if (e != exits.end() && info->saidas.at(e->second).tile >= 0) {
		int i = info->saidas.at(e->second).tile;
		return 16 + (g == 'E' && i == 14 ? 13 : i);
	}
	if (in("RHWD", g) && house_origin(c).x < 0) return 16 + (g == 'R' ? 12 : g == 'H' ? 13 : g == 'W' ? 14 : 15);
	return -1;
}

void World::set_gate(bool closed) {
	for (V2i c : gates) ground[c.y][c.x] = under[c.y][c.x] = closed ? 'G' : ':';
}

/// Canto de uma casa 5x3 que contém o bloco, ou (-1, -1).
V2i World::house_origin(V2i c) const {
	for (int dy = 0; dy < 3; dy++)
		for (int dx = 0; dx < 5; dx++) {
			V2i o = c - V2i{dx, dy};
			bool ok = true;
			for (int y = 0; y < 3 && ok; y++)
				for (int x = 0; x < 5 && ok; x++) ok = in(y < 2 ? "R" : "HWD", at(o + V2i{x, y}));
			if (ok && at(o + V2i{-1, 0}) != 'R' && at(o + V2i{0, -1}) != 'R') return o;
		}
	return {-1, -1};
}

Thing& World::prop(const char* art, Rect src, V2 foot, V2 p) {
	Thing t;
	t.pos = p;
	t.art.tex = video::tex(art);
	t.art.src = src;
	t.art.foot = foot;
	stills.push_back(t);
	return stills.back();
}

void World::lamp(V2 p, Col c, float energy, float reach, bool cast, bool flicker) {
	lamps.push_back({p, c, energy, reach * 64, cast, flicker, rnd() * 10});
}

static Emitter flame(V2 p) { return {p, {1.6f, 0.6f}, 22, 0.55f, 9, 19, 1.0f, 2.4f, 14 * PI / 180, 0, {0, -1}, hex("ffd070"), {0.8f, 0.2f, 0.05f, 0}, true}; }
static Emitter smoke(V2 p) { return {p, {2, 1}, 3.5f, 4, 6, 11, 2, 5, 10 * PI / 180, 0, {0.35f, -1}, {0.5f, 0.48f, 0.55f, 0.35f}, {0.5f, 0.48f, 0.55f, 0}, false}; }

void World::dress(V2i c) {
	char g = at(c);
	int h = hash_at(c);
	V2 base{c.x * T + 8, c.y * T + 14};
	auto thing = [&](int i, V2 p) -> Thing& { return prop("props", {i * 48.0f, 0, 48, 64}, {24, 56}, p); };
	bool exit = exits.count(c) > 0;
	if (info->ato == 2) return dress_deep(c);
	switch (g) {
	case 'T': {
		int v = h < 70 ? 3 : h % 3;
		V2 p = base + V2(h % 5 - 2.0f, 0);
		Thing& s = prop("tree", {v * 72.0f, 0, 72, 104}, {36, 94}, p);
		s.art.flip = h % 2 == 0;
		s.art.sway = v == 3 ? 0.0f : 1.6f;
		s.shade = 15;
		s.shade_long = 0.85f;
		tall.push_back({stills.size() - 1, {p.x - 17, p.y - 46, 34, 40}});
		break;
	}
	case 'F': {
		bool side = at(c + V2i{-1, 0}) == 'F' || at(c + V2i{1, 0}) == 'F';
		bool up_down = at(c + V2i{0, -1}) == 'F' || at(c + V2i{0, 1}) == 'F';
		if (up_down) prop("tiles", {9 * 32.0f, 32, 32, 32}, {16, 24}, base);
		if (side || !up_down) {
			Thing& s = prop("tiles", {8 * 32.0f, 32, 32, 32}, {16, 24}, base);
			s.shade = 4;
			s.shade_long = 0.8f;
			s.bump = 0.01f;
		}
		break;
	}
	case 'R':
		if (house_origin(c) == c) {
			V2 foot{(c.x + 2.5f) * T, (c.y + 3) * T - 1};
			Thing& s = prop("house", {(h % 3) * 176.0f, 0, 176, 150}, {88, 138}, foot);
			s.shade = 4;
			s.shade_long = 0.55f;
			tall.push_back({stills.size() - 1, {foot.x - 40, foot.y - 66, 80, 44}});
			emitters.push_back(smoke(foot + V2((h % 3) % 2 == 0 ? 21.0f : -21.0f, -66)));
			for (float q : {-1.0f, 1.0f}) lamp(foot + V2(14 * q, 4), {1.0f, 0.66f, 0.32f}, 0.75f, 0.62f, false, true);
		}
		break;
	case 'w': case 'l': case 'x': case '+': case 'o': case 'u': {
		int i = g == 'w' ? 0 : g == 'l' ? 1 : g == 'x' ? 2 : g == '+' ? 3 : g == 'o' ? 4 : 5;
		thing(i, base + V2(0, -1)).shade = g == 'w' || g == 'o' ? 14.0f : 9.0f;
		if (g == 'l') lamp(base + V2(4, -10), {1.0f, 0.74f, 0.42f}, 1.0f, 1.35f, true, true);
		break;
	}
	case 't': {
		V2 p{c.x * T + 8, c.y * T + 6};
		torches.push_back(p + V2(0, 6));
		emitters.push_back(flame(p));
		lamp(p + V2(0, 7), {1.0f, 0.60f, 0.28f}, 1.15f, 1.45f, true, true);
		break;
	}
	case ',': thing(h % 3 > 0 ? 8 : 9, base + V2(h % 7 - 3.0f, 0)).art.sway = 1.5f; break;
	case '*': thing(info->id == "vila" || h % 2 == 0 ? 12 : 6, base + V2(h % 5 - 2.0f, 0)).art.sway = 1.2f; break;
	case '.':
		if (exit) break;
		if (h < 60) thing(8, base + V2(h % 9 - 4.0f, -float(h % 5))).art.sway = 1.5f;
		else if (h < 82 && info->id == "floresta") thing(h % 3 == 0 ? 9 : h % 3 == 1 ? 6 : 11, base);
		break;
	case ':':
		if (exit) lamp(base, {0.55f, 0.68f, 0.95f}, 1.0f, 1.5f, false, false);
		else if (h < 28) thing(7, base);
		else if (h < 95 && at(c + V2i{0, -1}) == '#') {
			thing(10, base + V2(0, -7));
			lamp(base + V2(0, -8), {1.0f, 0.72f, 0.4f}, 0.7f, 0.6f, false, true);
		}
		break;
	}
}

void World::make_occluders() {
	for (int y = 0; y < size.y; y++)
		for (int x = 0; x < size.x;) {
			char g = at({x, y});
			if (g == 'T') occluders.push_back({x * T + 5.5f, y * T + 9, 5, 4});
			if (g == '#' && !is_front({x, y})) {
				int x0 = x;
				while (x < size.x && at({x, y}) == '#' && !is_front({x, y})) x++;
				occluders.push_back({x0 * T + 2, y * T, (x - x0) * T - 4, T});
			} else x++;
		}
}

void World::spawn(char c, V2i cell) {
	V2 p = cell_pos(cell);
	if (auto way = info->saidas.find(c); way != info->saidas.end()) {
		if (at(cell) == 'E' && !spot(format("fechada%c", c))) {                    // um recado por passagem fechada
			auto s = std::make_unique<Spot>();
			s->kind = format("fechada%c", c);
			s->what = way->second.fechado;
			s->pos = p;
			s->up = 30;
			add(std::move(s));
		}
		return;
	}
	if (auto t = info->coisas.find(c); t != info->coisas.end()) return place(t->second, cell);
	if (c == 'O') return place("fogueira", cell);
	if (info->ato == 2) return;
	if (c == 'e' && game.did("noite_caiu")) return;                               // Baltazar foi embora com o Cristal
	if (c == 'm' && game.did("luzia")) return;                                   // Zilda mudou a loja para o Santuário
	switch (c) {
	case 's': add_enemy("gosma", p); break;
	case 'r': add_enemy("gosma_vermelha", p); break;
	case 'b': add_enemy("morcego", p); break;
	case 'k': add_enemy("esqueleto", p); break;
	case 'e': case 'm': case 'g': {
		auto s = std::make_unique<Spot>();
		s->kind = c == 'e' ? "elder" : c == 'm' ? "merchant" : "guard";
		s->pos = p;
		s->body = {-5, -8, 10, 8};
		s->art.setup(s->kind);
		s->shade = 17;
		s->up = 40;
		if (c != 'g') s->lights.push_back({{c == 'e' ? -6.0f : 6.0f, -14}, {1.0f, 0.7f, 0.36f}, 0.6f, 0.7f * 64, false, true, rnd() * 10});
		add(std::move(s));
		break;
	}
	case 'c': return place("bau", cell);
	case 'X':
		if (game.quest < 2) {
			auto b = make_boss("rei");
			b->pos = p;
			b->room = boss_room;
			boss = add(std::move(b));
		}
		break;
	case 'G':
		if (!gates.empty() && cell == gates[0] && !game.gate_open) {
			auto s = std::make_unique<Spot>();
			s->kind = "gate";
			s->up = 28;
			s->pos = {(cell.x + 1) * T, (cell.y + 1) * T};
			add(std::move(s));
		}
		break;
	}
}

// ---------- consultas ----------

bool World::blocks_shot(V2 p) const {
	char g = at(pos_cell(p));
	return !g || in(SHOT_BLOCK, g);
}
bool World::walkable(V2 p) const {
	char g = at(pos_cell(p));
	return g && (!in(SOLID, g) || (g == '~' && info->raso));
}
bool World::clear(V2 a, V2 b) const {
	a.y -= 3;                                            // na altura do pé: é onde ficam os blocos
	b.y -= 3;
	int n = std::max(1, (int)std::ceil(a.dist(b) / 3));
	for (int i = 1; i < n; i++) if (blocks_shot(a + (b - a) * ((float)i / n))) return false;
	return true;
}

std::vector<Zone*> World::zones() {
	std::vector<Zone*> r;
	for (auto* list : {&things, &fresh}) for (auto& t : *list) if (!t->gone) if (auto* z = dynamic_cast<Zone*>(t.get())) r.push_back(z);
	return r;
}
std::vector<Boss*> World::bosses(bool awake_only) {
	std::vector<Boss*> r;
	for (auto& t : things) if (!t->gone) if (auto* b = dynamic_cast<Boss*>(t.get())) if (!awake_only || b->awake) r.push_back(b);
	return r;
}
Spot* World::spot(const std::string& kind) {
	for (auto* list : {&things, &fresh})
		for (auto& t : *list) if (!t->gone && t->kind == kind) if (auto* s = dynamic_cast<Spot*>(t.get())) return s;
	return nullptr;
}
V2 World::find(char letter) const {
	for (int y = 0; y < size.y; y++)
		for (int x = 0; x < size.x; x++)
			if (info->linhas[y][x] == letter) return cell_pos({x, y});
	return player->pos;
}
std::vector<Foe*> World::foes() {
	std::vector<Foe*> r;
	for (auto& t : things) if (!t->gone) if (Foe* f = t->foe()) r.push_back(f);
	return r;
}
std::vector<Shot*> World::shots() {
	std::vector<Shot*> r;
	for (auto& t : things) if (!t->gone) if (auto* s = dynamic_cast<Shot*>(t.get())) r.push_back(s);
	return r;
}
std::vector<Spot*> World::spots() {
	std::vector<Spot*> r;
	for (auto& t : things) if (!t->gone) if (auto* s = dynamic_cast<Spot*>(t.get())) r.push_back(s);
	return r;
}

bool World::is_water(V2 p) const { V2i c = pos_cell(p); return at(c) && under[c.y][c.x] == '~'; }

void World::unstick() {
	V2 from = player->pos;
	for (int i = 0; !walkable(player->pos) && i < 4000; i++) {
		V2 q = from + V2::dir(i * 2.4f) * (i * 0.12f);
		if (walkable(q)) player->pos = q;
	}
}

bool World::slide(V2& pos, V2 move, V2 offset, float radius, bool over_water) const {
	bool hit = false;
	int steps = std::max(1, (int)std::ceil(move.len() / 3.0f));
	for (int s = 0; s < steps; s++) {
		pos += move * (1.0f / steps);
		for (int pass = 0; pass < 4; pass++) {           // sempre resolve primeiro o encontro mais fundo
			V2 c = pos + offset, push;
			float deep = 0.001f;
			auto test = [&](Rect r) {
				V2 q{std::clamp(c.x, r.x, r.x + r.w), std::clamp(c.y, r.y, r.y + r.h)};
				V2 d = c - q;
				float l = d.len();
				if (l < 1e-4f) {                          // o centro entrou: sai pelo lado mais perto
					float a = c.x - r.x, b = r.x + r.w - c.x, u = c.y - r.y, v = r.y + r.h - c.y, m = std::min({a, b, u, v});
					if (m + radius > deep) { deep = m + radius; push = (m == a ? V2(-1, 0) : m == b ? V2(1, 0) : m == u ? V2(0, -1) : V2(0, 1)) * deep; }
				} else if (radius - l > deep) { deep = radius - l; push = d * (deep / l); }
			};
			V2i m = pos_cell(c);
			for (int y = -1; y <= 1; y++)
				for (int x = -1; x <= 1; x++) {
					V2i n = m + V2i{x, y};
					char g = at(n);
					if (!g || (in(SOLID, g) && !((over_water || info->raso) && g == '~'))) test({n.x * T, n.y * T, T, T});
				}
			for (auto& t : things)
				if (auto* b = dynamic_cast<Spot*>(t.get()))
					if (b->body.w > 0) test({b->pos.x + b->body.x, b->pos.y + b->body.y, b->body.w, b->body.h});
			if (push.zero()) break;
			pos += push;
			hit = true;
		}
	}
	return hit;
}

// ---------- acontecimentos ----------

void World::settle() {
	for (auto& t : fresh) things.push_back(std::move(t));
	fresh.clear();
}

Enemy* World::add_enemy(const std::string& kind, V2 p) { return add(std::make_unique<Enemy>(kind, p)); }

Shot* World::shoot(V2 p, V2 vel, int damage, bool friendly, int frame) {
	auto s = std::make_unique<Shot>();
	s->pos = p;
	s->vel = vel;
	s->damage = damage;
	s->friendly = friendly;
	s->frame = frame;
	s->bump = 200;                                       // sempre por cima
	s->art.cell(video::tex("items"), 30, frame);
	s->art.rot = vel.angle();
	s->art.glow = frame != 8;
	if (frame == 9) s->lights.push_back({{}, {1.0f, 0.6f, 0.25f}, 1.2f, 64, false, false});
	if (frame == 10) s->lights.push_back({{}, {0.85f, 0.25f, 0.65f}, 0.7f, 36, false, false});
	if (frame >= 18) {
		static const Col GLOW[] = {{0.45f, 0.75f, 0.25f}, {0.5f, 0.8f, 1.2f}, {0, 0, 0}, {1.2f, 0.5f, 0.15f}, {0.7f, 0.8f, 1.3f}, {1.3f, 1.0f, 0.5f}, {0.9f, 0.85f, 1.3f}, {0.6f, 0.9f, 1.1f}, {0.6f, 0.5f, 1.1f}, {1, 1, 1}, {0.6f, 0.4f, 1.3f}, {1.3f, 0.9f, 0.4f}};
		Col c = GLOW[std::min(frame - 18, 11)];
		if (c.r > 0) s->lights.push_back({{}, c, 0.8f, 40, false, false});
		s->art.glow = frame != 20;
	}
	return add(std::move(s));
}

void World::drop(const std::string& kind, V2 p) {
	auto d = std::make_unique<Pickup>();
	d->kind = kind;
	d->pos = p;
	d->shade = 8;
	d->shade_long = 0;
	int frame = kind == "coin" ? 2 : kind == "heart" ? 3 : kind == "crystal" ? 5 : -1;
	d->vz = kind == "crystal" ? 0.0f : rnd(75, 120);
	if (kind == "coin" || kind == "heart") d->vel = V2::dir(rnd(0, TAU)) * rnd(18, 52);
	if (frame >= 0) d->art.cell(video::tex("items"), 30, frame);
	else d->art.cell(video::tex("icons"), 48, item(kind).icon);
	if (kind == "coin" || kind == "heart") d->art.scale = 0.34f;
	if (kind == "crystal") {
		d->art.glow = true;
		d->lights.push_back({{0, -6}, {0.45f, 0.85f, 1.0f}, 1.3f, 1.6f * 64, false, true});
	}
	d->art.at.y = -7;
	add(std::move(d));
}

void World::popup(const std::string& t, V2 p, Col c) { popups.push_back({p + V2(-4 + rnd(-5, 5), -34), t, c, 0, rnd(-14, 14)}); }

void World::burst(V2 p, Col c, int n, V2 dir) {
	for (int i = 0; i < n; i++) {
		float a = dir.zero() ? rnd(0, TAU) : dir.angle() + rnd(-38, 38) * PI / 180;
		float life = 0.45f;
		sparks.push_back({p, V2::dir(a) * rnd(25, 85), life, life, rnd(0.5f, 1.6f), 90, c, c, true});
	}
}

void World::debris(V2 p, Col c, int n, V2 dir) {
	for (int i = 0; i < n; i++) {
		float s = (float)rndi(2, 5);
		V2 v = dir * rnd(20, 95) + V2::dir(rnd(0, TAU)) * rnd(8, 42);
		chunks.push_back({video::white(), {0, 0, s, s * rnd(0.6f, 1.0f)}, p + V2(rnd(-4, 4), rnd(2, 8)), v, rnd(4, 12), rnd(40, 115), rnd(0, TAU), rnd(-12, 12), rnd(0.8f, 1.8f), false, c.mul(rnd(0.55f, 1.05f))});
	}
}

void World::swipe(V2 c, V2 aim, float r, float half, float k, Col col) {
	for (int i = 0; i < 4; i++) {
		float a = aim.angle() - half + 2 * half * std::clamp(k + i * 0.035f, 0.0f, 1.0f), life = rnd(0.10f, 0.20f);
		V2 d = V2::dir(a);
		sparks.push_back({c + d * (r * rnd(0.62f, 1.0f)), d.side() * -26, life, life, rnd(0.6f, 1.7f), 0, col, col.fade(0), true});
	}
}

void World::hack(V2 c, V2 aim, float r) {
	for (auto& s : stills) {
		if (s.hidden || s.pos.dist(c) > r + 14) continue;
		V2 d = s.pos + V2(0, -4) - c;
		bool hit = d.len() < 12 || (d.len() < r + 6 && d.norm().dot(aim) > 0.3f);
		if (!hit) continue;
		char g = at(s.cell);
		if (g == 'T') {                              // a árvore treme e solta folhas
			if (std::fabs(s.tilt_v) < 1) { s.jolt(0, aim.x * 0.10f + 0.04f); burst(s.pos + V2(rnd(-10, 10), -36), {0.42f, 0.55f, 0.28f}, 5, {0, 1}); }
		} else if (g == 'u') {                       // barril: quebra e pode ter alguma coisa dentro
			debris(s.pos + V2(0, -8), hex("8a5a34"), 14, aim);
			debris(s.pos + V2(0, -8), hex("5c6068"), 4, aim);
			sfx::play("impacto", 0.2f, -8);
			s.hidden = true;
			ground[s.cell.y][s.cell.x] = under[s.cell.y][s.cell.x] = info->chao;
			broken = true;
			player->shake = std::max(player->shake, 1.4f);
			if (float k = rnd(); k < 0.55f) drop("coin", s.pos);
			else if (k < 0.75f) drop("heart", s.pos);
		} else if (s.art.sway > 0) {                 // mato, flor, cogumelo
			debris(s.pos + V2(0, -4), info->ato == 1 ? Col{0.36f, 0.55f, 0.28f} : info->tone_high.a > 0 ? Col{0.45f, 0.5f, 0.42f} : Col{0.4f, 0.48f, 0.36f}, 6, aim);
			s.hidden = true;
			if (rnd() < 0.05f) drop("coin", s.pos);
		}
	}
}

/// Mola com amortecimento: volta ao normal depois de dois ou três balanços.
void Thing::spring(float dt) {
	auto pull = [&](float& x, float& v) {
		v += (-520 * x - 17 * v) * dt;
		x = std::clamp(x + v * dt, -0.45f, 0.45f);
		if (std::fabs(x) < 0.002f && std::fabs(v) < 0.05f) x = v = 0;
	};
	pull(art.fat, fat_v);
	pull(art.tilt, tilt_v);
}

void World::physics(float dt) {
	for (int k = 0; k < 2; k++) for (auto& t : things) t->spring(dt / 2);
	kick = kick * std::exp(-13 * dt);
	// o mato se dobra para longe de quem passa
	std::vector<const Thing*> feet = {player};
	for (Foe* f : foes()) if (f->pos.dist(cam) < 230) feet.push_back(f);
	for (auto& s : stills) {
		if (s.hidden || std::fabs(s.pos.x - cam.x) > 190 || std::fabs(s.pos.y - cam.y) > 130) continue;
		if (s.art.sway > 0 && at(s.cell) != 'T')
			for (auto* f : feet) {
				V2 d = s.pos - f->pos;
				if (std::fabs(d.x) < 10 && std::fabs(d.y) < 8) s.tilt_v += (d.x < 0 ? -1.0f : 1.0f) * (1 - std::fabs(d.x) / 10) * 170 * dt;
			}
		if (s.art.fat != 0 || s.art.tilt != 0 || s.fat_v != 0 || s.tilt_v != 0) s.spring(dt);
	}
	// corpos: um empurra o outro, e quem vem voando passa a pancada adiante
	std::vector<Enemy*> all;
	for (Foe* f : foes()) if (auto* e = dynamic_cast<Enemy*>(f)) all.push_back(e);
	for (size_t i = 0; i < all.size(); i++)
		for (size_t j = i + 1; j < all.size(); j++) {
			Enemy *a = all[i], *b = all[j];
			if (a->data->flies != b->data->flies) continue;
			V2 d = b->pos - a->pos;
			float want = (a->radius + b->radius) * 0.72f, l = d.len();
			if (l >= want) continue;
			if (l < 0.01f) { d = V2::dir(rnd(0, TAU)); l = 1; }
			V2 n = d * (1 / l);
			float ma = a->data->heavy ? 3.0f : 1.0f, mb = b->data->heavy ? 3.0f : 1.0f, deep = std::min(want - l, 60 * dt);
			slide(a->pos, n * (-deep * mb / (ma + mb)), {0, -3}, 5, a->data->flies);
			slide(b->pos, n * (deep * ma / (ma + mb)), {0, -3}, 5, b->data->flies);
			for (auto [p, q, way] : {std::tuple<Enemy*, Enemy*, float>{a, b, 1.0f}, std::tuple<Enemy*, Enemy*, float>{b, a, -1.0f}}) {
				float hit = p->knock.dot(n * way);
				if (hit < 85 || q->knock.len() > 60) continue;
				q->knock += n * (way * hit * 0.7f * (p->data->heavy ? 1.6f : 1.0f) / (q->data->heavy ? 3.0f : 1.0f));
				p->knock = p->knock * 0.4f;
				q->jolt(0.16f, n.x * way * 0.14f);
				p->jolt(0.12f);
				burst(p->center() + d * 0.5f, hex("e8dcc0"), 5);
				sfx::play("hit", 0.2f, -16);
			}
		}
	if (player->dash > 0 && !player->dead)           // a esquiva abre caminho
		for (Enemy* e : all) {
			V2 d = e->pos - player->pos;
			if (d.len() > 13 || e->knock.len() > 40) continue;
			e->knock = (d.norm() + player->dash_dir * 0.6f).norm() * (e->data->heavy ? 30.0f : 85.0f);
			e->jolt(0.14f, sgn(d.x) * 0.12f);
		}
}

void World::fade_copy(const Thing& t) {
	Thing g;
	g.pos = t.pos;
	g.art = t.art;
	g.art.mod = {0.55f, 0.65f, 0.95f, 0.45f};
	copies.push_back({g, 0.25f});
}

// ---------- barreiras quebradas ----------

static const std::string BREAKS = "TFRHWDwlx+uo#tGpQfJKEN";

/// Corta o desenho em pedaços que voam, e deixa no lugar uma silhueta cheia de estrelas que se desfaz.
void World::crumble(const Thing& t, V2 push) {
	const Sprite& s = t.art;
	float c = std::clamp(std::sqrt(s.src.w * s.src.h / 26.0f), 8.0f, 30.0f);
	for (float y = 0; y < s.src.h; y += c)
		for (float x = 0; x < s.src.w; x += c) {
			V2 l = V2((s.flip ? s.src.w - x - c : x) + c / 2 - s.foot.x, y + c / 2 - s.foot.y) * s.scale;
			float w = std::min(c, s.src.w - x), h = std::min(c, s.src.h - y);
			chunks.push_back({s.tex, {s.src.x + x, s.src.y + y, w, h}, t.pos + V2(l.x, rnd(-3, 3)), push * rnd(25, 105) + V2(l.x * rnd(1, 3), rnd(-26, 26)),
				std::max(0.0f, -l.y), rnd(20, 95), 0, rnd(-9, 9), rnd(0.9f, 1.7f), s.flip});
		}
	Copy hole{t, 0.75f, 0.75f, 1};
	hole.t.art.sky = true;
	hole.t.art.sway = 0;
	hole.t.art.mod = WHITE;
	hole.t.shade = 0;
	copies.push_back(hole);
}

bool World::shatter(V2i c, V2 push, bool quiet) {
	char g = at(c);
	if (!in(BREAKS, g)) return false;
	std::vector<V2i> all = {c};
	V2i house = in("RHWD", g) ? house_origin(c) : V2i{-1, -1};
	if (house.x >= 0) {
		all.clear();
		for (int y = 0; y < 3; y++) for (int x = 0; x < 5; x++) all.push_back(house + V2i{x, y});
	}
	if (g == 'G') {
		all = gates;
		game.gate_open = true;                   // a chave não faz mais falta
		for (auto* s : spots()) if (s->kind == "gate") s->gone = s->hidden = true;
	}
	if (in("JKEN", g)) {                         // portas e névoas quebram inteiras, e continuam abertas
		all = {c};
		for (size_t i = 0; i < all.size(); i++)
			for (V2i d : {V2i{0, 1}, V2i{0, -1}, V2i{1, 0}, V2i{-1, 0}})
				if (at(all[i] + d) == g && std::find(all.begin(), all.end(), all[i] + d) == all.end()) all.push_back(all[i] + d);
		if (in("JK", g)) game.mark(format("porta:%s:%c", info->id.c_str(), g));
		for (auto* s : spots())
			if (s->kind == "porta" || s->kind == "nevoa" || s->kind.rfind("fechada", 0) == 0)
				for (V2i v : all) if (cell_pos(v).dist(s->pos) < 20) s->gone = s->hidden = true;
	}
	for (V2i v : all) {                          // os desenhos primeiro, enquanto o mapa ainda sabe o que era
		int i = wall_tile(v);
		if (i < 0 || quiet) continue;
		Thing t;
		t.pos = {v.x * T + 8, (v.y + 1) * T};
		t.art.tex = video::tex(tiles_);
		t.art.src = {(i % 16) * 32.0f, (i / 16) * 32.0f, 32, 32};
		t.art.foot = {16, 32};
		crumble(t, push);
	}
	for (V2i v : all) {
		if (in("pQfJKEN", at(v))) ground[v.y][v.x] = under[v.y][v.x];
		else ground[v.y][v.x] = under[v.y][v.x] = info->chao;
		for (auto& s : stills)
			if (s.cell == v && !s.hidden) {
				if (!quiet) crumble(s, push);
				s.hidden = true;
			}
		for (auto& l : lamps) if (l.cell == v) l.energy = 0;
		for (auto& e : emitters) if (e.cell == v) e.rate = 0;
		std::erase_if(torches, [&](V2 p) { return pos_cell(p) == v; });
		if (!quiet) stardust({v.x * T + 8, v.y * T + 8}, 7, 9, push * 40);
	}
	broken = true;
	if (!quiet) {
		player->shake = std::max(player->shake, all.size() > 4 ? 3.5f : 1.8f);
		if (crash_wait <= 0) { sfx::play("cosmo_quebra", 0.12f, -9); crash_wait = 0.13f; }
	}
	return true;
}

void World::shatter_view() {
	V2 c = cam - V2(video::W / 2, video::H / 2);
	V2i a = pos_cell(c), b = pos_cell(c + V2(video::W - 1, video::H + 40));      // copas de árvores logo abaixo também aparecem
	for (int y = a.y; y <= b.y; y++)
		for (int x = a.x; x <= b.x; x++) shatter({x, y}, {}, true);
	rebuild();
	for (auto* s : shots()) s->gone = s->hidden = true;
}

/// Refaz o que depende do terreno: chão, sombras e alcance das luzes.
void World::rebuild() {
	broken = false;
	video::drop(mask);
	make_mask();
	occluders.clear();
	make_occluders();
	for (auto& l : lamps) l.measured = false;
}

void World::slash(V2 p, V2 dir) {
	auto s = std::make_unique<Slash>();
	s->pos = p;
	s->vel = dir * 330;
	s->bump = 200;
	s->art.cell(video::tex("corte"), 4, 0);
	s->art.rot = dir.angle();
	s->art.glow = true;
	s->lights.push_back({{}, {0.55f, 0.65f, 1.5f}, 1.5f, 92, false, false});
	add(std::move(s));
}

void World::stardust(V2 p, int n, float spread, V2 drift) {
	static const char* TINT[] = {"ffffff", "8fe4ff", "9a7cff", "ff8ae6"};
	for (int i = 0; i < n; i++) {
		float life = rnd(0.4f, 1.1f);
		Col c = hex(TINT[rndi(0, 3)]).mul(1.5f);
		sparks.push_back({p + V2(rnd(-spread, spread), rnd(-spread, spread)), drift * rnd(0.4f, 1.4f) + V2(rnd(-16, 16), rnd(-16, 16)), life, life, rnd(0.4f, 1.2f), 0, c, c.fade(0), true});
	}
}

void World::wave(V2 p, float force) { wave_at = p; wave_force = force; wave_age = 0; }

bool World::try_interact() {
	if (!target) return false;
	story::interact(target);
	return true;
}

void World::boss_defeated(Boss* b) {
	V2 p = b->pos;
	boss = nullptr;
	for (auto* o : bosses(true)) if (o != b && !o->dying) boss = o;
	if (boss) return;                                    // era uma dupla: a luta continua
	if (b->id != "rei") {
		game.mark(b->id == "sol" || b->id == "lua" ? "solelua" : b->id);
		clear_fog(b->room);
		for (auto* f : foes()) if (!dynamic_cast<Boss*>(f) && b->room.grow(8).has(f->pos)) f->vanish();
		for (auto* s : shots()) s->gone = true;
		sfx::music(info->musica);
		wave(p + V2(0, -16), 1.6f);
		for (auto& [c, way] : info->saidas) if (!way.feito.empty() && game.did(way.feito)) open_way(c);
		story::boss_down(b->id, p);
		return;
	}
	game.quest = 2;
	game.gate_open = true;
	set_gate(false);
	for (auto* s : spots()) if (s->kind == "gate") s->gone = true;
	for (auto* f : foes()) f->vanish();
	for (auto* s : shots()) s->gone = true;
	sfx::music("music_cave");
	wave(p + V2(0, -16), 1.6f);
	drop("crystal", p);
	story::boss_down("rei", p);
}

// ---------- a cada quadro ----------

V2 World::hold(V2 at) const { return {std::clamp(at.x, video::W / 2, size.x * T - video::W / 2), std::clamp(at.y, video::H / 2, size.y * T - video::H / 2)}; }
void World::snap_camera() { cam = hold(player->pos + V2(0, -9)); }

void World::update(float dt) {
	target = nullptr;                                    // o alvo do quadro passado pode ter sumido
	float best = 26;
	if (!player->dead)
		for (auto* s : spots())
			if (s->active && s->pos.dist(player->pos) < best) { best = s->pos.dist(player->pos); target = s; }
	for (size_t i = 0; i < things.size(); i++) {
		Thing* t = things[i].get();
		if (t->gone) continue;
		auto* shot = dynamic_cast<Shot*>(t);
		bool enemy = admin.foe_speed != 1 && (dynamic_cast<Foe*>(t) || dynamic_cast<Zone*>(t) || (shot && !shot->friendly));
		int steps = enemy ? (int)std::ceil(admin.foe_speed) : 1;               // acelerado em passos curtos
		for (int k = 0; k < steps && !things[i]->gone; k++) things[i]->update(enemy ? dt * admin.foe_speed / steps : dt);
	}
	if (target && target->gone) target = nullptr;
	physics(dt);
	settle();
	std::erase_if(things, [](auto& t) { return t->gone; });
	for (auto& c : copies) { c.life -= dt; c.t.art.mod.a = c.alpha * std::max(0.0f, c.life / c.total); }
	std::erase_if(copies, [](auto& c) { return c.life <= 0; });
	for (auto& p : popups) p.age += dt;
	std::erase_if(popups, [](auto& p) { return p.age > 0.7f; });
	wave_age += dt;
	crash_wait -= dt;
	for (auto& k : chunks) {
		k.life -= dt;
		if (V2 next = k.pos + k.vel * dt; walkable(next) || !walkable(k.pos)) k.pos = next;
		else k.vel = k.vel * -0.4f;                      // bate na parede e volta
		k.rot += k.spin * dt;
		k.vz -= 260 * dt;
		if ((k.z += k.vz * dt) < 0) { k.z = 0; k.vz *= -0.35f; k.vel = k.vel * 0.55f; k.spin *= 0.5f; }
	}
	std::erase_if(chunks, [](auto& k) { return k.life <= 0; });
	if (broken) rebuild();

	V2 was = cam;
	snap_camera();
	cam = was + (cam - was) * (1 - std::exp(-8 * dt));

	for (auto& t : tall) {
		Thing& s = stills[t.still];
		bool hide = t.area.has(player->pos + V2(0, -6)) && player->pos.y < s.pos.y;
		s.art.mod.a = toward(s.art.mod.a, hide ? 0.35f : 1.0f, dt * 4);
	}
	if (leaving || player->dead) return;
	auto e = exits.find(pos_cell(player->pos));
	if (e != exits.end()) {
		leaving = true;
		const Exit& way = info->saidas.at(e->second);
		if (!way.marca.empty()) game.mark(way.marca);
		story::travel(way.map, way.at);
		return;
	}
	for (Boss* b : bosses()) {
		if (b->awake || b->dying || !b->room.has(player->pos)) continue;
		if (info->ato == 1) {
			if (player->pos.y > b->room.y + b->room.h - 20) continue;
			set_gate(true);
		}
		boss = b;
		boss_room = b->room;
		b->wake();
		story::boss_intro(b->id);
		break;                                           // o segundo da dupla acorda no próximo quadro
	}
}

void World::ambient(float dt) {
	time += dt;
	for (auto& t : things) t->idle(dt);
	for (auto& e : emitters) {
		if (e.follow) e.pos = cam;
		// só solta partículas perto da tela
		if (e.box.x < 50 && (std::fabs(e.pos.x - cam.x) > 230 || std::fabs(e.pos.y - cam.y) > 170)) continue;
		for (e.due += e.rate * dt; e.due >= 1; e.due -= 1) {
			V2 d = V2::dir(e.dir.angle() + rnd(-e.spread, e.spread));
			float life = e.life * rnd(0.8f, 1.1f);
			sparks.push_back({e.pos + V2(rnd(-e.box.x, e.box.x), rnd(-e.box.y, e.box.y)), d * rnd(e.vmin, e.vmax), life, life, rnd(e.smin, e.smax), 0, e.from, e.to, e.glow});
		}
	}
	for (auto& s : sparks) {
		s.life -= dt;
		s.vel.y += s.gravity * dt;
		s.pos += s.vel * dt;
	}
	std::erase_if(sparks, [](auto& s) { return s.life <= 0; });
}

// ---------- luz e sombra ----------

void World::measure(Light& l, V2 p) const {
	l.walls.assign(video::RAYS, 1e6f);
	for (const Rect& r : occluders) {
		V2 q{std::clamp(p.x, r.x, r.x + r.w), std::clamp(p.y, r.y, r.y + r.h)};
		if (q.dist(p) > l.reach || r.has(p)) continue;
		// só as direções que podem acertar o retângulo
		float mid = V2(r.x + r.w / 2 - p.x, r.y + r.h / 2 - p.y).angle(), lo = 0, hi = 0;
		for (V2 k : {V2(r.x, r.y), V2(r.x + r.w, r.y), V2(r.x, r.y + r.h), V2(r.x + r.w, r.y + r.h)}) {
			float d = std::remainder((k - p).angle() - mid, TAU);
			lo = std::min(lo, d);
			hi = std::max(hi, d);
		}
		int a = (int)std::floor((mid + lo) / TAU * video::RAYS), b = (int)std::ceil((mid + hi) / TAU * video::RAYS);
		for (int i = a; i <= b; i++) {
			V2 d = V2::dir((i + 0.5f) * TAU / video::RAYS);
			float ix = 1 / (std::fabs(d.x) < 1e-6f ? 1e-6f : d.x), iy = 1 / (std::fabs(d.y) < 1e-6f ? 1e-6f : d.y);
			float x0 = (r.x - p.x) * ix, x1 = (r.x + r.w - p.x) * ix, y0 = (r.y - p.y) * iy, y1 = (r.y + r.h - p.y) * iy;
			float in = std::max(std::min(x0, x1), std::min(y0, y1)), out = std::min(std::max(x0, x1), std::max(y0, y1));
			if (in > 0 && in <= out) {
				float& w = l.walls[((i % video::RAYS) + video::RAYS) % video::RAYS];
				w = std::min(w, in);
			}
		}
	}
}

V2 World::shadow_dir(V2 p) const {
	if (torches.empty()) return {0.72f, -0.42f};          // luz do céu
	V2 from = torches[0];
	for (V2 t : torches) if (t.dist(p) < from.dist(p)) from = t;
	V2 away = p - from;
	return away.norm() * std::clamp(away.len() / 70, 0.35f, 1.15f);
}

static V2 snap(V2 p) {
	float k = (float)std::max(1, video::zoom());
	return {std::round(p.x * k) / k, std::round(p.y * k) / k};
}

void World::draw_sprite(Batch& b, const Thing& t, bool reflect) {
	Sprite s = t.art;
	if (!s.tex || t.hidden || s.mod.a <= 0) return;
	V2 o = snap(t.pos + s.at);
	if (t.wade > 0) {                                    // dentro do brejo: some da canela para baixo
		float cut = std::round(t.wade * 2);
		s.src.h = std::min(s.src.h, s.foot.y - cut);
		s.foot.y -= cut;
	}
	float c = std::cos(s.rot), n = std::sin(s.rot);
	Vertex q[4];
	for (int i = 0; i < 4; i++) {
		bool right = i % 2, low = i / 2;
		V2 l = V2((right ? s.src.w : 0) - s.foot.x, (low ? s.src.h : 0) - s.foot.y) * s.scale;
		l = {l.x * (1 + s.fat) - l.y * s.tilt, l.y * (1 - s.fat)};
		q[i].pos = o + V2(l.x * c - l.y * n, l.x * n + l.y * c);
		if (reflect) q[i].pos.y = 2 * snap(t.pos).y - q[i].pos.y;
		q[i].uv = {(s.src.x + (right != s.flip ? s.src.w : 0)) / s.tex->w, (s.src.y + (low ? s.src.h : 0)) / s.tex->h};
		q[i].color = s.mod;
		q[i].fx[0] = s.sky ? 3.0f : s.glow ? 2.0f : 1.0f;
		q[i].fx[1] = s.sway;
		q[i].fx[2] = t.pos.x * 0.03f + t.pos.y * 0.011f;
		q[i].fx[3] = low ? 0.0f : 1.0f;
	}
	b.quad(s.tex, q);
}

/// A silhueta de quem está de pé, deitada no chão para longe da luz.
void World::draw_shadow(const Thing& t, V2 dir) {
	const Sprite& s = t.art;
	if (t.shade <= 0 || !s.tex || t.hidden) return;
	V2 foot = snap(t.pos);
	dir = dir * t.shade_long;
	if (std::fabs(dir.y) < 0.22f) dir.y = dir.y <= 0 ? -0.22f : 0.22f;
	V2 o = foot + dir * (-s.at.y * 0.6f);
	Vertex q[4];
	for (int i = 0; i < 4; i++) {
		bool right = i % 2, low = i / 2;
		V2 l{(right ? s.src.w : 0) - s.foot.x, (low ? s.src.h : 0) - s.foot.y};
		q[i].pos = o + V2(l.x * s.scale, 0) - dir * (l.y * s.scale);
		q[i].uv = {(s.src.x + (right != s.flip ? s.src.w : 0)) / s.tex->w, (s.src.y + (low ? s.src.h : 0)) / s.tex->h};
		q[i].color = {0, 0, 0, s.mod.a};
		q[i].fx[1] = s.sway;
		q[i].fx[2] = t.pos.x * 0.03f + t.pos.y * 0.011f;
		q[i].fx[3] = low ? 0.0f : 1.0f;
	}
	video::shadows.quad(s.tex, q);
	float w = t.shade, h = t.shade * 32 / 72;
	video::shadows.image(video::blob(), {0, 0, 32, 32}, {foot.x - w / 2, foot.y - h / 2, w, h}, {0, 0, 0, s.mod.a});
}

/// Campo de visão (comando "visao"): cinza tranquilo, amarelo desconfiado, vermelho atrás de você.
void World::draw_sight(V2 cam) {
	auto dot = [&](V2 p, Col c) { video::ui.rect({std::floor((p.x - cam.x) * 2) / 2, std::floor((p.y - cam.y) * 2) / 2, 1, 1}, c); };
	for (Foe* f : foes()) {
		auto* e = dynamic_cast<Enemy*>(f);
		if (!e || e->pos.dist(this->cam) > 320) continue;
		Col c = e->hunting ? Col{1, 0.3f, 0.25f, 0.5f} : e->search > 0 || e->notice > 0.05f ? Col{1, 0.85f, 0.3f, 0.5f} : Col{0.75f, 0.8f, 0.85f, 0.32f};
		float half = e->hunting ? PI : std::acos(Enemy::CONE), at = e->look.angle(), r = e->sight();
		int n = (int)(half * 26);
		V2 eye = e->pos + V2(0, -3), last;
		for (int i = -n; i <= n; i++) {
			V2 d = V2::dir(at + half * i / n);
			float l = 0;
			while (l < r && !blocks_shot(e->pos + V2(0, -3) + d * (l + 4))) {
				l += 4;
				if (i == -n || i == n) dot(eye + d * l, c);
			}
			V2 end = eye + d * l;
			if (i > -n) {                                    // uma fatia do leque
				Vertex v[4];
				V2 p[4] = {eye - cam, last - cam, end - cam, end - cam};
				for (int k = 0; k < 4; k++) { v[k].pos = p[k]; v[k].color = c.fade(k ? 0.22f : 0.6f); }
				video::ui.quad(video::white(), v);
			}
			last = end;
			dot(end, c.fade(1.8f));
		}
	}
}

/// Áreas de acerto (comando "hitbox"): azul o herói, amarelo quem apanha, vermelho o que fere, verde o seu golpe.
void World::draw_boxes(V2 cam) {
	auto dot = [&](V2 p, Col c) { video::ui.rect({std::floor((p.x - cam.x) * 2) / 2, std::floor((p.y - cam.y) * 2) / 2, 0.5f, 0.5f}, c); };
	auto line = [&](V2 a, V2 b, Col c) { int n = std::max(1, (int)(a.dist(b) * 2)); for (int i = 0; i <= n; i++) dot(a + (b - a) * ((float)i / n), c); };
	auto arc = [&](V2 o, float r, float from, float turn, Col c) { int n = std::max(8, (int)(r * std::fabs(turn) * 2)); for (int i = 0; i <= n; i++) dot(o + V2::dir(from + turn * i / n) * r, c); };
	auto ring = [&](V2 o, float r, Col c) { arc(o, r, 0, TAU, c); };
	const Col BLUE = hex("5ac8ff"), GOLD = hex("ffe04a"), RED = hex("ff4040"), GREEN = hex("6cff6c"), PALE = {0.42f, 1, 0.42f, 0.35f}, WARN = hex("ff9a3a");
	Player* pl = player;
	for (auto& t : things) {
		if (t->gone || t->hidden) continue;
		if (auto* z = dynamic_cast<Zone*>(t.get())) {
			Col c = z->damage <= 0 || z->struck ? Col{1, 0.6f, 0.2f, 0.35f} : z->age < z->warn ? WARN : RED;
			if (z->struck && z->age - z->warn < z->live && z->damage > 0) c = RED;
			if (z->shape == Zone::CIRCLE) ring(z->pos, z->r, c);
			else if (z->shape == Zone::RING) { ring(z->pos, std::max(1.0f, z->r - 5), c); ring(z->pos, z->r + 5, c); }
			else if (z->shape == Zone::LINE) {
				V2 s = z->dir.side() * (z->wide / 2), e = z->dir * z->r;
				line(z->pos + s, z->pos + s + e, c); line(z->pos - s, z->pos - s + e, c); line(z->pos + s, z->pos - s, c); line(z->pos + s + e, z->pos - s + e, c);
			} else {
				float at = z->dir.angle();
				arc(z->pos, z->r, at - z->wide, z->wide * 2, c);
				line(z->pos, z->pos + V2::dir(at - z->wide) * z->r, c); line(z->pos, z->pos + V2::dir(at + z->wide) * z->r, c);
			}
		} else if (auto* s = dynamic_cast<Shot*>(t.get())) ring(s->pos, s->friendly ? 5.0f : 4.0f, s->friendly ? GREEN : RED);
		else if (Foe* f = t->foe()) {
			ring(f->center(), f->size(), GOLD);
			if (auto* e = dynamic_cast<Enemy*>(f); e && (e->state == "wind" || e->state == "hit")) {
				auto st = e->data->style;
				if (st == Enemy::MELEE || st == Enemy::BLINK || st == Enemy::WOLF || st == Enemy::LEAPER) {
					float r = st == Enemy::WOLF ? 13.0f : e->data->reach, w = std::acos(0.35f), at = e->aim.angle();
					Col c = e->state == "hit" ? RED : WARN;
					arc(e->center(), r, at - w, w * 2, c);
					line(e->center(), e->center() + V2::dir(at - w) * r, c); line(e->center(), e->center() + V2::dir(at + w) * r, c);
				}
			}
		}
	}
	ring(pl->center(), 4 * admin.body, pl->safe > 0 || pl->dash > 0 ? Col{0.35f, 0.78f, 1, 0.4f} : BLUE);
	ring(pl->pos + V2(0, -2), 1.5f * admin.body, BLUE);
	float w = std::min(admin.arc / 2, 180.0f) * PI / 180, at = pl->facing.angle(), r = pl->reach();
	Col c = pl->cutting() ? GREEN : PALE;
	arc(pl->center(), r, at - w, w * 2, c);
	if (admin.arc < 359) { line(pl->center(), pl->center() + V2::dir(at - w) * r, c); line(pl->center(), pl->center() + V2::dir(at + w) * r, c); }
}

void World::draw() {
	using namespace video;
	shadows.clear();
	mirror.clear();
	walls.clear();
	video::world.clear();
	scene.lights.clear();
	V2 shake{rnd(-player->shake, player->shake), rnd(-player->shake, player->shake)};
	V2 c = snap(cam + shake + kick) - V2(W / 2, H / 2);
	Rect view{c.x, c.y, W, H};
	scene.cam = c;
	scene.cells = size;
	scene.mask = mask;
	scene.base = video::tex(floor_);
	scene.path = video::tex(path_);
	scene.arena = video::tex(arena_);
	const Liquid& q = info->liquido;
	scene.liquid[0] = q.fundo; scene.liquid[1] = q.meio; scene.liquid[2] = q.claro; scene.liquid[3] = q.espuma;
	scene.liquid_kind = (float)q.tipo;
	scene.ambient = info->luz.mul(1 - 0.72f * gloom);
	scene.fog = info->fog;
	scene.tone_low = info->tone_low;
	scene.tone_high = info->tone_high;
	scene.hurt = std::clamp(player->flinch / 0.22f, 0.0f, 1.0f);
	scene.danger = !player->hidden && game.hp * 4 <= game.max_hp() ? 1.0f : 0.0f;
	scene.rift_at = scar_at;
	scene.rift_r = 120;
	scene.rift_k = scar;
	scene.wave_at = wave_at;
	scene.wave_r = wave_age * 210;
	scene.wave_k = wave_age < 0.9f ? wave_force * (1 - wave_age / 0.9f) : 0;
	scene.rays = info->raios;
	static const std::map<std::string, Col> FLOOR = {{"caverna", {0.42f, 0, 0, 0}}, {"santuario", {0.26f, 0, 0, 0}}, {"brejo", {0.50f, 0, 0, 0}}, {"catacumba", {0.36f, 0, 0, 0}}, {"mosteiro", {0.24f, 0.10f, 0, 0}},
		{"forja", {0, 0.05f, 1, 0}}, {"cidadela", {0.15f, 0.22f, 0, 0}}, {"observatorio", {0, 0.34f, 0, 0}}, {"vazio", {0, 0.30f, 0, 0}}};
	auto wet = FLOOR.find(info->id);
	Col gloss = wet == FLOOR.end() ? Col{0, 0, 0, 0} : wet->second;
	scene.wet = gloss.r;
	scene.polish = gloss.g;
	scene.heat = gloss.b;
	scene.ready = true;

	Tex* tiles = video::tex(tiles_);
	V2i a = pos_cell({c.x, c.y}), b = pos_cell({c.x + W, c.y + H});
	for (int y = a.y; y <= b.y; y++)
		for (int x = a.x; x <= b.x; x++) {
			int i = portal({x, y}).kind >= 0 ? 16 : wall_tile({x, y});
			if (i >= 0) walls.image(tiles, {(i % 16) * 32.0f, (i / 16) * 32.0f, 32, 32}, {x * T, y * T, T, T});
			else if (int m = floor_mark({x, y}); m >= 0) {
				int h = hash_at({x, y});
				walls.image(video::tex("marcas"), {m * 48.0f, 0, 48, 48}, {x * T - 4 + h % 5 - 2, y * T - 4 + h % 3 - 1, 24, 24}, {1, 1, 1, m == 6 || m == 11 ? 0.55f : 0.85f}, h % 2 == 0);
			}
		}

	std::vector<V2i> caps;
	for (int y = a.y; y <= b.y + 1; y++)
		for (int x = a.x; x <= b.x; x++) if (has_cap({x, y}) || is_front({x, y})) caps.push_back({x, y});
	size_t capped = 0;
	auto caps_before = [&](float y) { while (capped < caps.size() && caps[capped].y * T + 0.5f < y) draw_cap(caps[capped++], tiles); };

	std::vector<const Thing*> list;
	auto near_view = [&](const Thing& t) {                  // folga para copas, sombras e reflexos
		return view.grow(90).has(t.pos);
	};
	for (auto& t : stills) if (near_view(t)) { list.push_back(&t); draw_shadow(t, {0.72f, -0.42f}); }
	for (auto& t : things)
		if (near_view(*t) || dynamic_cast<Zone*>(t.get())) { list.push_back(t.get()); draw_shadow(*t, shadow_dir(t->pos)); }
	for (auto& g : copies) list.push_back(&g.t);
	std::stable_sort(list.begin(), list.end(), [](auto* p, auto* q) { return p->pos.y + p->bump < q->pos.y + q->bump; });
	for (auto* t : list) {
		caps_before(t->pos.y + t->bump);
		if (auto* z = dynamic_cast<const Zone*>(t)) {        // o contorno, e o miolo que enche
			Thing e;
			e.pos = z->pos;
			static_cast<Sprite&>(e.art) = z->edge;
			draw_sprite(video::world, e, false);
		}
		draw_sprite(video::world, *t, false);
		if (!t->art.sky && (!t->art.glow || t->kind == "crystal")) draw_sprite(mirror, *t, true);
	}
	caps_before(1e9f);
	draw_fog(view);
	for (auto& p : chunks) {
		if (!view.grow(20).has(p.pos)) continue;
		V2 o = snap(p.pos - V2(0, p.z));
		float co = std::cos(p.rot), si = std::sin(p.rot);
		Vertex q[4];
		for (int i = 0; i < 4; i++) {
			bool right = i % 2, low = i / 2;
			V2 l{(right ? 0.25f : -0.25f) * p.src.w, (low ? 0.25f : -0.25f) * p.src.h};
			q[i].pos = o + V2(l.x * co - l.y * si, l.x * si + l.y * co);
			q[i].uv = {(p.src.x + (right != p.flip ? p.src.w : 0)) / p.tex->w, (p.src.y + (low ? p.src.h : 0)) / p.tex->h};
			q[i].color = p.color.fade(std::min(1.0f, p.life * 2.5f));
			q[i].fx[0] = 1;
		}
		video::world.quad(p.tex, q);
	}
	for (auto& s : sparks) {
		if (!view.grow(6).has(s.pos)) continue;
		float k = 1 - s.life / s.total;
		Col col = Col::mix(s.from, s.to, k);
		if (s.gravity > 0) col.a *= std::min(1.0f, s.life / s.total * 3);
		float z = std::max(0.5f, std::round(s.size * 2) / 2);
		V2 p{std::floor((s.pos.x - z / 2) * 2) / 2, std::floor((s.pos.y - z / 2) * 2) / 2};
		Vertex q[4];
		for (int i = 0; i < 4; i++) {
			q[i].pos = p + V2(i % 2 ? z : 0, i / 2 ? z : 0);
			q[i].color = col;
			q[i].fx[0] = s.glow ? 2.0f : 1.0f;
		}
		video::world.quad(white(), q);
	}

	auto shine = [&](Light& l, V2 p, bool still) {
		if (!Rect{view.x - l.reach, view.y - l.reach, W + l.reach * 2, H + l.reach * 2}.has(p)) return;
		float e = l.energy;
		if (l.flicker) e *= 0.95f + std::sin(time * 11 + l.phase) * 0.05f + std::sin(time * 23 + l.phase * 3) * 0.04f;
		if (l.cast && (!still || !l.measured)) { measure(l, p); l.measured = true; }
		scene.lights.push_back({p, l.color.mul(e), l.reach, l.cast ? &l.walls : nullptr});
	};
	for (auto& l : lamps) shine(l, l.at, true);
	for (auto& t : things) if (!t->hidden) for (auto& l : t->lights) shine(l, t->pos + l.at, false);

	if (cena::on) return;                                  // a cutscene tem as próprias legendas
	if (admin.sight) draw_sight(c);
	if (admin.boxes) draw_boxes(c);
	for (Foe* f : foes()) {                                // "!" viu você; "?" desconfiou ou está procurando
		auto* e = dynamic_cast<Enemy*>(f);
		if (!e || e->hunting || !(e->search > 0 || e->notice > 0.3f) || !view.has(e->pos)) continue;
		V2 p = e->center() + V2(-2, -26 + std::sin(time * 6)) - c;
		font::draw(ui, std::round(p.x), std::round(p.y), "?", hex("ffe27a"));
	}
	for (auto& p : popups) {
		float k = std::min(1.0f, p.age / 0.5f);
		float y = p.pos.y - 12 * k * (2 - k);
		font::draw(ui, std::round(p.pos.x + p.side * p.age - c.x), std::round(y - c.y), p.text, p.color.fade(p.age < 0.5f ? 1 : std::max(0.0f, 1 - (p.age - 0.5f) / 0.2f)));
	}
	if (target && !player->hidden && story::free()) {
		float up = target->up;
		V2 p = target->pos + V2(-7, -up + std::sin(time * 4)) - c;
		font::draw(ui, std::round(p.x), std::round(p.y), "[E]", hex("ffe27a"));
	}
}
