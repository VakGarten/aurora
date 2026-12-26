#include "roteiro.h"
#include "cena.h"
#include "console.h"
#include "entrada.h"
#include "historia.h"
#include "hud.h"
#include "jogo.h"
#include "som.h"
#include <filesystem>
#include <chrono>
#include <fstream>
#include <sstream>

namespace script {
static std::vector<std::string> lines;
static size_t at = 0;
static bool on = false;
static float wait = 0, limit = 0;
static int fails = 0, hold = -1, frame = 0;
static double began = 0;
static double millis() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static bool fight = false, talk = false;
static std::string duel;                          // feito que a luta em teste deve registrar
static float duel_time = 0;
static std::string until;
static std::wstring folder, shot;
static std::ofstream report;
static const char* ACTS[] = {"cima", "baixo", "esquerda", "direita", "ataque", "magia", "esquiva", "usar", "pocao", "mochila", "pausa"};

static float value(const std::string& n) {
	World* w = story::world.get();
	if (n == "vida") return (float)game.hp;
	if (n == "vidamax") return (float)game.max_hp();
	if (n == "magia") return game.mp;
	if (n == "ouro") return (float)game.gold;
	if (n == "nivel") return (float)game.level;
	if (n == "duelo") return game.did(duel) || game.deaths > 0;
	if (n == "missao") return (float)game.quest;
	if (n == "almas") return (float)game.souls;
	if (n == "perdidas") return (float)game.lost;
	if (n == "quedas") return (float)game.deaths;
	if (n == "golpe") return w->player->swing;
	if (n == "esquiva") return w->player->dash;
	if (n == "alcance") return w->player->reach();
	if (n == "folego") return game.stamina;
	if (n == "goles") return (float)game.sips;
	if (n == "veneno") return game.poison;
	if (n == "fogueiras") return (float)game.fires.size();
	if (n == "jornada") return (float)game.cycle;
	if (n == "atual") {                                       // quantos chefes estão de pé e acordados
		int k = 0;
		for (Boss* b : w->bosses(true)) k += !b->dying;
		return (float)k;
	}
	if (n == "guarda") return w->boss && w->boss->stun > 0 ? 1.0f : 0.0f;
	if (n.rfind("fez:", 0) == 0) return game.did(n.substr(4));
	if (n.rfind("em:", 0) == 0) return w->info->id == n.substr(3);
	if (n == "ataque") return (float)game.attack_power();
	if (n == "defesa") return (float)game.bonus(&Item::def);
	if (n == "x") return w->player->pos.x / T;
	if (n == "y") return w->player->pos.y / T;
	if (n == "tela") return (float)hud.mode;
	if (n == "opcoes") return (float)hud.options.size();
	if (n == "livre") return story::free();
	if (n == "morto") return w->player->dead;
	if (n == "portao") return game.gate_open;
	if (n == "inimigos") return (float)w->foes().size();
	if (n == "chefe") { int s = 0; for (Boss* b : w->bosses()) if (!b->dying) s += b->hp; return (float)s; }
	if (n == "mapa") return w->info->id == "vila" ? 0.0f : w->info->id == "floresta" ? 1.0f : 2.0f;
	if (n == "baus") return (float)game.opened.size();
	if (n == "loja") return hud.bag.shop;
	if (n == "lista") return (float)hud.bag.list.size();
	if (n == "vestido") return (float)game.equip.size();
	if (n == "salvo") return game.has_save();
	if (n == "vendo" || n == "cacando") { int s = 0; for (Foe* f : w->foes()) if (auto* e = dynamic_cast<Enemy*>(f)) s += n == "vendo" ? e->visible : e->hunting; return (float)s; }
	if (n == "cena") return cena::now();
	if (n == "atraso") return sfx::cue_time() < 0 ? 99.0f : std::fabs(sfx::cue_time() - cena::now());      // som e imagem da cutscene
	if (n == "agua") return w->is_water(w->player->pos);
	if (n == "muro") return !w->walkable(w->player->center() + w->player->facing * 16);
	return (float)game.count(n);
}
static bool check(const std::string& s) {
	std::istringstream in(s);
	std::string n, op;
	float v;
	in >> n >> op >> v;
	float a = value(n);
	return op == "=" ? std::fabs(a - v) < 0.01f : op == ">" ? a > v : op == "<" ? a < v : op == ">=" ? a >= v : op == "<=" ? a <= v : a != v;
}

bool load(const std::wstring& file, const std::wstring& out) {
	std::istringstream in(read_file(file));
	std::string l;
	while (std::getline(in, l)) {
		if (!l.empty() && l.back() == '\r') l.pop_back();
		if (!l.empty() && l[0] != '#') lines.push_back(l);
	}
	folder = out + BARRA;
	report.open(std::filesystem::path(folder + L"resultado.txt"));
	on = !lines.empty();
	return on;
}
bool running() { return on; }
int failures() { return fails; }

/// Luta sozinho: persegue, bate, sai das marcas no chão, rola na hora certa e bebe quando precisa.
static void brain() {
	World* w = story::world.get();
	for (Act a : {UP, DOWN, LEFT, RIGHT}) input::force(a, false);
	if (!story::free()) { if (frame % 12 == 0) input::tap(INTERACT); return; }
	Player* p = w->player;
	Foe* best = nullptr;
	bool boss_on = !w->bosses(true).empty();
	for (Foe* f : w->foes()) {
		if (boss_on && !w->boss_room.has(f->pos)) continue;
		float d = f->pos.dist(p->pos);
		if (!best || d < best->pos.dist(p->pos)) best = f;
	}
	auto go = [&](V2 d) {
		if (d.x * d.x > d.len() * d.len() * 0.15f) input::force(d.x > 0 ? RIGHT : LEFT, true);
		if (d.y * d.y > d.len() * d.len() * 0.15f) input::force(d.y > 0 ? DOWN : UP, true);
	};
	if (!boss_on && (until == "duelo = 1" || until == "atual > 0"))                    // do lado de fora: atravessa a névoa
		for (Spot* s : w->spots())
			if (s->kind == "nevoa" && !s->gone && s->pos.dist(p->pos) < 70) {
				if (frame % 15 == 0) input::tap(INTERACT);
				return go(s->pos - p->pos);
			}
	bool soon = w->in_danger(p->pos, 0.45f), now = w->in_danger(p->pos, 0.13f);
	if (soon) {
		V2 out;
		float score = -1;
		for (int i = 0; i < 16; i++) {                      // o lado mais perto que fica livre
			V2 d = V2::dir(TAU * i / 16);
			for (float r : {14.0f, 26.0f, 40.0f, 54.0f}) {
				V2 q = p->pos + d * r;
				if (!w->walkable(q) || w->in_danger(q, 0.5f)) continue;
				float s = 100 - r - (best ? std::max(0.0f, 34 - q.dist(best->pos)) : 0);
				if (s > score) { score = s; out = d; }
				break;
			}
		}
		if (out.zero() && best) out = (p->pos - best->pos).norm().side();
		go(out);
		if (now && p->dash_wait <= 0) input::tap(DASH);
		return;
	}
	if (game.hp * 100 < game.max_hp() * 52 && frame % 20 == 0 && (game.sips > 0 || game.count("pocao"))) input::tap(POTION);
	if (!best) return;
	V2 d = best->center() - p->center();
	bool near_ = d.len() < best->radius + 17;
	if (!near_) go(d);
	else if (frame % 3 == 0 && game.stamina > 28) {
		p->facing = std::fabs(d.x) > std::fabs(d.y) ? V2(sgn(d.x), 0) : V2(0, sgn(d.y));
		input::tap(ATTACK);
	}
	if (!near_ && d.len() < 120 && frame % 50 == 0 && game.mp >= 3) input::tap(MAGIC);
}

void step() {
	if (!on) return;
	frame++;
	if (began == 0) began = millis();
	const float dt = story::real_dt > 0 ? story::real_dt : 1 / 60.0f;
	if (talk) {                                   // passa todas as falas
		if (hud.mode == Hud::NONE || hud.mode == Hud::MENU || hud.mode == Hud::BAG || (hud.mode == Hud::PAGE && !hud.options.empty())) talk = false;
		else { if (frame % 12 == 0) input::tap(INTERACT); return; }
	}
	if (fight) { brain(); duel_time += dt; }
	if (!until.empty()) {
		if (check(until)) { if (until == "duelo = 1") report << "duelo  " << duel << (game.did(duel) ? "  VENCEU" : "  PERDEU") << " em " << (int)duel_time << " s, vida " << game.hp << "/" << game.max_hp() << ", goles " << game.sips << ", falta ao chefe " << value("chefe") << "\n"; report << "ok     ate " << until << "\n"; until.clear(); }
		else if ((limit -= dt) <= 0) { fails++; report << "FALHA  ate " << until << "  (" << value(until.substr(0, until.find(' '))) << ")\n"; until.clear(); }
		else return;
		fight = false;
		for (Act a : {UP, DOWN, LEFT, RIGHT}) input::force(a, false);
	}
	if (wait > 0) {
		wait -= dt;
		if (wait > 0) return;
		if (hold >= 0) input::force((Act)hold, false);
		hold = -1;
		fight = false;
	}
	if (at >= lines.size()) {
		on = false;
		story::quit = true;
		report << "tempo  " << float(millis() - began) / frame << " ms por quadro, " << frame << " quadros\n";
		std::string why;
		if (int n = video::errors(why)) { fails++; report << "FALHA  placa de video: " << n << " erros, " << why << "\n"; }
		report << "placa  " << video::card() << "\n";
		report << (fails ? "FALHAS: " : "TUDO CERTO, falhas: ") << fails << "\n";
		return;
	}
	std::istringstream in(lines[at++]);
	std::string cmd, rest;
	in >> cmd;
	std::getline(in >> std::ws, rest);
	std::istringstream a(rest);
	auto act = [&](const std::string& n) { for (int i = 0; i < ACT_COUNT; i++) if (n == ACTS[i]) return i; report << "FALHA  acao " << n << "\n"; fails++; return 0; };
	if (cmd == "espera") a >> wait;
	else if (cmd == "toca") { input::tap((Act)act(rest)); wait = 0.05f; }
	else if (cmd == "segura") { std::string n; a >> n >> wait; hold = act(n); input::force((Act)hold, true); }
	else if (cmd == "clica") { V2 p; a >> p.x >> p.y; input::click_at(p); wait = 0.05f; }
	else if (cmd == "aperta") { int vk = std::strtol(rest.c_str(), nullptr, 16); input::key(vk, true); input::key(vk, false); wait = 0.05f; }
	else if (cmd == "digita") { for (wchar_t c : wide(rest)) input::character(c == '|' ? L'\r' : c == '^' ? L'\t' : c); wait = 0.05f; }
	else if (cmd == "cmd") { report << "cmd    " << rest << " -> " << console::run(rest) << "\n"; wait = 0.05f; }
	else if (cmd == "foto") shot = folder + wide(rest) + L".png";
	else if (cmd == "fala") talk = true;
	else if (cmd == "poe") {                                 // poe <bicho> <coluna> <linha> <esquerda|direita|cima|baixo>
		std::string kind, side; V2 p;
		a >> kind >> p.x >> p.y >> side;
		Enemy* e = story::world->add_enemy(kind, p * (float)T + V2(T / 2, T / 2));
		e->look = side == "esquerda" ? V2(-1, 0) : side == "direita" ? V2(1, 0) : side == "cima" ? V2(0, -1) : V2(0, 1);
	}
	else if (cmd == "luta") { a >> wait; fight = true; }
	else if (cmd == "lutaate") { a >> limit; std::getline(a >> std::ws, until); fight = true; }
	else if (cmd == "duelo") { a >> duel >> limit; until = "duelo = 1"; fight = true; duel_time = 0; }
	else if (cmd == "vestir") { if (!game.count(rest)) game.give(rest); game.wear(rest); }
	else if (cmd == "forja") { std::string n; int k = 0; a >> n >> k; game.forge[n] = k; }
	else if (cmd == "semente") { int n = 7; a >> n; dice().seed(n); }
	else if (cmd == "ate") { a >> limit; std::getline(a >> std::ws, until); }
	else if (cmd == "pacote") {                              // compara os arquivos embutidos com os da pasta
		int n = 0, bad = packed() ? 0 : 1;
		for (const char* d : {"art", "audio", "shaders"})
			for (auto& f : std::filesystem::directory_iterator(std::filesystem::path(wide(rest)) / d)) {
				n++;
				if (read_asset(std::string(d) + "/" + narrow(f.path().filename().wstring())) != read_file(f.path().wstring())) { bad++; report << "FALHA  diferente: " << narrow(f.path().filename().wstring()) << "\n"; }
			}
		fails += bad;
		report << (bad ? "FALHA  " : "ok     ") << "pacote: " << n << " arquivos, " << bad << " diferentes\n";
	}
	else if (cmd == "confere") {
		bool ok = check(rest);
		if (!ok) fails++;
		report << (ok ? "ok     " : "FALHA  ") << rest << "  (" << value(rest.substr(0, rest.find(' '))) << ")\n";
	} else { report << "FALHA  linha desconhecida: " << cmd << "\n"; fails++; }
	report.flush();
}

void after() {
	if (shot.empty()) return;
	if (!video::photo(shot)) { fails++; report << "FALHA  foto\n"; }
	shot.clear();
}
}  // namespace script
