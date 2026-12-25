// Janela de inventário e de loja: equipamento à esquerda, mochila com abas no meio,
// atributos à direita e descrição embaixo. Funciona com teclado, controle e mouse.
#include "entrada.h"
#include "hud.h"
#include "jogo.h"
#include "som.h"
using video::tex;

static constexpr float S = 24;                   // tamanho de cada espaço
static constexpr int COLS = 5, ROWS = 4;
static const V2 GRID{118, 23};
static const char* TABS[] = {"tudo", "equip", "uso", "resto"};
struct Place { const char* slot; V2 at; int ghost; };       // "ghost" é o desenho apagado do espaço vazio
static const Place PLACES[] = {
	{"escudo", {15, 23}, 5}, {"arma", {15, 47}, 3}, {"botas", {15, 71}, 9}, {"capa", {15, 95}, 10}, {"elmo", {49, 35}, 6}, {"peito", {49, 59}, 7},
	{"cinto", {49, 83}, 8}, {"diadema", {83, 23}, 11}, {"colar", {83, 47}, 12}, {"broche", {83, 71}, 13}, {"anel", {83, 95}, 15}};
static const Rect TRASH{98, 121, 12, 12}, CLOSE{303, 5, 11, 11};

void Bag::show(bool as_shop) {
	open = true;
	shop = as_shop;
	bought = asking = false;
	tab = top = sel = 0;
	on_slot.clear();
	note.clear();
	age = pop = 0;
	sfx::play("open");
	refresh();
}

void Bag::close() {
	sfx::play("open");
	open = false;
	closed.emit(0);
}

void Bag::refresh() {
	list.clear();
	for (auto& id : shop ? game.for_sale() : game.owned()) {
		const std::string& t = item(id).tipo;
		if (shop || tab == 0 || (tab == 1 && is_slot(t)) || (tab == 2 && t == "uso") || (tab == 3 && t == "chave")) list.push_back(id);
	}
	sel = std::clamp(sel, 0, std::max(0, (int)list.size() - 1));
	int row = sel / COLS;
	top = std::clamp(top, std::max(0, row - ROWS + 1), row);
}

/// Item em foco, seja na mochila ou no corpo. "" se não houver.
std::string Bag::current() const {
	if (!on_slot.empty()) return game.worn(on_slot);
	return sel < (int)list.size() ? list[sel] : "";
}

V2 Bag::cell(int i) const { return GRID + V2(float(i % COLS), float(i / COLS - top)) * S; }

void Bag::update(float dt) {
	age += dt;
	pop = std::max(0.0f, pop - dt * 5);
	if (age < 0.15f) return;
	if (int w = input::wheel_steps()) go({0, w < 0 ? 1.0f : -1.0f});
	if (input::clicked()) {
		V2 p = input::mouse();
		if (CLOSE.grow(2).has(p)) return close();
		if (TRASH.grow(2).has(p)) return asking ? discard() : ask_discard();
		for (int i = 0; i < 4; i++) if (!shop && Rect{118 + i * 21.0f, 5, 20, 17}.has(p)) return set_tab(i);
		for (auto& e : PLACES) if (Rect{e.at.x, e.at.y, S, S}.has(p)) return pick(e.slot, sel);
		for (int i = top * COLS; i < std::min((int)list.size(), (top + ROWS) * COLS); i++) {
			V2 c = cell(i);
			if (Rect{c.x, c.y, S, S}.has(p)) return pick("", i);
		}
		return;
	}
	if (input::pressed(BAG_KEY) || input::pressed(PAUSE)) close();
	else if (input::pressed(POTION)) set_tab((tab + 1) % 4);
	else if (input::pressed(DASH)) {
		if (asking) asking = false;
		else ask_discard();
	} else if (input::pressed(INTERACT) || (input::pressed(ATTACK) && !input::by_mouse())) {
		if (asking) discard();
		else act();
	} else if (input::pressed(RIGHT)) go({1, 0});
	else if (input::pressed(LEFT)) go({-1, 0});
	else if (input::pressed(DOWN)) go({0, 1});
	else if (input::pressed(UP)) go({0, -1});
}

/// Primeiro clique escolhe, o segundo usa.
void Bag::pick(const std::string& slot, int i) {
	if (on_slot == slot && (!slot.empty() || sel == i)) return act();
	on_slot = slot;
	sel = i;
	moved();
}

/// Anda para o espaço mais próximo na direção pedida, passando da mochila para o corpo e vice-versa.
void Bag::go(V2 d) {
	V2 from = cell(sel);
	for (auto& e : PLACES) if (on_slot == e.slot) from = e.at;
	float best = 1e9f;
	std::string slot = on_slot;
	int index = sel;
	auto cost = [&](V2 v) {
		float ahead = v.dot(d), side = std::fabs(v.dot(d.side()));
		return ahead < 6 || (d.x == 0 && side > 30) ? 1e9f : ahead + side * 2.5f;
	};
	for (auto& e : PLACES) if (cost(e.at - from) < best) { best = cost(e.at - from); slot = e.slot; }
	for (int i = 0; i < (int)list.size(); i++) if (cost(cell(i) - from) < best) { best = cost(cell(i) - from); slot.clear(); index = i; }
	if (best < 1e8f) {
		on_slot = slot;
		sel = index;
		moved();
	}
}

void Bag::moved() {
	asking = false;
	note.clear();
	sfx::play("select");
	refresh();
}

void Bag::set_tab(int i) {
	if (shop) return;
	tab = i;
	sel = top = 0;
	on_slot.clear();
	moved();
}

void Bag::act() {
	std::string id = current();
	if (id.empty()) return;
	if (shop && on_slot.empty()) {
		int price = item(id).preco;
		if (game.gold < price) {
			say(format("Faltam %d de ouro", price - game.gold), BAD);
			sfx::play("hurt", 0, -16);
		} else {
			game.gold -= price;
			game.give(id);
			game.wear_if_free(id);
			bought = true;
			sfx::play("coin");
			say("Comprado!");
		}
	} else say(game.use_item(id));
	pop = 1;
	refresh();
}

void Bag::ask_discard() {
	std::string id = current();
	if (id.empty() || shop) return;
	if (!game.can_discard(id)) return say("Isto não pode ser jogado fora", BAD);
	asking = true;
}

void Bag::discard() {
	asking = false;
	std::string id = current();
	if (id.empty() || !game.can_discard(id)) return;
	game.discard(id);
	sfx::play("dash");
	say(item(id).nome + ": jogado fora");
	refresh();
}

// ---------- desenho ----------

static void icon(int i, V2 p, Col c = WHITE) { video::ui.image(tex("icons"), {i * 40.0f, 0, 40, 40}, {p.x + 2, p.y + 2, 20, 20}, c); }

void Bag::slot(V2 p, const std::string& id, bool focus, bool lit, Col tint) {
	ui::box(lit ? "ui_slot_on" : "ui_slot", 4, {p.x, p.y, S, S});
	if (!id.empty()) icon(item(id).icon, p - V2(0, focus ? std::round(std::sin(pop * PI) * 3) : 0.0f), tint);
	if (focus) ui::box("ui_select", 6, Rect{p.x, p.y, S, S}.grow(int(age / 0.35f) % 2 == 0 ? 1.0f : 0.0f));
}

void Bag::draw() {
	video::ui.rect({0, 0, 320, 180}, {0.04f, 0.02f, 0.03f, 0.78f});
	ui::window({2, 2, 316, 176});
	for (Rect r : {Rect{9, 21, 104, 113}, Rect{116, 21, 133, 113}, Rect{252, 21, 59, 113}, Rect{9, 136, 302, 37}}) ui::box("ui_pane", 3, r);
	ui::box("ui_plate", 6, {16, 5, 90, 15});
	ui::text(16, 6, shop ? "Loja de Zilda" : "Inventário", GOLD, 90, CENTRO);
	video::ui.whole(tex("ui_close"), {CLOSE.x, CLOSE.y});
	if (!shop)
		for (int i = 0; i < 4; i++) {
			video::ui.whole(tex(i == tab ? "ui_tab_on" : "ui_tab"), {118 + i * 21.0f, 5});
			video::ui.whole(tex(std::string("tab_") + TABS[i]), {123 + i * 21.0f, 9}, i == tab ? WHITE : Col{0.6f, 0.55f, 0.52f, 1});
		}
	for (auto& e : PLACES) {
		std::string worn = game.worn(e.slot);
		slot(e.at, worn, on_slot == e.slot, !worn.empty());
		if (worn.empty()) icon(e.ghost, e.at, {0.16f, 0.11f, 0.10f, 0.85f});
	}
	video::ui.whole(tex("ui_purse"), {14, 121});
	ui::box("ui_slot", 4, {30, 121, 62, 12});
	ui::text(30, 121, std::to_string(game.gold), GOLD, 57, DIR);
	video::ui.whole(tex("ui_trash"), {TRASH.x, TRASH.y}, asking ? Col{1, 0.6f, 0.5f, 1} : WHITE);
	for (int i = 0; i < COLS * ROWS; i++) {
		int k = top * COLS + i;
		std::string id = k < (int)list.size() ? list[k] : "";
		V2 p = cell(k);
		bool poor = shop && !id.empty() && game.gold < item(id).preco;
		slot(p, id, on_slot.empty() && k == sel && !id.empty(), !id.empty() && game.is_equipped(id), poor ? Col{0.55f, 0.42f, 0.42f, 1} : WHITE);
		if (!id.empty() && !shop && game.count(id) > 1) ui::text(p.x, p.y + 11, std::to_string(game.count(id)), PAPER, S - 3, DIR);
	}
	float lines = (float)std::max(ROWS, ((int)list.size() + COLS - 1) / COLS);
	video::ui.rect({241, 24, 5, 94}, INK);
	video::ui.rect({242, 25 + 92 * top / lines, 3, 92 * ROWS / lines}, hex("6b4330"));
	draw_stats();
	draw_info();
}

/// Atributos, com a diferença que o item em foco faria.
void Bag::draw_stats() {
	struct Stat { const char* art; int value; std::string text; };
	auto stats = [] {
		return std::vector<Stat>{
			{"vida", game.max_hp(), format("%d/%d", game.hp, game.max_hp())}, {"magia", game.max_mp(), format("%d/%d", (int)game.mp, game.max_mp())},
			{"ataque", game.attack_power(), std::to_string(game.attack_power())}, {"defesa", game.bonus(&Item::def), std::to_string(game.bonus(&Item::def))},
			{"feitico", game.magic_power(), std::to_string(game.magic_power())},
			{"passo", 100 + (int)std::lround(game.bonus(&Item::vel) * 100), format("%d%%", 100 + (int)std::lround(game.bonus(&Item::vel) * 100))}};
	};
	ui::text(252, 22, format("Nível %d", game.level), GOLD, 59, CENTRO);
	auto now = stats(), then = now;
	std::string id = current();
	if (!id.empty() && is_slot(item(id).tipo) && !game.is_equipped(id)) {
		auto keep = game.equip;
		game.equip[item(id).tipo] = id;
		then = stats();
		game.equip = keep;
	}
	int cost = game.level_cost();
	bool can = game.souls >= cost;
	video::ui.image(tex("icons"), {37 * 40.0f, 0, 40, 40}, {254, 33, 10, 10});
	ui::text(252, 32, std::to_string(cost), can ? hex("a8e6ea") : hex("ff7a68"), 56, DIR);
	ui::liquid(5, {255, 44, 53, 2}, (float)game.souls / cost);
	for (size_t i = 0; i < now.size(); i++) {
		float y = 48 + i * 14.0f;
		video::ui.whole(tex(std::string("st_") + now[i].art), {256, y + 1});
		int diff = then[i].value - now[i].value;
		bool huge = std::abs(diff) > 99;         // não cabe ao lado: mostra o valor novo no lugar
		ui::text(268, y, huge ? then[i].text : now[i].text, huge ? diff > 0 ? GOOD : BAD : PAPER);
		if (diff && !huge) ui::text(252, y, format("%+d", diff), diff > 0 ? GOOD : BAD, 56, DIR);
	}
}

void Bag::draw_info() {
	std::string id = current(), hint;
	if (id.empty()) {
		if (!on_slot.empty()) {
			for (auto& s : slots()) if (s.first == on_slot) ui::text(15, 137, s.second, GOLD);
			ui::text(15, 149, "Nada vestido aqui ainda.", DIM);
		} else ui::text(15, 149, shop ? "Tudo vendido!" : "Nada aqui.", DIM);
	} else {
		const Item& d = item(id);
		ui::text(15, 137, d.nome, GOLD);
		std::string gains;
		for (auto& [name, n] : {std::pair{"Ataque", d.atk}, {"Defesa", d.def}, {"Vida", d.vida}, {"Magia", d.magia}, {"Feitiço", d.feitico}})
			if (n > 0) gains += format("%s +%d  ", name, n);
		ui::text(24 + font::width(d.nome), 137, gains, GOOD);
		float y = 149;
		for (auto& l : font::wrap(d.desc, 292)) { ui::text(15, y, l, PAPER); y += 12; }
		if (shop && on_slot.empty()) {
			video::ui.whole(tex("ui_coin"), {298, 139});
			ui::text(255, 137, std::to_string(d.preco), game.gold >= d.preco ? PAPER : BAD, 40, DIR);
			hint = "E: comprar    I: sair";
		} else if (game.is_equipped(id)) hint = d.tipo != "arma" ? "E: tirar    Q: aba" : "Q: aba    I: sair";
		else if (d.tipo == "chave") hint = "Q: aba    I: sair";
		else hint = std::string("E: ") + (d.tipo == "uso" ? "usar" : "vestir") + "   L: descartar";
	}
	if (asking) ui::text(116, 121, "Jogar fora?  E: sim  L: não", BAD, 133, CENTRO);
	else if (!note.empty()) ui::text(116, 121, note, note_color, 133, CENTRO);
	else ui::text(116, 121, hint, DIM, 133, CENTRO);
}
