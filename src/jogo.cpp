#include "jogo.h"
#include "som.h"
#include <windows.h>
#include <filesystem>
#include <fstream>

Game game;
Admin admin;

void Game::new_game() {
	level = base_level = 1;
	std::fill(trait, trait + TRAITS, 0);
	gold = souls = quest = cycle = deaths = sips = lost = 0;
	played = 0;
	feitos.clear();
	fires.clear();
	forge.clear();
	fire_map = fire_at = lost_map = "";
	bag = {{"pocao", 2}, {"espada_velha", 1}};
	equip = {{"arma", "espada_velha"}};
	opened.clear();
	gate_open = met_boss = sky_ready = false;
	map_id = "vila";
	arrival = "P";
	refill();
}

void Game::refill() {
	poison = 0;
	hp = max_hp();
	mp = (float)max_mp();
	stamina = max_stamina();
	sips = max_sips();
}

void Game::next_cycle() {
	Game was = *this;
	new_game();
	level = was.level;
	base_level = was.base_level;
	std::copy(was.trait, was.trait + TRAITS, trait);
	gold = was.gold;
	souls = was.souls;
	deaths = was.deaths;
	played = was.played;
	forge = was.forge;
	cycle = was.cycle + 1;
	for (auto& [k, n] : was.bag) if (item(k).tipo != "chave" || k == "lasca" || k == "frasco" || k == "caco") bag[k] = std::max(n, count(k));
	equip = was.equip;
	for (auto& f : was.feitos) if (f.rfind("final:", 0) == 0 || f == "aviso_fogueira") mark(f);     // finais já vistos
	refill();
}

// ---------- inventário ----------

int Game::count(const std::string& id) const {
	auto it = bag.find(id);
	return it == bag.end() ? 0 : it->second;
}
void Game::give(const std::string& id, int n) { bag[id] = std::clamp(count(id) + n, 0, 999); }

std::vector<std::string> Game::owned() const {
	std::vector<std::string> r;
	for (auto& i : items()) if (count(i.id) > 0) r.push_back(i.id);
	return r;
}
bool Game::is_equipped(const std::string& id) const {
	for (auto& [s, i] : equip) if (i == id) return true;
	return false;
}
std::string Game::worn(const std::string& slot) const {
	auto it = equip.find(slot);
	return it == equip.end() ? "" : it->second;
}
std::string Game::weapon() const {
	auto w = worn("arma");
	return w.empty() ? "espada_velha" : w;
}

std::string Game::use_item(const std::string& id) {
	const Item& d = item(id);
	if (d.tipo == "uso") {
		if (id == "pocao") return drink_potion() ? "Vida recuperada" : "A vida já está cheia";
		if (id == "alma") {
			give(id, -1);
			add_souls(400);
			sfx::play("almas");
			return "+400 almas";
		}
		if (id == "antidoto") {
			if (!poison) return "Você não está com veneno";
			if (!admin.endless) give(id, -1);
			poison = 0;
			sfx::play("heal");
			return "O veneno passou";
		}
		if (mp >= max_mp()) return "A magia já está cheia";
		if (!admin.endless) give(id, -1);
		mp = (float)max_mp();
		sfx::play("heal");
		return "Magia recuperada";
	}
	if (d.tipo == "chave") return "Não dá para usar isto agora";
	sfx::play("open");
	if (worn(d.tipo) != id) {
		wear(id);
		return d.nome + ": equipado";
	}
	if (d.tipo == "arma") return "Melhor não andar sem arma";
	take_off(d.tipo);
	return d.nome + ": guardado";
}

void Game::wear(const std::string& id) {
	equip[item(id).tipo] = id;
	if (id == "quebra_mundos") sky_ready = true;
	clamp();
}
void Game::take_off(const std::string& slot) { equip.erase(slot); clamp(); }
/// Veste só se o espaço estiver vazio (ou com a espada velha).
void Game::wear_if_free(const std::string& id) {
	const Item& d = item(id);
	auto now = worn(d.tipo);
	if (is_slot(d.tipo) && (now.empty() || now == "espada_velha")) wear(id);
}
void Game::clamp() {
	hp = std::min(hp, max_hp());
	mp = std::min(mp, (float)max_mp());
	stamina = std::min(stamina, max_stamina());
}
int Game::forged() const {
	auto it = forge.find(weapon());
	return it == forge.end() || cosmic() ? 0 : it->second * (2 + item(weapon()).atk / 6);
}
bool Game::can_discard(const std::string& id) const { return item(id).tipo != "chave" && id != weapon(); }
void Game::discard(const std::string& id) {
	give(id, -1);
	if (count(id) <= 0 && is_equipped(id)) take_off(item(id).tipo);
}
/// Consumíveis sempre, equipamento só se você ainda não tem.
std::vector<std::string> Game::for_sale() const {
	std::vector<std::string> r;
	for (auto& i : items())
		if (i.preco > 0 && (i.tipo == "uso" || count(i.id) == 0) && (i.depois.empty() || did(i.depois))) r.push_back(i.id);
	return r;
}

float Game::bonus(float Item::*stat) const {
	float n = 0;
	for (auto& [s, i] : equip) n += item(i).*stat;
	return n;
}
int Game::bonus(int Item::*stat) const {
	int n = 0;
	for (auto& [s, i] : equip) n += item(i).*stat;
	return n;
}
int Game::defend(int damage) const {
	int d = bonus(&Item::def);
	float pass = d <= 5 ? 1.0f - 0.08f * d : 0.6f * std::exp(-0.07f * (d - 5));      // depois de 5 pontos, cada um vale menos
	return std::max(1, (int)std::lround(damage * pass));
}

bool Game::drink_potion() {
	if (count("pocao") <= 0) { toast("Sem poções"); return false; }
	if (hp >= max_hp()) { toast("A vida já está cheia"); return false; }
	if (!admin.endless) give("pocao", -1);
	hp = std::min(max_hp(), hp + 8 + int(max_hp() * 0.25f) + bonus(&Item::cura));
	sfx::play("heal");
	return true;
}

bool Game::drink() {
	if (count("frasco") && (sips > 0 || !count("pocao"))) {
		if (sips <= 0 && !admin.endless) { toast("O frasco está vazio. Descanse em uma fogueira"); return false; }
		if (hp >= max_hp()) { toast("A vida já está cheia"); return false; }
		if (!admin.endless) sips--;
		hp = std::min(max_hp(), hp + 12 + int(max_hp() * 0.38f) + bonus(&Item::cura));
		sfx::play("frasco");
		return true;
	}
	return drink_potion();
}

// ---------- progresso ----------

void Game::add_souls(int n) { souls = std::clamp(souls + n, 0, 9999999); }

bool Game::level_up(Trait t) {
	if (level >= 99 || souls < level_cost()) return false;
	int hp0 = max_hp(), mp0 = max_mp();
	souls -= level_cost();
	level++;
	trait[t]++;
	hp += max_hp() - hp0;
	mp += max_mp() - mp0;
	stamina = max_stamina();
	return true;
}

/// Usado pelo console: divide os níveis por igual entre os quatro atributos.
void Game::set_level(int n) {
	level = std::clamp(n, 1, 99);
	base_level = 1;
	for (int i = 0; i < TRAITS; i++) trait[i] = 0;
	const Trait order[] = {VIGOR, FORCA, FE, FORCA, VIGOR, FOLEGO};
	for (int i = 0; i < level - 1; i++) trait[order[i % 6]]++;
	refill();
}

std::string Game::objective() const {
	if (quest == 0) return "Fale com o ancião da vila";
	if (quest == 1) {
		if (gate_open) return "Derrote o Rei Sombrio";
		if (count("chave_rei") > 0) return "Abra o portão da caverna";
		return "Ache a chave na caverna, a nordeste da floresta";
	}
	if (quest == 2) return "Leve o Cristal ao ancião";
	if (!did("noite_caiu")) return "A vila está salva!";
	if (did("fim")) return "A história continua no seu passo";
	if (!did("luzia")) return "Desça pela escada atrás do trono do Rei";
	if (!did("tres_chamas")) {
		if (count("chama_verde") + count("chama_azul") + count("chama_rubra") > 0) return "Devolva a chama ao Santuário";
		return format("Reúna as chamas dos velhos guardiões (%d de 3)", flames());
	}
	if (!did("solelua")) return "Atravesse a Cidadela do Último Ocaso";
	if (!did("baltazar")) return "Encontre Baltazar no alto do Observatório";
	return "Desça até onde a Noite mora";
}

// ---------- salvamento (o mesmo JSON da versão em Godot) ----------

namespace {
struct Json {
	enum { NIL, NUM, STR, BOOL, OBJ, ARR } t = NIL;
	double n = 0;
	std::string s;
	std::map<std::string, Json> o;
	const Json& at(const std::string& k) const {
		static const Json none;
		auto it = o.find(k);
		return it == o.end() ? none : it->second;
	}
	int num(int other) const { return t == NUM ? (int)n : other; }
	std::string str(const std::string& other) const { return t == STR ? s : other; }
	bool yes() const { return n != 0; }
};

struct Reader {
	const std::string& s;
	size_t i = 0;
	void gap() { while (i < s.size() && isspace((unsigned char)s[i])) i++; }
	std::string text() {
		std::string r;
		for (i++; i < s.size() && s[i] != '"'; i++) {
			if (s[i] == '\\' && i + 1 < s.size()) i++;
			r += s[i];
		}
		i++;
		return r;
	}
	Json value() {
		Json j;
		gap();
		if (i >= s.size()) return j;
		char c = s[i];
		if (c == '{' || c == '[') {
			j.t = c == '{' ? Json::OBJ : Json::ARR;
			char end = c == '{' ? '}' : ']';
			i++;
			for (int n = 0; i < s.size(); n++) {
				gap();
				if (i >= s.size() || s[i] == end) { i++; break; }
				if (s[i] == ',') { i++; n--; continue; }
				std::string key = std::to_string(n);
				if (c == '{') {
					if (s[i] != '"') { i = s.size(); break; }
					key = text();
					gap();
					i++;
				}
				size_t from = i;
				j.o[key] = value();
				if (i == from) { i = s.size(); break; }      // arquivo estragado
			}
		} else if (c == '"') { j.t = Json::STR; j.s = text(); }
		else if (s.compare(i, 4, "true") == 0) { j.t = Json::BOOL; j.n = 1; i += 4; }
		else if (s.compare(i, 5, "false") == 0) { j.t = Json::BOOL; i += 5; }
		else if (s.compare(i, 4, "null") == 0) i += 4;
		else {
			char* e = nullptr;
			j.n = std::strtod(s.c_str() + i, &e);
			if (e != s.c_str() + i) j.t = Json::NUM;
			i = e - s.c_str();
		}
		return j;
	}
};

/// Jogo salvo pela versão em Godot, usado só para leitura na primeira vez.
std::wstring godot_save() {
	wchar_t p[MAX_PATH];
	DWORD n = GetEnvironmentVariableW(L"APPDATA", p, MAX_PATH);
	return n && n < MAX_PATH ? std::wstring(p) + L"\\Godot\\app_userdata\\A Lenda de Aurora\\aurora_save.json" : L"";
}
}  // namespace

bool Game::has_save() const { return std::filesystem::exists(save_path) || (look_in_godot && std::filesystem::exists(godot_save())); }

void Game::save() const {
	std::string s = format("{\"version\":4,\"level\":%d,\"souls\":%d,\"hp\":%d,\"base_level\":%d,\"gold\":%d,\"quest\":%d,\"met_boss\":%s,\"gate_open\":%s,\"map_id\":\"%s\",\"arrival\":\"%s\"",
		level, souls, hp, base_level, gold, quest, met_boss ? "true" : "false", gate_open ? "true" : "false", map_id.c_str(), arrival.c_str());
	s += format(",\"vigor\":%d,\"folego\":%d,\"forca\":%d,\"fe\":%d,\"cycle\":%d,\"deaths\":%d,\"played\":%d,\"sips\":%d,\"fire_map\":\"%s\",\"fire_at\":\"%s\",\"lost\":%d,\"lost_map\":\"%s\",\"lost_x\":%d,\"lost_y\":%d",
		trait[VIGOR], trait[FOLEGO], trait[FORCA], trait[FE], cycle, deaths, (int)played, sips, fire_map.c_str(), fire_at.c_str(), lost, lost_map.c_str(), (int)lost_at.x, (int)lost_at.y);
	auto list = [&](const char* name, auto& m, auto text) {
		s += format(",\"%s\":{", name);
		bool first = true;
		for (auto& e : m) { s += (first ? "" : ",") + text(e); first = false; }
		s += "}";
	};
	list("bag", bag, [](auto& e) { return format("\"%s\":%d", e.first.c_str(), e.second); });
	list("equip", equip, [](auto& e) { return format("\"%s\":\"%s\"", e.first.c_str(), e.second.c_str()); });
	auto name_only = [](auto& e) { return format("\"%s\":true", e.c_str()); };
	list("opened", opened, name_only);
	list("feitos", feitos, name_only);
	list("fires", fires, name_only);
	list("forge", forge, [](auto& e) { return format("\"%s\":%d", e.first.c_str(), e.second); });
	s += "}";
	std::filesystem::path p(save_path);
	std::error_code e;
	std::filesystem::create_directories(p.parent_path(), e);
	std::ofstream(p, std::ios::binary) << s;
}

static std::wstring copy_path(const std::wstring& save, int n) { return save.substr(0, save.size() - 5) + L"_antes" + std::to_wstring(n) + L".json"; }
static int copies(const std::wstring& save) {
	int n = 0;
	while (std::filesystem::exists(copy_path(save, n + 1))) n++;
	return n;
}
bool Game::keep_copy() const {
	std::error_code e;
	return std::filesystem::copy_file(save_path, copy_path(save_path, copies(save_path) + 1), e) && !e;
}
bool Game::swap_copy() const {
	int n = copies(save_path);
	if (!n) return false;
	std::string now = read_file(save_path), old = read_file(copy_path(save_path, n));
	if (now.empty() || old.empty()) return false;
	std::ofstream(std::filesystem::path(save_path), std::ios::binary) << old;
	std::ofstream(std::filesystem::path(copy_path(save_path, n)), std::ios::binary) << now;
	return true;
}

bool Game::load() {
	std::string text = read_file(std::filesystem::exists(save_path) ? save_path : godot_save());
	Json d = Reader{text}.value();
	if (d.t != Json::OBJ || d.at("bag").t != Json::OBJ) return false;
	new_game();
	level = std::max(1, d.at("level").num(1));
	base_level = std::clamp(d.at("base_level").num(level), 1, level);      // jogo salvo antes das fogueiras: todos os níveis crescem por igual
	souls = std::max(0, d.at("souls").num(d.at("xp").num(0) * 10));
	trait[VIGOR] = d.at("vigor").num(0);
	trait[FOLEGO] = d.at("folego").num(0);
	trait[FORCA] = d.at("forca").num(0);
	trait[FE] = d.at("fe").num(0);
	cycle = d.at("cycle").num(0);
	deaths = d.at("deaths").num(0);
	played = (float)d.at("played").num(0);
	fire_map = d.at("fire_map").str("");
	fire_at = d.at("fire_at").str("");
	lost = d.at("lost").num(0);
	lost_map = d.at("lost_map").str("");
	lost_at = {(float)d.at("lost_x").num(0), (float)d.at("lost_y").num(0)};
	for (auto& [k, v] : d.at("feitos").o) feitos.insert(k);
	for (auto& [k, v] : d.at("fires").o) fires.insert(k);
	for (auto& [k, v] : d.at("forge").o) if (find_item(k)) forge[k] = std::clamp(v.num(0), 0, 5);
	gold = d.at("gold").num(0);
	quest = d.at("quest").num(0);
	bag.clear();
	for (auto& [k, v] : d.at("bag").o) if (find_item(k)) bag[k] = v.num(0);
	for (auto& [k, v] : d.at("equip").o) if (find_item(v.s) && count(v.s) > 0) wear(v.s);
	for (auto& [k, v] : d.at("opened").o) opened.insert(k);
	met_boss = d.at("met_boss").yes();
	gate_open = d.at("gate_open").yes();
	map_id = map_info(d.at("map_id").str("vila")).id;
	arrival = d.at("arrival").str("P");
	refill();
	sips = std::clamp(d.at("sips").num(sips), 0, max_sips());
	sky_ready = false;                           // quem continua um jogo já viu a cena; ela segue na tecla K
	return true;
}
