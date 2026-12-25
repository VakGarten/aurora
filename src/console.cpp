// Para criar um comando, acrescente uma linha na tabela COMMANDS, no fim deste arquivo.
#include "console.h"
#include <filesystem>
#include <fstream>
#include "entrada.h"
#include "historia.h"
#include "hud.h"
#include "jogo.h"
#include "som.h"
#include "teclas.h"
#include <sstream>

namespace console {
bool open = false;
using Args = std::vector<std::string>;
struct Command {
	std::string name, args, help;
	std::function<std::string(const Args&)> run;
	std::function<std::vector<std::string>()> options;       // para completar com Tab
};
static const std::vector<Command>& commands();

struct LogLine { std::string text; Col color; };
static std::vector<LogLine> output;
static std::vector<std::string> history;
static std::string line;
static int back = 0, scroll = 0;
static float blink = 0, rise = 0;

// ---------- texto ----------

/// Tira acentos, espaços, traços e maiúsculas, para "Poção-Rubra" e "pocao rubra" serem iguais.
static std::string plain(const std::string& s) {
	std::string r;
	for (wchar_t c : wide(s)) {
		static const std::wstring from = L"áàâãäéèêíìîóòôõöúùûüçÁÀÂÃÄÉÈÊÍÌÎÓÒÔÕÖÚÙÛÜÇ", to = L"aaaaaeeeiiiooooouuuucaaaaaeeeiiiooooouuuuc";
		size_t i = from.find(c);
		if (i != std::wstring::npos) c = to[i];
		if (c < 128 && isalnum((int)c)) r += (char)tolower((int)c);
		else if (c == '.' || c == ',' || c == '+') r += (char)c;
	}
	return r;
}
static bool number(const std::string& s, float& n) {
	std::string t = s;
	std::replace(t.begin(), t.end(), ',', '.');
	char* e = nullptr;
	float v = std::strtof(t.c_str(), &e);
	if (e == t.c_str() || *e || !std::isfinite(v)) return false;
	n = std::clamp(v, -1e6f, 1e6f);
	return true;
}
static float arg(const Args& a, size_t i, float other) {
	float n = other;
	if (i < a.size()) number(a[i], n);
	return n;
}
/// Acha a opção igual, ou a primeira que começa com o texto, ou que o contém.
static int match(const std::vector<std::string>& list, const std::string& what) {
	std::string w = plain(what);
	if (w.empty()) return -1;
	for (int pass = 0; pass < 3; pass++)
		for (size_t i = 0; i < list.size(); i++) {
			std::string p = plain(list[i]);
			if (pass == 0 ? p == w : pass == 1 ? p.compare(0, w.size(), w) == 0 : w.size() > 2 && p.find(w) != std::string::npos) return (int)i;
		}
	return -1;
}
static std::string pretty(std::string id) { std::replace(id.begin(), id.end(), '_', '-'); return id; }

static std::vector<std::string> item_ids() {
	std::vector<std::string> r = {"tudo"};
	for (auto& i : items()) r.push_back(pretty(i.id));
	return r;
}
static const Item* which_item(const std::string& what) {
	std::vector<std::string> ids, names;
	for (auto& i : items()) { ids.push_back(i.id); names.push_back(i.nome); }
	std::string w = plain(what);
	if (w == "vida" || w == "pocoes") return find_item("pocao");
	if (w == "magia" || w == "eteres") return find_item("eter");
	int i = match(ids, what);
	if (i < 0) i = match(names, what);
	return i < 0 ? nullptr : &items()[i];
}
/// "dar espada de aco 2" -> item e quantidade.
static const Item* item_and_count(const Args& a, int& n) {
	std::string name;
	float v = 1;
	size_t end = a.size();
	if (end > 1 && number(a.back(), v)) end--;
	for (size_t i = 0; i < end; i++) name += a[i] + " ";
	n = std::clamp((int)v, 1, 999);
	return which_item(name);
}
static std::string flip(bool& b, const Args& a, const char* what) {
	std::string w = a.empty() ? "" : plain(a[0]);
	b = w == "on" || w == "sim" || w == "1" || w == "liga" ? true : w == "off" || w == "nao" || w == "0" || w == "desliga" ? false : !b;
	return std::string(what) + (b ? ": ligado" : ": desligado");
}
static void go(const std::string& map, const std::string& at) {
	open = false;
	story::travel(map, at);
}

// ---------- comandos ----------

static std::string cmd_help(const Args& a) {
	if (!a.empty()) {
		std::vector<std::string> names;
		for (auto& c : commands()) names.push_back(c.name);
		int i = match(names, a[0]);
		if (i < 0) return "!Não conheço esse comando";
		auto& c = commands()[i];
		std::string r = c.name + " " + c.args + "\n" + c.help;
		if (auto list = c.options ? c.options() : std::vector<std::string>{}; !list.empty()) {
			r += "\nOpções:";
			for (auto& o : list) r += " " + o;
		}
		return r;
	}
	std::string r = "Comandos (escreva: ajuda nome):\n";
	for (auto& c : commands()) r += c.name + (c.name == "limpar" ? "." : ", ");
	return r + "\nAtalhos fora do console: F2 +5 poções, F3 cura, F4 modo deus.";
}

static std::string cmd_give(const Args& a) {
	if (a.empty()) return "!Escreva o item. Exemplo: dar pocao 5";
	if (plain(a[0]) == "tudo") {
		for (auto& i : items()) if (i.tipo != "chave" && !i.segredo && game.count(i.id) == 0) game.give(i.id);
		return "Todos os equipamentos estão na mochila";
	}
	int n;
	const Item* i = item_and_count(a, n);
	if (!i) return "!Não achei esse item. Escreva: itens";
	game.give(i->id, n);
	return format("+%d %s (agora %d)", n, i->nome.c_str(), game.count(i->id));
}

/// A espada que só existe aqui.
static std::string cmd_cosmic(const Args&) {
	if (!game.count("quebra_mundos")) game.give("quebra_mundos");
	game.wear("quebra_mundos");
	open = false;
	sfx::play("cosmo_corte", 0, -6);
	hud.toast("Quebra-Mundos! Aperte J");
	return "A Quebra-Mundos está nas suas mãos.\nJ corta e quebra o que estiver na frente. O primeiro golpe, ou K, parte o próprio mundo.";
}

static std::string cmd_take(const Args& a) {
	int n;
	const Item* i = a.empty() ? nullptr : item_and_count(a, n);
	if (!i) return "!Escreva o item. Exemplo: tirar pocao 2";
	if (i->id == game.weapon() && game.count(i->id) <= n) {
		if (i->id == "espada_velha") return "!Melhor não ficar sem arma";
		if (!game.count("espada_velha")) game.give("espada_velha");
		game.give(i->id, -n);
		game.wear("espada_velha");
	} else {
		game.give(i->id, -n);
		if (!game.count(i->id) && game.is_equipped(i->id)) game.take_off(i->tipo);
	}
	return format("%s: restam %d", i->nome.c_str(), game.count(i->id));
}

struct Place { const char *name, *map, *at; };
static const std::vector<Place> PLACES = {
	{"vila", "vila", "P"}, {"anciao", "vila", "8,7"}, {"loja", "vila", "21,8"}, {"floresta", "floresta", "a"}, {"lamina", "floresta", "36,19"},
	{"caverna", "caverna", "z"}, {"chave", "caverna", "36,23"}, {"chefe", "caverna", "30,10"}, {"trono", "caverna", "3"},
	{"santuario", "santuario", "1"}, {"brejo", "brejo", "1"}, {"catacumba", "catacumba", "1"}, {"mosteiro", "mosteiro", "1"}, {"forja", "forja", "1"},
	{"cidadela", "cidadela", "1"}, {"observatorio", "observatorio", "1"}, {"vazio", "vazio", "1"}};
/// Quem viaja pelo console para o segundo ato já precisa ter passado pelo primeiro.
static void skip_first_act() {
	game.quest = 3;
	game.gate_open = game.met_boss = true;
	game.bag["cristal"] = 0;
	for (const char* f : {"noite_caiu", "trono", "luzia"}) game.mark(f);
	if (!game.count("frasco")) { game.give("frasco"); game.sips = game.max_sips(); }
	if (!game.count("carta")) game.give("carta");
}

static std::string cmd_go(const Args& a) {
	if (a.empty()) return "!Escreva o lugar. Exemplo: ir caverna";
	float x, y;
	if (a.size() == 2 && number(a[0], x) && number(a[1], y)) {
		V2 p{std::floor(x) * T + 8, std::floor(y) * T + 12};
		if (!story::world->walkable(p) && !admin.ghost) return "!Esse bloco não dá para pisar";
		story::world->player->pos = p;
		story::world->snap_camera();
		return format("Você está no bloco %d, %d", (int)x, (int)y);
	}
	std::vector<std::string> names;
	for (auto& p : PLACES) names.push_back(p.name);
	int i = match(names, a[0]);
	if (i < 0) return "!Não conheço esse lugar. Escreva ajuda ir para ver os nomes";
	if (std::string(PLACES[i].name) == "chefe") {
		game.gate_open = true;                       // sem isto você ficaria do lado de fora
		game.quest = std::max(game.quest, 1);
	}
	if (map_info(PLACES[i].map).ato == 2 || std::string(PLACES[i].name) == "trono") skip_first_act();
	go(PLACES[i].map, PLACES[i].at);
	return std::string("Indo para: ") + PLACES[i].name;
}

static std::vector<std::string> enemy_ids() {
	std::vector<std::string> r;
	for (auto& k : Enemy::kinds()) r.push_back(pretty(k.id));
	return r;
}
static std::string cmd_spawn(const Args& a) {
	int i = a.empty() ? -1 : match(enemy_ids(), a[0]);
	if (i < 0) return "!Escreva o inimigo. Exemplo: criar esqueleto 3";
	int n = std::clamp((int)arg(a, a.size() - 1, 1), 1, 40), done = 0;
	World& w = *story::world;
	for (int k = 0; k < n * 30 && done < n; k++) {      // procura um lugar livre em volta
		V2 p = w.player->pos + V2::dir(rnd(0, TAU)) * rnd(45, 90);
		if (!w.walkable(p)) continue;
		w.add_enemy(Enemy::kinds()[i].id, p);
		done++;
	}
	return done ? format("%d inimigo(s) por perto", done) : "!Não há espaço livre aqui";
}

static std::string cmd_kill(const Args&) {
	int n = 0;
	for (Foe* f : story::world->foes()) {
		if (auto* b = dynamic_cast<Boss*>(f); b && !b->awake) continue;          // o chefe só apanha acordado
		f->slay();
		n++;
	}
	return format("%d inimigo(s) derrotado(s)", n);
}

static std::vector<std::string> boss_ids() {
	std::vector<std::string> r;
	for (auto& b : boss_list()) r.push_back(b.id);
	return r;
}
static std::string cmd_boss(const Args& a) {
	int i = a.empty() ? 0 : match(boss_ids(), a[0]);
	if (i < 0) return "!Não conheço esse chefe. Escreva ajuda chefe para ver os nomes";
	if (i > 0) {
		const BossInfo& b = boss_list()[i];
		skip_first_act();
		game.feitos.erase(b.id);
		if (b.id == "noite") for (const char* f : {"chama:verde", "chama:azul", "chama:rubra", "chama:violeta", "tres_chamas"}) game.mark(f);
		go(b.mapa, b.porta);
		return b.nome + " está de pé outra vez. Atravesse a névoa";
	}
	game.quest = 1;
	game.bag["cristal"] = 0;
	game.gate_open = true;
	go("caverna", "30,10");
	return "O Rei Sombrio voltou para a sala dele";
}

static std::string cmd_chests(const Args&) {
	game.opened.clear();
	go(game.map_id, game.arrival);
	return "Todos os baús estão cheios de novo";
}

struct Effect { const char* name; bool* on; const char* help; };
static const std::vector<Effect>& effects() {
	static const std::vector<Effect> e = {
		{"luz", &video::on.luz, "escuridão, tochas e lampiões"}, {"sombra", &video::on.sombra, "sombras de paredes, árvores e gente"},
		{"agua", &video::on.agua, "ondas e espuma"}, {"reflexo", &video::on.reflexo, "reflexo na água"}, {"vento", &video::on.vento, "árvores e mato balançando"},
		{"nevoa", &video::on.nevoa, "névoa e bordas escuras"}, {"brilho", &video::on.brilho, "brilho em volta das luzes"}, {"cor", &video::on.cor, "cores de cada lugar"},
		{"relevo", &video::on.relevo, "pedras com volume e contorno aceso perto da luz"}, {"raios", &video::on.raios, "raios de sol entre as árvores"},
		{"molhado", &video::on.molhado, "poças e pisos polidos que refletem"}, {"feixes", &video::on.feixes, "feixes de luz no ar, cortados pelas paredes"},
		{"calor", &video::on.calor, "o ar treme onde tem lava"}, {"nuvens", &video::on.nuvens, "sombra das nuvens passando no chão"},
		{"tubo", &video::on.tubo, "TV antiga"}};
	return e;
}
static std::string cmd_shader(const Args& a) {
	std::string w = a.empty() ? "" : plain(a[0]);
	if (w == "recarregar") {
		std::string err;
		if (video::reload_shaders(err)) return video::engine() == "vulkan" ? "Shaders relidos. No Vulkan, rode antes ferramentas/shaders.ps1" : "Shaders compilados de novo";
		return "!" + err;
	}
	if (w == "tudo") {
		bool any = false;
		for (auto& e : effects()) if (std::string(e.name) != "tubo") any |= *e.on;
		if (a.size() > 1) any = plain(a[1]) != "on";
		for (auto& e : effects()) if (std::string(e.name) != "tubo") *e.on = !any;
		return any ? "Todos os efeitos desligados" : "Todos os efeitos ligados";
	}
	for (auto& e : effects()) if (w == e.name) return flip(*e.on, Args(a.begin() + 1, a.end()), e.name);
	std::string r = w.empty() ? "" : "!";
	for (auto& e : effects()) r += format("%s (%s): %s\n", e.name, *e.on ? "ligado" : "desligado", e.help);
	return r + "recarregar: compila os arquivos .glsl de novo";
}

static std::string cmd_motor(const Args& a) {
	std::string note, w = a.empty() ? "" : plain(a[0]);
	std::string now = "Motor de agora: " + video::card();
	video::engine(&note);
	if (!note.empty()) now += "\nO Vulkan não abriu: " + note;
	if (w.empty()) return now + "\nEscreva motor vulkan ou motor opengl para trocar";
	if (w != "vulkan" && w != "opengl") return "!Use motor vulkan ou motor opengl";
	std::filesystem::path file = std::filesystem::path(game.save_path).parent_path() / "motor.txt";
	std::error_code e;
	std::filesystem::create_directories(file.parent_path(), e);
	if (!(std::ofstream(file) << w << "\n")) return "!Não consegui guardar a escolha";
	return w == video::engine() ? "O jogo já usa " + w + " e vai continuar assim" : "Feche e abra o jogo para usar " + w;
}

static void print(const std::string& s, Col c);

/// Uma linha com os números do golpe atual.
static std::string swing_text() {
	float t[3];
	Player::swing_phases(t);
	return format("%s: %.2f s = preparo %.2f + corte %.2f + retorno %.2f", item(game.weapon()).nome.c_str(), t[0] + t[1] + t[2], t[0], t[1], t[2]);
}
static std::string reach_text() { return format("Alcance %.0f, abertura %.0f graus, fôlego %.0f, dano x%.1f", story::world->player->reach(), admin.arc, Player::effort(), admin.damage); }

static std::string cmd_swing(const Args& a) {
	static const std::vector<std::string> names = {"tempo", "preparo", "corte", "retorno", "alcance", "abertura", "folego", "normal"};
	if (a.empty()) {
		print(swing_text(), PAPER);
		print(reach_text(), PAPER);
		return "Mude com: ataque tempo 0.2, ataque alcance 40, ataque normal";
	}
	int i = match(names, a[0]);
	float n = 0;
	if (i < 0 || (i < 7 && (a.size() < 2 || !number(a[1], n)))) return "!Use: ataque tempo|preparo|corte|retorno|alcance|abertura|folego <número>, ou ataque normal";
	if (i == 7) {
		Admin fresh;
		std::copy(fresh.phase, fresh.phase + 3, admin.phase);
		admin.reach = fresh.reach; admin.arc = fresh.arc; admin.effort = fresh.effort;
		return "Golpe normal. " + swing_text();
	}
	if (i == 0) {                                        // muda o total e guarda a proporção
		float t[3];
		Player::swing_phases(t);
		float all = t[0] + t[1] + t[2];
		n = std::clamp(n, 0.06f, 5.0f);
		for (int k = 0; k < 3; k++) admin.phase[k] = std::max(0.01f, t[k] * n / all);
	} else if (i < 4) admin.phase[i - 1] = std::clamp(n, 0.01f, 5.0f);
	else if (i == 4) admin.reach = std::clamp(n, 0.0f, 300.0f);
	else if (i == 5) admin.arc = std::clamp(n, 5.0f, 360.0f);
	else admin.effort = std::clamp(n, 0.0f, 500.0f);
	return i < 4 ? swing_text() : reach_text();
}

static std::string cmd_boxes(const Args& a) {
	int i = a.empty() ? -1 : match({"heroi", "inimigos", "normal"}, a[0]);
	if (i < 0) {
		std::string r = flip(admin.boxes, a, "Áreas de acerto");
		if (admin.boxes) print("Azul: você. Amarelo: onde o inimigo apanha. Vermelho: fere você. Verde: seu golpe.", GOLD);
		return r;
	}
	if (i == 2) admin.body = admin.foe_body = 1;
	else {
		float n = 0;
		if (a.size() < 2 || !number(a[1], n)) return "!Use: hitbox heroi 0.5 ou hitbox inimigos 2 (1 é o normal)";
		(i == 0 ? admin.body : admin.foe_body) = std::clamp(n, 0.1f, 10.0f);
		admin.boxes = true;
	}
	return format("Corpo do herói x%.1f, dos inimigos x%.1f", admin.body, admin.foe_body);
}

static std::string cmd_restart(const Args& a) {
	std::string w = a.empty() ? "" : plain(a[0]);
	if (w == "voltar") {
		if (!story::restart(true)) return "!Não há jogo guardado para voltar";
		open = false;
		return "Voltando ao jogo de antes";
	}
	if (w != "sim") {
		print("Isto apaga nível, itens, chefes vencidos e história, e volta para a primeira cena.", GOLD);
		return "Para confirmar: reiniciar sim. Uma cópia fica guardada: reiniciar voltar desfaz.";
	}
	if (!story::restart(false)) return "!Não consegui guardar a cópia, então não mexi em nada";
	open = false;
	return "Jogo reiniciado";
}

static std::string cmd_dodge(const Args& a) {
	int i = a.empty() ? -1 : match({"tempo", "velocidade", "espera", "normal"}, a[0]);
	float n = 0;
	if (!a.empty() && (i < 0 || (i < 3 && (a.size() < 2 || !number(a[1], n))))) return "!Use: esquiva tempo|velocidade|espera <número>, ou esquiva normal";
	Admin fresh;
	if (i == 0) admin.dash_time = std::clamp(n, 0.05f, 3.0f);
	if (i == 1) admin.dash_speed = std::clamp(n, 0.0f, 600.0f);
	if (i == 2) admin.dash_rest = std::clamp(n, 0.0f, 10.0f);
	if (i == 3) { admin.dash_time = fresh.dash_time; admin.dash_speed = fresh.dash_speed; admin.dash_rest = fresh.dash_rest; }
	return format("Esquiva: tempo %.2f s, velocidade %.0f, espera %.2f s", admin.dash_time, admin.dash_speed, admin.dash_rest);
}

static const std::vector<Command>& commands() {
	static const std::vector<Command> COMMANDS = {
		{"ajuda", "[comando]", "Mostra os comandos ou explica um deles.", cmd_help, [] {
			std::vector<std::string> r;
			for (auto& c : commands()) r.push_back(c.name);
			return r; }},
		{"pocao", "[quantas]", "Dá poções rubras (5 se não disser quantas).", [](const Args& a) { return cmd_give({"pocao", std::to_string((int)arg(a, 0, 5))}); }},
		{"eter", "[quantos]", "Dá éteres azuis, que enchem a magia.", [](const Args& a) { return cmd_give({"eter", std::to_string((int)arg(a, 0, 5))}); }},
		{"dar", "<item|tudo> [quantos]", "Põe um item na mochila. Exemplo: dar anel rubro", cmd_give, item_ids},
		{"cosmica", "", "Dá a Quebra-Mundos, a espada que só existe por comando. J quebra barreiras, K parte o mundo.", cmd_cosmic},
		{"tirar", "<item> [quantos]", "Tira um item da mochila.", cmd_take, item_ids},
		{"itens", "", "Lista todos os itens do jogo.", [](const Args&) {
			std::string r;
			for (auto& i : items()) r += pretty(i.id) + (&i == &items().back() ? "." : ", ");
			return r; }},
		{"ouro", "<quanto>", "Soma ouro. Use um número negativo para tirar.", [](const Args& a) {
			game.gold = std::clamp(game.gold + (int)arg(a, 0, 100), 0, 99999);
			return format("Ouro: %d", game.gold); }},
		{"curar", "", "Enche a vida e a magia.", [](const Args&) {
			game.hp = game.max_hp();
			game.mp = (float)game.max_mp();
			sfx::play("heal");
			return std::string("Vida e magia cheias"); }},
		{"vida", "<quanto>", "Muda a vida atual.", [](const Args& a) {
			game.hp = std::clamp((int)arg(a, 0, 1), 1, game.max_hp());
			return format("Vida: %d/%d", game.hp, game.max_hp()); }},
		{"nivel", "<número>", "Muda o seu nível, de 1 a 99.", [](const Args& a) {
			if (a.empty()) return format("Nível atual: %d", game.level);
			game.set_level((int)arg(a, 0, 1));
			return format("Nível %d: vida %d, ataque %d, feitiço %d", game.level, game.max_hp(), game.attack_power(), game.magic_power()); }},
		{"almas", "<quantas>", "Dá almas, que você gasta nas fogueiras e com o ferreiro.", [](const Args& a) {
			game.add_souls((int)arg(a, 0, 1000));
			return format("Almas: %d (próximo nível: %d)", game.souls, game.level_cost()); }},
		{"deus", "[on|off]", "Nada tira a sua vida. Atalho: F4", [](const Args& a) { return flip(admin.god, a, "Modo deus"); }},
		{"infinito", "[on|off]", "Magia e poções não acabam.", [](const Args& a) { return flip(admin.endless, a, "Magia e poções infinitas"); }},
		{"fantasma", "[on|off]", "Você atravessa paredes, água e árvores.", [](const Args& a) {
			auto r = flip(admin.ghost, a, "Fantasma");
			if (!admin.ghost) story::world->unstick();
			return r; }},
		{"dano", "<vezes>", "Multiplica o seu dano. Exemplo: dano 10", [](const Args& a) {
			admin.damage = std::clamp(arg(a, 0, 1), 0.0f, 1000.0f);
			return format("Dano x%.1f", admin.damage); }},
		{"velocidade", "<vezes>", "Multiplica a sua velocidade, de 0.2 a 5.", [](const Args& a) {
			admin.speed = std::clamp(arg(a, 0, 1), 0.2f, 5.0f);
			return format("Velocidade x%.1f", admin.speed); }},
		{"tempo", "<vezes>", "Deixa o jogo lento ou rápido, de 0.1 a 4.", [](const Args& a) {
			admin.time = std::clamp(arg(a, 0, 1), 0.1f, 4.0f);
			return format("Tempo x%.1f", admin.time); }},
		{"ir", "<lugar> ou <coluna> <linha>", "Leva você na hora. Exemplo: ir caverna", cmd_go, [] {
			std::vector<std::string> r;
			for (auto& p : PLACES) r.push_back(p.name);
			return r; }},
		{"onde", "", "Mostra o mapa e o bloco em que você está.", [](const Args&) {
			V2 p = story::world->player->pos;
			return format("%s, bloco %d %d", story::world->info->nome.c_str(), (int)(p.x / T), (int)(p.y / T)); }},
		{"criar", "<inimigo> [quantos]", "Cria inimigos em volta de você. Exemplo: criar morcego 5", cmd_spawn, enemy_ids},
		{"matar", "", "Derrota todos os inimigos do mapa.", cmd_kill},
		{"chefe", "[nome]", "Traz um chefe de volta e leva você até a porta dele. Exemplo: chefe neva", cmd_boss, boss_ids},
		{"especial", "[quem]", "O chefe da luta usa o golpe especial agora, com a cutscene inteira. Nos gêmeos, escolha: especial lua", [](const Args& a) {
			for (Boss* b : story::world->bosses(true)) if ((a.empty() || b->id == plain(a[0])) && b->show()) { open = false; return b->name + " vai usar o golpe especial"; }
			return std::string(a.empty() ? "!Entre primeiro na luta de um chefe. Exemplo: chefe neva" : "!Esse chefe não está na luta. Escreva ajuda especial para ver quem está"); },
			[] { std::vector<std::string> r; for (Boss* b : story::world->bosses(true)) r.push_back(b->id); return r; }},
		{"feito", "<nome>", "Marca ou desmarca um acontecimento da história. Exemplo: feito lodo", [](const Args& a) {
			if (a.empty()) { std::string r; for (auto& f : game.feitos) r += f + "  "; return r.empty() ? std::string("Nada aconteceu ainda") : r; }
			if (game.did(a[0])) { game.feitos.erase(a[0]); return a[0] + ": desmarcado"; }
			game.mark(a[0]);
			return a[0] + ": marcado"; }},
		{"fogueiras", "", "Acende todas as fogueiras, para viajar entre elas.", [](const Args&) {
			for (auto& f : all_fires()) game.fires.insert(f);
			if (game.quest < 3) return std::string("Todas acesas. As de baixo do trono só fazem sentido depois do Rei");
			return std::string("Todas as fogueiras estão acesas"); }},
		{"cair", "", "Derruba você, para testar a volta à fogueira.", [](const Args&) {
			bool god = admin.god;
			admin.god = false;
			open = false;
			story::world->player->safe = story::world->player->dash = 0;
			story::world->player->hurt(999999, story::world->player->pos + V2(0, 20));
			admin.god = god;
			return std::string("Ai"); }},
		{"baus", "", "Enche todos os baús de novo.", cmd_chests},
		{"missao", "<0 a 3>", "0 começo, 1 aceita, 2 chefe derrotado, 3 final.", [](const Args& a) {
			if (!a.empty()) {
				game.quest = std::clamp((int)arg(a, 0, 0), 0, 3);
				game.bag["cristal"] = game.quest == 2 ? 1 : 0;
				if (game.quest >= 2) game.gate_open = true;
				go(game.map_id, game.arrival);
			}
			return format("Missão %d: %s", game.quest, game.objective().c_str()); }},
		{"motor", "[vulkan|opengl]", "Mostra ou troca o motor de desenho. Vale ao abrir o jogo de novo.", cmd_motor, [] { return std::vector<std::string>{"vulkan", "opengl"}; }},
		{"shader", "[efeito] [on|off]", "Liga e desliga efeitos. Sem nada, mostra a lista.", cmd_shader, [] {
			std::vector<std::string> r = {"tudo", "recarregar"};
			for (auto& e : effects()) r.push_back(e.name);
			return r; }},
		{"hitbox", "[on|off] | heroi <x> | inimigos <x> | normal", "Mostra as áreas de acerto e muda o tamanho delas.", cmd_boxes, [] { return std::vector<std::string>{"heroi", "inimigos", "normal", "on", "off"}; }},
		{"visao", "[on|off]", "Mostra o campo de visão dos inimigos. Paredes, árvores e casas tapam.", [](const Args& a) { return flip(admin.sight, a, "Campo de visão"); }},
		{"ataque", "[tempo|preparo|corte|retorno|alcance|abertura|folego <n>] | normal", "Mostra e muda o seu golpe. Tempos em segundos.", cmd_swing,
			[] { return std::vector<std::string>{"tempo", "preparo", "corte", "retorno", "alcance", "abertura", "folego", "normal"}; }},
		{"esquiva", "[tempo|velocidade|espera <n>] | normal", "Mostra e muda a esquiva. Durante o tempo dela nada acerta você.", cmd_dodge,
			[] { return std::vector<std::string>{"tempo", "velocidade", "espera", "normal"}; }},
		{"protecao", "<segundos>", "Quanto tempo você fica sem levar dano depois de um golpe.", [](const Args& a) {
			admin.shield = std::clamp(arg(a, 0, 0.9f), 0.0f, 30.0f);
			return format("Proteção: %.2f s", admin.shield); }},
		{"inimigos", "<x>", "Ritmo dos inimigos: 0.5 é metade, 2 é o dobro.", [](const Args& a) {
			admin.foe_speed = std::clamp(arg(a, 0, 1), 0.0f, 5.0f);
			return format("Inimigos x%.1f", admin.foe_speed); }},
		{"volume", "<0 a 100>", "Muda o volume do som e da música.", [](const Args& a) {
			if (!a.empty()) sfx::volume(arg(a, 0, 100) / 100);
			return format("Volume: %d", (int)std::lround(sfx::volume() * 100)); }},
		{"fps", "[on|off]", "Mostra os quadros por segundo.", [](const Args& a) { return flip(admin.fps, a, "Contador de quadros"); }},
		{"reiniciar", "sim | voltar", "Recomeça o jogo todo do zero. \"reiniciar voltar\" traz de volta o jogo de antes.", cmd_restart, [] { return std::vector<std::string>{"sim", "voltar"}; }},
		{"salvar", "", "Salva o jogo agora.", [](const Args&) { game.save(); return std::string("Jogo salvo"); }},
		{"normal", "", "Desliga os poderes e volta hitbox, ataque e esquiva ao normal.", [](const Args&) {
			bool fps = admin.fps;
			admin = {};
			admin.fps = fps;
			return std::string("Poderes desligados"); }},
		{"limpar", "", "Limpa esta janela.", [](const Args&) { output.clear(); return std::string(); }},
	};
	return COMMANDS;
}

// ---------- janela ----------

std::string run(const std::string& text) {
	std::istringstream in(text);
	std::string name, w;
	Args a;
	in >> name;
	while (in >> w) a.push_back(w);
	if (name.empty()) return "";
	if (!name.empty() && name[0] == '/') name.erase(0, 1);
	static const std::map<std::string, std::string> OTHER = {
		{"help", "ajuda"}, {"pocoes", "pocao"}, {"potion", "pocao"}, {"give", "dar"}, {"item", "dar"}, {"gold", "ouro"}, {"dinheiro", "ouro"}, {"heal", "curar"}, {"cura", "curar"},
		{"god", "deus"}, {"noclip", "fantasma"}, {"tp", "ir"}, {"spawn", "criar"}, {"kill", "matar"}, {"level", "nivel"}, {"clear", "limpar"}, {"save", "salvar"}, {"quebramundos", "cosmica"}, {"galaxia", "cosmica"}, {"espadacosmica", "cosmica"}, {"boss", "chefe"}, {"xp", "almas"}, {"souls", "almas"}};
	std::string n = plain(name);
	if (auto it = OTHER.find(n); it != OTHER.end()) n = it->second;
	for (auto& c : commands()) if (c.name == n) return c.run(a);
	return "!Não conheço \"" + name + "\". Escreva: ajuda";
}

static void print(const std::string& s, Col c) {
	std::istringstream in(s);
	std::string l;
	while (std::getline(in, l)) for (auto& p : font::wrap(l, 304)) output.push_back({p, c});
	if (output.size() > 300) output.erase(output.begin(), output.end() - 300);
	scroll = 0;
}

/// O resto da palavra que a tecla Tab completaria.
static std::string completion() {
	if (line.empty()) return "";
	size_t space = line.rfind(' ');
	std::string word = space == std::string::npos ? line : line.substr(space + 1);
	std::vector<std::string> list;
	if (space == std::string::npos) for (auto& c : commands()) list.push_back(c.name);
	else if (line.find(' ') == space)
		for (auto& c : commands()) if (c.name == plain(line.substr(0, space)) && c.options) list = c.options();
	if (plain(word).empty()) return "";
	for (auto& o : list) if (o.size() >= word.size() && _strnicmp(o.c_str(), word.c_str(), word.size()) == 0) return o.substr(word.size());
	return "";
}

static void shortcut(const char* text) { hud.toast(run(text)); }

void update(float dt) {
	blink += dt;
	rise = toward(rise, open ? 1.0f : 0.0f, dt * 9);
	bool key = input::key_hit(VK_F1) || input::key_hit(VK_OEM_3);
	if (!open) {
		if (!story::free() || story::world->player->dead) return;
		if (key) {
			open = true;
			line.clear();
			back = 0;
			input::block(true);
			if (output.empty()) print("Console de admin. Escreva ajuda para ver tudo. Tab completa, setas repetem, F1 fecha.", GOLD);
		} else if (input::key_hit(VK_F2)) shortcut("pocao 5");
		else if (input::key_hit(VK_F3)) shortcut("curar");
		else if (input::key_hit(VK_F4)) shortcut("deus");
		return;
	}
	if (key || input::key_hit(VK_ESCAPE)) open = false;
	for (wchar_t c : input::typed()) {
		if (c == 8) {
			while (!line.empty() && (line.back() & 0xC0) == 0x80) line.pop_back();
			if (!line.empty()) line.pop_back();
		} else if (c == '\t') {
			auto more = completion();
			if (!more.empty()) line += more + " ";
		} else if (c == '\r') {
			if (line.empty()) continue;
			if (history.empty() || history.back() != line) history.push_back(line);
			back = 0;
			print("> " + line, DIM);
			std::string typed = line;
			line.clear();
			std::string r = run(typed);
			if (!r.empty()) print(r[0] == '!' ? r.substr(1) : r, r[0] == '!' ? BAD : PAPER);
			sfx::play("select");
		} else if (c >= 32 && c != '\'' && c != '`' && c != '"' && font::width(line) < 280) line += narrow(std::wstring(1, c));
	}
	int step = input::key_hit(VK_UP) ? 1 : input::key_hit(VK_DOWN) ? -1 : 0;
	if (step && !history.empty()) {
		back = std::clamp(back + step, 0, (int)history.size());
		line = back ? history[history.size() - back] : "";
	}
	int page = input::wheel_steps() * 2 + (input::key_hit(VK_PRIOR) ? 5 : 0) - (input::key_hit(VK_NEXT) ? 5 : 0);
	scroll = std::clamp(scroll + page, 0, std::max(0, (int)output.size() - 8));
	if (!open) {
		input::block(false);
		story::lock();
	}
}

void draw() {
	if (rise <= 0) return;
	float y = std::round(-124 * (1 - rise));
	video::ui.rect({0, y, 320, 122}, {0.05f, 0.03f, 0.05f, 0.93f});
	video::ui.rect({0, y + 122, 320, 1}, hex("c08a3a"));
	int from = std::max(0, (int)output.size() - 8 - scroll);
	for (int i = 0; i < 8 && from + i < (int)output.size(); i++) ui::text(8, y + 4 + i * 12.0f, output[from + i].text, output[from + i].color);
	if ((int)output.size() > 8) {
		float all = (float)output.size();
		video::ui.rect({315, y + 4 + 96 * from / all, 2, 96 * 8 / all}, hex("6b4330"));
	}
	video::ui.rect({4, y + 104, 312, 14}, hex("2a1c1a"));
	ui::text(8, y + 105, ">", GOLD);
	ui::text(16, y + 105, line, PAPER);
	float x = 16 + font::width(line);
	ui::text(x, y + 105, completion(), DIM);
	if (int(blink * 2.5f) % 2 == 0) video::ui.rect({x, y + 106, 1, 10}, GOLD);
}
}  // namespace console
