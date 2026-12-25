// Herói, inimigos, chefe, tiros e coisas caídas no chão.
#include "cena.h"
#include "entrada.h"
#include "historia.h"
#include "jogo.h"
#include "mundo.h"
#include "som.h"

// ---------- animação ----------

void Sprite::cell(Tex* t, int cols, int i) {
	tex = t;
	float w = (float)t->w / cols;
	src = {w * i, 0, w, (float)t->h};
	foot = {w / 2, t->h / 2.0f};
}

static const std::vector<Anim::Sheet> SHEETS = {
	{"hero", 96, 68, 3, {{"idle", 0, 8, 7}, {"run", 1, 8, 13}, {"atk1", 2, 8, 0}, {"atk2", 3, 8, 0}, {"dash", 4, 5, 0}, {"hurt", 5, 3, 0}, {"cast", 6, 5, 0}, {"die", 7, 8, 0}}},
	{"hero_cosmo", 96, 68, 3, {{"idle", 0, 8, 7}, {"run", 1, 8, 13}, {"atk1", 2, 8, 0}, {"atk2", 3, 8, 0}, {"dash", 4, 5, 0}, {"hurt", 5, 3, 0}, {"cast", 6, 5, 0}, {"die", 7, 8, 0}}},
	{"elder", 64, 57, 3, {{"idle", 0, 8, 6}, {"talk", 1, 8, 9}}},
	{"merchant", 64, 57, 3, {{"idle", 0, 8, 6}, {"talk", 1, 8, 9}}},
	{"guard", 96, 76, 3, {{"idle", 0, 8, 6}, {"talk", 1, 8, 9}}},
	{"skeleton", 64, 57, 3, {{"idle", 0, 8, 7}, {"walk", 1, 8, 9}, {"throw", 2, 6, 0}, {"die", 3, 8, 0}}},
	{"slime", 64, 46, 1, {{"idle", 0, 8, 8}, {"hop", 1, 7, 0}, {"die", 2, 7, 0}}},
	{"slime_red", 64, 46, 1, {{"idle", 0, 8, 8}, {"hop", 1, 7, 0}, {"die", 2, 7, 0}}},
	{"bat", 64, 54, 1, {{"idle", 0, 8, 15}, {"die", 1, 6, 0}}},
	{"boss", 160, 122, 3, {{"idle", 0, 8, 6}, {"walk", 1, 8, 8}, {"warn", 2, 6, 0}, {"charge", 3, 4, 14}, {"die", 4, 8, 0}}},
	{"peregrino", 96, 68, 3, {{"idle", 0, 8, 7}, {"run", 1, 8, 13}, {"atk1", 2, 8, 0}, {"atk2", 3, 8, 0}, {"dash", 4, 5, 0}, {"hurt", 5, 3, 0}, {"cast", 6, 5, 0}, {"die", 7, 8, 0}}},
	{"luzia", 96, 76, 3, {{"idle", 0, 8, 6}, {"talk", 1, 8, 9}}},
	{"tome", 96, 76, 3, {{"idle", 0, 8, 6}, {"talk", 1, 8, 9}}},
	{"bento", 96, 76, 3, {{"idle", 0, 8, 6}, {"talk", 1, 8, 9}}},
};
/// Os do segundo ato seguem dois moldes: inimigos e bichos com 5 animações, chefes de duas pernas com 10.
static std::vector<Anim::Sheet> more_sheets() {
	std::vector<Anim::Sheet> r;
	struct Cell { const char* id; int cell, foot; };
	for (const char* id : {"hero_espada_velha", "hero_lamina_aurora", "hero_geada", "hero_vigia", "hero_foice", "hero_martelo", "hero_lanca", "hero_crescente"}) {
		r.push_back(SHEETS[0]);                          // o herói com cada arma: ferramentas/Armas.cs
		r.back().id = id;
	}
	for (Cell c : {Cell{"afogado", 96, 72}, {"guerreiro", 96, 72}, {"espectro", 96, 72}, {"arqueiro", 96, 72}, {"sombra", 96, 72}, {"monge", 96, 76}, {"forjado", 128, 96}, {"cavaleiro", 128, 96},
		{"sapo", 96, 70}, {"lobo", 96, 70}, {"salamandra", 96, 70}, {"olho", 80, 62}, {"lodo", 176, 134}})
		r.push_back({c.id, c.cell, c.foot, 3, {{"idle", 0, 8, 7}, {"walk", 1, 8, 9}, {"wind", 2, 6, 0}, {"hit", 3, 5, 0}, {"die", 4, 8, 0}}});
	for (Cell c : {Cell{"ossario", 176, 132}, {"neva", 168, 124}, {"fole", 208, 152}, {"sol", 168, 124}, {"lua", 144, 106}, {"baltazar", 160, 124}, {"noite", 256, 200}})
		r.push_back({c.id, c.cell, c.foot, 3, {{"idle", 0, 8, 6}, {"walk", 1, 8, 8}, {"wind", 2, 6, 0}, {"slash", 3, 5, 0}, {"raise", 4, 6, 0}, {"slam", 5, 5, 0}, {"thrust", 6, 6, 0}, {"cast", 7, 6, 0}, {"stun", 8, 4, 6}, {"die", 9, 8, 0}}});
	return r;
}

void Anim::setup(const std::string& id) {
	static const std::vector<Sheet> more = more_sheets();
	for (auto* list : {&SHEETS, &more}) for (auto& s : *list) if (id == s.id) sheet = &s;
	tex = video::tex(id);
	foot = {sheet->cell / 2.0f, (float)sheet->foot};
	clock = rnd() * 2;
	apply(0);
}

void Anim::face(V2 d) {
	if (sheet->dirs == 1) {
		if (std::fabs(d.x) > 0.1f) flip = d.x < 0;
	} else if (std::fabs(d.x) >= std::fabs(d.y)) {
		dir = 2;
		flip = d.x < 0;
	} else {
		dir = d.y < 0 ? 1 : 0;
		flip = false;
	}
}

const Anim::Clip& Anim::clip(const std::string& n) const {
	for (auto& c : sheet->clips) if (n == c.name) return c;
	return sheet->clips[0];
}

int Anim::loop(const char* name, float dt, float speed) {
	if (now != name) { now = name; clock = 0; }
	const Clip& c = clip(now);
	clock += dt * c.fps * speed;
	int f = (int)clock % c.frames;
	apply(f);
	return f;
}

int Anim::pose(const char* name, float k) {
	now = name;
	int n = clip(now).frames, f = std::clamp((int)(k * n), 0, n - 1);
	apply(f);
	return f;
}

void Anim::apply(int f) {
	float s = (float)sheet->cell;
	src = {f * s, (clip(now).row * sheet->dirs + dir) * s, s, s};
}

// ---------- moradores e baús ----------

void Spot::idle(float dt) { if (art.sheet) art.loop(talking ? "talk" : "idle", dt); }

void Spot::open_lid() {
	V2 foot = art.foot;
	art.cell(video::tex("items"), 30, 7);
	art.foot = foot;
	active = false;
}

// ---------- herói ----------

static constexpr float SPEED = 86, SWING_REACH = 24, MAGIC_COST = 3, SWING_COST = 17, DASH_COST = 22;
static constexpr float SWING_TIMES[] = {0.035f, 0.055f, 0.03f, 0.035f, 0.035f, 0.045f, 0.05f, 0.055f};   // preparo (0 e 1), corte (2 a 5), retorno (6 e 7)
static constexpr float SWING_PHASES[] = {0.075f, 0.13f, 0.085f};

float Foe::size() const { return radius * admin.foe_body; }

Player::Player() {
	art.setup("hero");
	shade = 15;
}

void Player::timers(float dt) {
	for (float* t : {&swing, &combo_time, &dash, &dash_wait, &cast, &flinch, &safe, &breath, &slowed}) *t = std::max(0.0f, *t - dt);
	if (breath <= 0 && swing <= 0) game.stamina = std::min(game.max_stamina(), game.stamina + 50 * dt);
	game.played += dt;
	knock = knock.toward({}, 700 * dt);
	shake = std::max(0.0f, shake - 14 * dt);
}

/// Cada arma tem o seu desenho do herói. Com a Quebra-Mundos ele também brilha e anda sobre a água.
void Player::hold_sword(float dt) {
	if (std::string w = game.weapon(); w != held) {
		held = w;
		int d = art.dir;
		art.setup(w == "quebra_mundos" ? "hero_cosmo" : w == "espada_aco" ? "hero" : "hero_" + w);
		art.dir = d;
	}
	if (cosmic != game.cosmic()) {
		cosmic = !cosmic;
		if (cosmic) lights.push_back({{0, -12}, {0.46f, 0.56f, 1.15f}, 0.55f, 74, false, true});
		else {
			lights.pop_back();
			if (!admin.ghost) world->unstick();
		}
	}
	if (cosmic && (dust -= dt) <= 0) {
		dust = 0.07f;
		world->stardust(center() + V2(rnd(-9, 9), rnd(-8, 8)), 1, 2);
		if (world->is_water(pos)) world->stardust(pos, 2, 5, {0, -2});
	}
}

/// Gasta fôlego. Dá para gastar mais do que resta: o golpe sai, mas a próxima ação espera.
bool Player::spend(float amount) {
	if (admin.endless || cosmic) return true;
	if (game.stamina < 4) {
		if (breath <= 0.1f) sfx::play("cansado", 0.05f, -12);
		breath = std::max(breath, 0.25f);
		return false;
	}
	game.stamina = std::max(0.0f, game.stamina - amount);
	breath = game.stamina <= 0 ? 0.8f : 0.4f;
	return true;
}

void Player::poison(float amount) {
	if (game.poison > 0 || resist > 0 || admin.god || game.worn("botas") == "botas_lodo") return;
	toxin += amount;
	if (toxin < 1) return;
	toxin = 0;
	game.poison = 9;
	resist = 17;                                 // depois dos 9 s de veneno, 8 s de folga
	game.toast("Envenenado! Folha amarga cura");
	sfx::play("lodo", 0, -6);
}

/// Brejo: prende os pés e envenena aos poucos.
void Player::swamp(float dt) {
	resist = std::max(0.0f, resist - dt);
	bool in = world->info->raso && world->is_water(pos) && !cosmic && !admin.ghost;
	wade = toward(wade, in ? 5.0f : 0.0f, dt * 30);
	if (in) {
		poison(0.13f * dt);
		if ((dust -= dt) <= 0) {
			dust = 0.25f;
			world->burst(pos, {0.42f, 0.55f, 0.22f}, 2);
		}
	} else toxin = std::max(0.0f, toxin - 0.2f * dt);
	if (game.poison > 0) {
		game.poison = std::max(0.0f, game.poison - dt);
		if ((sick -= dt) <= 0) {
			sick = 0.75f;
			int n = 1 + game.max_hp() / 70;
			if (game.hp > n && !admin.god) {
				game.hp -= n;
				world->popup(std::to_string(n), pos, hex("9ccf4a"));
			}
			world->burst(center(), {0.55f, 0.8f, 0.25f}, 4);
		}
	}
}

void Player::update(float dt) {
	timers(dt);
	hold_sword(dt);
	swamp(dt);
	if (dead) {
		dead_time += dt;
		art.pose("die", dead_time / 0.95f);
		return;
	}
	V2 in = input::move();
	if (!in.zero() && swing <= 0 && cast <= 0) {
		if (std::fabs(in.x) > std::fabs(in.y)) facing = {sgn(in.x), 0};
		else if (std::fabs(in.y) > std::fabs(in.x) || facing.dot(in) <= 0) facing = {0, sgn(in.y)};
	}
	if (story::free() && !story::locked()) actions(in);
	if (!story::free()) in = {};                          // abriu uma conversa agora

	int f = swing_frame();
	V2 vel;
	float pace = SPEED * admin.speed * (slowed > 0 ? 0.6f : 1.0f) * (wade > 1 && game.worn("botas") != "botas_lodo" ? 0.72f : 1.0f);
	if (dash > 0) vel = dash_dir * (admin.dash_speed * (0.55f + 0.45f * dash / admin.dash_time) * admin.speed);
	else if (swing > 0) vel = in * (pace * 0.18f) + facing * (f == 2 || f == 3 ? 95.0f : 0.0f) + knock;
	else vel = in * (pace * (1 + game.bonus(&Item::vel)) * (cast > 0 ? 0.4f : 1.0f)) + knock;
	vel += drag;
	drag = {};
	V2 before = pos;
	if (admin.ghost) {
		pos += vel * dt;
		pos = {std::clamp(pos.x, 8.0f, world->size.x * T - 8), std::clamp(pos.y, 12.0f, world->size.y * T - 4)};
	} else world->slide(pos, vel * dt, {0, -3}, 4.5f, cosmic);
	game.mp = admin.endless ? (float)game.max_mp() : std::min((float)game.max_mp(), game.mp + game.magic_regen() * dt);
	going += ((pos - before) * (1 / std::max(dt, 1e-4f)) - going) * std::min(1.0f, dt * 7);
	if (cutting()) strike();
	if (swing > 0 && f >= 2 && cosmic && !thrown) {
		thrown = true;
		world->slash(center() + facing * 12, facing);
		world->wave(center(), 0.5f);
		shake = std::max(shake, 1.2f);
	}
	animate(in, dt);
}

void Player::actions(V2 in) {
	if (input::pressed(INTERACT) && world->try_interact()) return;
	if (input::pressed(POTION) && cast <= 0 && dash <= 0 && game.drink()) {
		world->burst(center(), hex(game.count("frasco") ? "f0a040" : "c8404a"), 14);
		cast = 0.4f;                                     // beber deixa você devagar por um instante
		swing = 0;
	}
	if (input::pressed(DASH) && dash_wait <= 0 && spend(DASH_COST)) {
		dash = admin.dash_time;
		dash_wait = admin.dash_rest - game.bonus(&Item::esquiva);
		dash_dir = in.zero() ? facing : in.norm();
		if (std::fabs(dash_dir.x) > std::fabs(dash_dir.y)) facing = {sgn(dash_dir.x), 0};
		swing = cast = 0;
		queued = false;
		sfx::play("dash");
		world->burst(pos, {0.45f, 0.4f, 0.38f}, 6);
		jolt(-0.22f, -dash_dir.x * 0.2f);
	} else if (input::pressed(ATTACK)) {
		if (swing > 0) queued = true;
		else if (dash <= 0) start_swing();
	} else if (input::pressed(MAGIC) && cosmic) {
		return cena::play();
	} else if (input::pressed(MAGIC) && dash <= 0 && cast <= 0) {
		if (game.mp >= MAGIC_COST || admin.endless) {
			if (!admin.endless) game.mp -= MAGIC_COST;
			breath = std::max(breath, 0.3f);
			cast = 0.36f;
			swing = 0;
			world->shoot(center() + facing * 11, facing * 170, int(game.magic_power() * admin.damage), true, 9);
			world->burst(center() + facing * 10, hex("f0a040"), 8, facing);
			sfx::play("fire");
		} else game.toast("Magia insuficiente");
	}
	if (queued && swing <= 0.05f && dash <= 0) start_swing();
}

void Player::start_swing() {
	queued = thrown = false;
	if (cosmic && game.sky_ready) return cena::play();
	const Item& w = item(game.weapon());
	if (!spend(effort())) { swing = 0; return; }
	combo = combo_time > 0 ? 1 - combo : 0;
	swing_phases(phases);
	swing = swing_total = phases[0] + phases[1] + phases[2];
	combo_time = swing_total + 0.35f;
	cast = 0;
	swing_hits.clear();
	jolt(-0.10f, facing.x * 0.16f);
	world->hack(center(), facing, reach());
	sfx::play(cosmic ? "cosmo_corte" : "swing", 0.1f, cosmic ? -9.0f : -6.0f);
	if (combo == 1 && (w.poder == "luz" || w.poder == "lua")) {      // o segundo golpe solta luz
		bool sun = w.poder == "luz";
		world->shoot(center() + facing * 12, facing * (sun ? 230.0f : 150.0f), int((game.magic_power() * 0.6f + game.attack_power() * 0.25f) * admin.damage), true, sun ? 23 : 22);
		sfx::play("magia", 0.1f, -12);
	}
}

int Player::swing_frame() const {
	if (swing <= 0) return -1;
	float t = swing_total - swing;
	for (int i = 0; i < 8; i++) {
		int k = i < 2 ? 0 : i < 6 ? 1 : 2;
		if ((t -= SWING_TIMES[i] * phases[k] / SWING_PHASES[k]) < 0) return i;
	}
	return 7;
}

void Player::swing_phases(float (&t)[3]) {
	for (int i = 0; i < 3; i++) t[i] = admin.phase[i] >= 0 ? admin.phase[i] : SWING_PHASES[i] * item(game.weapon()).ritmo;
}
float Player::effort() { return admin.effort >= 0 ? admin.effort : SWING_COST * item(game.weapon()).peso; }
float Player::reach() const { return admin.reach >= 0 ? admin.reach : SWING_REACH + item(game.weapon()).alcance; }

bool Player::in_arc(V2 p, float r) const {
	V2 to = p - center();
	if (to.len() > reach() + r) return false;
	float turn = std::remainder(to.angle() - facing.angle(), TAU);
	return to.len() < 10 || std::fabs(turn) < admin.arc / 2 * PI / 180;
}

void Player::strike() {
	bool landed = false;
	const Item& w = item(game.weapon());
	for (float d : {8.0f, 16.0f, 24.0f}) if (world->reveal(pos + V2(0, -4) + facing * d)) break;
	for (Foe* e : world->foes()) {
		if (std::find(swing_hits.begin(), swing_hits.end(), e) != swing_hits.end() || !in_arc(e->center(), e->size())) continue;
		swing_hits.push_back(e);
		V2 d = (e->center() - center()).norm();
		float hot = w.poder == "fogo" ? 1.15f : 1.0f;
		if (w.poder == "gelo") e->chill = 1.8f;
		if (w.poder == "fogo") world->burst(e->center(), hex("ff8a2a"), 14);
		if (w.poder == "vida" && game.hp < game.max_hp()) {
			game.hp = std::min(game.max_hp(), game.hp + 1 + game.max_hp() / 60);
			world->burst(center(), hex("e0485a"), 5, {0, -1});
		}
		e->stagger(10 * w.postura * (combo == 1 ? 1.3f : 1.0f));
		if (auto* foe = dynamic_cast<Enemy*>(e)) {           // de parede a parede não se alcança
			if (!world->clear(pos, foe->pos)) continue;
		}
		e->hurt(int((game.attack_power() + rndi(0, 1)) * hot * admin.damage), center());
		world->burst(e->center() - d * (e->radius * 0.5f), hex("ffe9b8"), 7, d);
		landed = true;
	}
	for (Shot* s : world->shots())
		if (!s->friendly && in_arc(s->pos, 5)) {
			world->burst(s->pos, hex("ffe27a"), 6);
			s->gone = true;
			landed = true;
		}
	if (landed) {
		shake = std::max(shake, combo == 1 ? 2.0f : 1.4f);
		world->kick += facing * (combo == 1 ? 3.6f : 2.2f);
		story::hitstop(combo == 1 ? 0.075f : 0.05f);
	}
}

void Player::hurt(int damage, V2 from) {
	if (dead || safe > 0 || dash > 0 || admin.god || hidden) return;
	damage = game.defend(int(damage * (1 + 0.35f * game.cycle)));
	game.hp = std::max(0, game.hp - damage);
	safe = admin.shield;
	flinch = 0.22f;
	swing = cast = 0;
	queued = false;
	knock = (center() - from).norm() * 200;
	world->kick += knock.norm() * 5;
	jolt(0.32f, sgn(knock.x) * 0.25f);
	shake = 3.2f;
	world->popup(std::to_string(damage), pos, hex("ff6b6b"));
	world->burst(center(), hex("a01c28"), 14, knock.norm());
	sfx::play("hurt", 0.06f, -5);
	story::hitstop(0.08f);
	if (game.hp <= 0) {
		dead = true;
		art.mod = WHITE;
		story::player_died();
	}
}

void Player::animate(V2 in, float dt) {
	art.face(facing);
	art.mod = WHITE;
	if (dash > 0) {
		art.pose("dash", 1 - dash / admin.dash_time);
		if ((ghost -= dt) <= 0) { ghost = 0.045f; world->fade_copy(*this); }
	} else if (flinch > 0) art.pose("hurt", 1 - flinch / 0.22f);
	else if (swing > 0) art.pose(combo == 1 ? "atk2" : "atk1", (swing_frame() + 0.5f) / 8);
	else if (cast > 0) art.pose("cast", 1 - cast / 0.36f);
	else if (!in.zero()) {
		int f = art.loop("run", dt);
		if (f != step_frame && (f == 0 || f == 4)) sfx::play("step", 0.2f, -15);
		step_frame = f;
	} else art.loop("idle", dt);
	if ((safe > 0 && flinch <= 0 && int(safe * 16) % 2 == 0) || admin.ghost) art.mod.a = 0.55f;
}

// ---------- inimigos comuns ----------

static constexpr float HOP = 0.36f, THROW = 0.38f;
// Dificuldade dos inimigos comuns, por cima da tabela: vida, dano, aviso antes do golpe, descanso depois dele e velocidade.
static constexpr float TOUGH = 1.25f, HARM = 1.2f, WIND = 0.76f, REST = 0.55f, PACE = 1.16f;

const std::vector<Enemy::Kind>& Enemy::kinds() {
	// Para mudar força, vida ou velocidade, edite aqui.
	static const std::vector<Kind> k = {
		//  nome              arte       vida dano xp  veloc.  cor
		{"gosma", "slime", 5, 2, 12, 75, "4f9aa6", SLIME},
		{"gosma_vermelha", "slime_red", 11, 3, 28, 105, "a8323c", SLIME},
		{"morcego", "bat", 6, 2, 16, 58, "7a4456", BAT},
		{"esqueleto", "skeleton", 17, 4, 42, 38, "c9bb95", BONES},
		// segundo ato                                                         alcance aviso descanso visão golpes pesado escudo voa    deixa cair
		{"afogado", "afogado", 40, 11, 62, 34, "6f9a5a", MELEE, 22, 0.62f, 0.9f, 115, 2, false, false, false, "antidoto", 0.10f},
		{"sapo", "sapo", 28, 9, 48, 88, "7fae3a", LEAPER, 20, 0.50f, 1.1f, 125, 1, false, false, false, "antidoto", 0.08f},
		{"guerreiro", "guerreiro", 60, 15, 88, 46, "cfc09a", MELEE, 24, 0.46f, 0.8f, 125, 2, false, false, false, "pocao", 0.10f},
		{"espectro", "espectro", 42, 12, 96, 40, "7fd8c8", CASTER, 120, 0.80f, 1.5f, 150, 3, false, false, true, "eter", 0.12f},
		{"monge", "monge", 86, 18, 140, 48, "9ab8e0", MELEE, 30, 0.42f, 0.8f, 130, 3, false, false, false, "eter", 0.10f},
		{"lobo", "lobo", 56, 15, 110, 78, "dfe8f4", WOLF, 58, 0.34f, 0.9f, 160, 1, false, false, false, "", 0},
		{"forjado", "forjado", 165, 28, 230, 30, "e0702a", MELEE, 26, 0.85f, 1.2f, 120, 1, true, false, false, "lasca", 0.05f},
		{"salamandra", "salamandra", 92, 17, 165, 52, "f08030", BREATH, 44, 0.62f, 1.4f, 135, 1, false, false, false, "alma", 0.05f},
		{"cavaleiro", "cavaleiro", 185, 27, 290, 40, "c8b070", MELEE, 30, 0.50f, 1.0f, 135, 2, true, true, false, "lasca", 0.05f},
		{"arqueiro", "arqueiro", 104, 21, 230, 46, "d8b060", ARCHER, 165, 0.85f, 1.2f, 190, 2, false, false, false, "pocao", 0.12f},
		{"sombra", "sombra", 160, 28, 340, 62, "7a5ad0", BLINK, 24, 0.40f, 0.9f, 150, 2, false, false, false, "alma", 0.06f},
		{"olho", "olho", 118, 24, 310, 38, "b088ff", EYE, 150, 0.95f, 1.4f, 180, 1, false, false, true, "eter", 0.10f},
	};
	return k;
}

Enemy::Enemy(const std::string& k, V2 p) {
	data = &kinds()[0];
	for (auto& d : kinds()) if (k == d.id) data = &d;
	kind = data->id;
	hp = int(data->hp * TOUGH * (1 + 0.6f * game.cycle) + 0.5f);
	pos = home = stroll = last_seen = p;
	look = V2::dir(rnd(0, TAU));
	time = rnd() * 10;
	wait = rnd(0.3f, 1.2f);
	art.setup(data->art);
	shade = kind == "morcego" ? 11.0f : 15.0f;
	shade_long = 0.9f;
	if (data->style >= MELEE) {
		radius = data->heavy ? 10.0f : 8.0f;
		left = data->hits;
		if (data->heavy) shade = 20;
		if (data->style == CASTER) lights.push_back({{0, -14}, {0.35f, 0.9f, 0.85f}, 0.5f, 44, false, true, rnd() * 10});
		if (data->style == EYE) lights.push_back({{0, -18}, {0.6f, 0.4f, 1.1f}, 0.6f, 50, false, true, rnd() * 10});
		if (data->style == BREATH || kind == "forjado") lights.push_back({{0, -10}, {1.0f, 0.45f, 0.15f}, 0.7f, 50, false, true, rnd() * 10});
	}
}
V2 Enemy::center() const { return pos + V2(0, data->style == EYE ? -18.0f : data->heavy ? -14.0f : data->style == MELEE || data->style >= ARCHER ? -11.0f : -8.0f); }

float Enemy::wind() const { return data->wind * WIND; }
float Enemy::rest() const { return data->rest * REST; }
float Enemy::speed() const { return data->speed * PACE; }
int Enemy::harm() const { return int(data->dmg * HARM + 0.5f); }
float Enemy::sight() const { return data->style >= MELEE ? data->sight : 112.0f; }

/// Percebeu o herói. Quem está por perto, e consegue ver este inimigo, também é avisado.
void Enemy::alert(V2 where, bool loud) {
	last_seen = where;
	lost = search = 0;
	if (hunting) return;
	hunting = true;
	notice = 1;
	jolt(-0.26f);
	world->popup("!", pos + V2(4, 0), hex("ff6a4a"));
	if (!loud) return;
	sfx::play("select", 0.1f, -14);
	for (Foe* f : world->foes())
		if (auto* e = dynamic_cast<Enemy*>(f); e && e != this && !e->hunting && e->pos.dist(pos) < 78 && world->clear(pos, e->pos)) e->alert(where, false);
}

/// O campo de visão: um cone à frente, do tamanho da tabela, que paredes, árvores e casas tapam.
/// Perdeu você de vista? Vai até o último lugar em que o viu, procura um pouco e desiste.
void Enemy::watch(float dt) {
	Player* pl = world->player;
	V2 to = pl->pos - pos;
	float d = to.len(), leash = data->style >= MELEE ? 290.0f : 220.0f;
	bool can = !pl->dead && !pl->hidden && pl->pos.dist(home) < leash && !(kind == "morcego" && world->boss_room.has(pl->pos));
	bool open = can && d < sight() * (hunting ? 1.35f : 1.0f) && world->clear(pos, pl->pos);
	visible = open && (hunting || d < 17 || to.norm().dot(look) > CONE);
	V2 face = look;
	if (visible) {
		notice += dt * (d < 50 ? 8.0f : 3.2f);           // de longe ele demora um instante para ter certeza
		face = to.norm();
		if (notice >= 1) alert(pl->pos);
		search = 0;
	} else if (hunting) {
		lost += dt;
		face = (last_seen - pos).norm();
		if (!can || pos.dist(last_seen) < 9 || lost > 4.5f) {      // chegou lá e não achou ninguém
			hunting = false;
			notice = 0;
			search = can ? 2.6f : 0.0f;
			move = {};
			stroll = pos;
		}
	} else {
		notice = std::max(0.0f, notice - dt * 0.7f);
		if (open && d < 66 && (pl->swing > 0 || pl->dash > 0)) face = to.norm();      // ouviu barulho: vira para olhar
		else if (search > 0) {
			search -= dt;
			face = V2::dir(look.angle() + std::sin(time * 2.2f) * 1.3f);
		} else if (!move.zero()) face = move.norm();
		else face = V2::dir(look.angle() + std::sin(time * 0.7f + home.x) * 0.5f);
	}
	if (!face.zero()) look = (look + face * std::min(1.0f, dt * (hunting ? 14.0f : 5.0f))).norm();
	if (look.zero()) look = {0, 1};
}

/// Jogado contra a parede: volta, se amassa e perde mais um pouco de vida.
void Enemy::bounce(V2 want, V2 was) {
	V2 went = pos - was;
	if (knock.len() < 95 || want.len() < 0.3f) return;
	bool bx = std::fabs(want.x) > 0.3f && std::fabs(went.x) < std::fabs(want.x) * 0.4f, by = std::fabs(want.y) > 0.3f && std::fabs(went.y) < std::fabs(want.y) * 0.4f;
	if (!bx && !by) return;
	float hit = knock.len();
	if (bx) knock.x *= -0.45f;
	if (by) knock.y *= -0.45f;
	jolt(bx ? -0.3f : 0.36f);
	world->burst(center() + want.norm() * radius, {0.6f, 0.55f, 0.5f}, 8, -want.norm());
	world->debris(center() + want.norm() * radius, {0.5f, 0.46f, 0.42f}, 4, -want.norm());
	sfx::play("impacto", 0.2f, -13);
	world->player->shake = std::max(world->player->shake, 1.3f);
	if (dying) return;
	int extra = std::max(1, int(slam * std::min(1.0f, hit / 200) * 0.3f));
	hp -= extra;
	world->popup(std::to_string(extra), pos + V2(0, -8), hex("ffb84a"));
	if (hp <= 0) die();
}

void Enemy::update(float dt) {
	if (dying) {
		dead_time += dt;
		knock = knock.toward({}, 420 * dt);
		V2 was = pos;
		if (world->slide(pos, knock * dt, {0, -3}, 5)) bounce(knock * dt, was);
		art.at.y = toward(art.at.y, 0, 60 * dt);
		art.pose("die", dead_time / 0.6f);
		if (dead_time > 0.9f) art.mod.a = std::max(0.0f, 1 - (dead_time - 0.9f) / 0.6f);
		if (dead_time > 1.5f) gone = true;
		return;
	}
	time += dt;
	wait -= dt;
	act -= dt;
	stroll_wait -= dt;
	flash = std::max(0.0f, flash - dt);
	knock = knock.toward({}, 560 * dt);
	Player* pl = world->player;
	watch(dt);
	V2 to = (visible || !hunting ? pl->pos : last_seen) - pos;      // sem ver, ele só sabe onde você estava
	chill = std::max(0.0f, chill - dt);
	bool deep = data->style >= MELEE;
	bool sees = hunting;
	wade = toward(wade, world->info->raso && !data->flies && world->is_water(pos) ? 5.0f : 0.0f, dt * 30);
	bool bat_ = kind == "morcego";
	if (deep) fighter(to, sees, dt);
	else if (bat_) bat(to, sees, dt);
	else if (kind == "esqueleto") skeleton(to, sees, dt);
	else slime(to, sees, dt);
	V2 step = (move * (chill > 0 ? 0.5f : 1.0f) + knock) * dt;
	if (bat_ || data->flies) {
		pos += step;
		pos = {std::clamp(pos.x, 20.0f, world->size.x * T - 20), std::clamp(pos.y, 24.0f, world->size.y * T - 20)};
	} else {
		V2 was = pos;
		if (world->slide(pos, step, {0, -3}, 5)) bounce(step, was);
	}
	art.mod = flash > 0 ? Col{3, 3, 3, 1} : chill > 0 ? Col{0.65f, 0.9f, 1.4f, 1} : WHITE;
	if (data->style == CASTER) art.mod.a = 0.82f;
	if (deep) return;                                     // os do segundo ato só machucam com golpes
	if (!pl->dead && center().dist(pl->center()) < size() + 4 * admin.body && world->clear(pos, pl->pos)) pl->hurt(harm(), center());
}

void Enemy::slime(V2 to, bool sees, float dt) {
	if (act > 0) {                                        // no ar
		float k = 1 - act / HOP;
		art.pose("hop", k);
		art.at.y = -11 * std::sin(k * PI);
		if (act <= dt) {                                 // caiu: se esparrama
			jolt(0.34f);
			world->burst(pos, hex(data->color), 3, {0, -1});
		}
		return;
	}
	move = {};
	art.at.y = 0;
	if (wait < 0.16f) { art.pose("hop", 0); art.fat = std::max(art.fat, 0.16f); }      // se encolhe para pular
	else art.loop("idle", dt);
	if (wait <= 0) {
		V2 d = sees ? to.norm() : search > 0 ? look : (home - pos + V2(rnd(-40, 40), rnd(-40, 40))).norm();
		if (visible && to.len() > 30) d = (to + pl_lead(0.3f)).norm();
		move = d * (speed() * (sees ? 1.25f : 0.6f));
		jolt(-0.24f);
		art.face(d);
		act = HOP;
		wait = HOP + (sees ? rnd(0.22f, 0.42f) : rnd(0.7f, 1.4f));
	}
}

void Enemy::bat(V2 to, bool sees, float dt) {
	art.loop("idle", dt);
	art.at.y = -5 + std::sin(time * 5) * 2;
	V2 goal = sees ? to : home + V2(std::cos(time), std::sin(time * 1.3f)) * 28 - pos;
	V2 d = goal.norm();
	art.face(d);
	if (act > 0) d = -d;                                  // recua depois de apanhar
	// de tempo em tempos, um mergulho
	bool dive = visible && act <= 0 && wait <= 0 && to.len() < 78;
	if (dive) {
		if (wait < -0.45f) wait = rnd(0.9f, 1.6f);
		else { move = d * (speed() * 2.5f); art.tilt = d.x * 0.2f; return; }
	}
	move = (d + d.side() * (std::sin(time * 4) * 0.9f)) * speed();
}

void Enemy::skeleton(V2 to, bool sees, float dt) {
	art.face(sees ? to : move.zero() ? look : move);
	if (act > 0) {                                        // ergue o braço (aviso) e arremessa o osso
		move = {};
		float k = 1 - act / THROW;
		art.pose("throw", k);
		if (k > 0.6f && !thrown) {
			thrown = true;
			wait = rnd(0.8f, 1.4f);
			V2 way = (to + pl_lead(to.len() / 125)).norm();      // mira onde você vai estar
			jolt(-0.2f, way.x * 0.2f);
			for (float a : hp * 2 < data->hp ? std::vector<float>{-0.22f, 0.22f} : std::vector<float>{0}) world->shoot(center() + way * 6, V2::dir(way.angle() + a) * 125, harm(), false, 8);
			sfx::play("swing");
		}
		return;
	}
	if (sees) {
		float dist = to.len();
		move = to.norm() * (speed() * (!visible || dist > 62 ? 1.0f : dist < 38 ? -0.85f : 0.0f));
		if (move.zero()) move = to.norm().side() * (speed() * (std::sin(time * 0.8f + home.x) > 0 ? 0.8f : -0.8f));
		if (wait <= 0 && visible) { act = THROW; thrown = false; }
	} else wander();
	art.loop(move.zero() ? "idle" : "walk", dt);
}

/// Para onde o herói vai andar em "s" segundos.
V2 Enemy::pl_lead(float s) const {
	return world->player->going * std::min(s, 0.7f);
}

/// Sem ninguém à vista, dá uma volta perto de casa.
void Enemy::wander() {
	if (search > 0) { move = {}; return; }
	if (pos.dist(home) > 60) stroll = home;
	V2 d = stroll - pos;
	if (d.len() > 5 && stroll_wait > 0) { move = d.norm() * (speed() * 0.42f); return; }
	move = {};
	if (stroll_wait > -1.6f - std::fmod(home.x, 2.0f)) return;      // para, olha em volta e segue
	stroll_wait = 3.5f;
	V2 p = home + V2(rnd(-38, 38), rnd(-30, 30));
	if (data->flies || (world->walkable(p) && !world->is_water(p) && world->clear(pos, p))) stroll = p;
}

void Enemy::hurt(int damage, V2 from) {
	if (dying) return;
	if (damage < 90000) alert(world->player->pos);        // levou um golpe: agora ele sabe
	slam = (float)damage;
	const Item& arm = item(game.weapon());
	if (data->shield && (state == "walk" || state == "rest") && arm.postura < 2 && !game.cosmic()) {
		V2 look = art.dir == 2 ? V2(art.flip ? -1.0f : 1.0f, 0) : V2(0, art.dir == 1 ? -1.0f : 1.0f);
		if ((from - center()).norm().dot(look) > 0.35f) {          // escudo erguido: dê a volta, ou espere o golpe dele
			damage = std::max(1, damage / 5);
			sfx::play("impacto", 0.2f, -12);
			world->burst(center() + look * 9, hex("ffe9b8"), 6, look);
			if (state == "rest" && act > 0.25f) act = 0.25f;
		}
	}
	hp -= damage;
	flash = 0.09f;
	V2 away = (center() - from).norm();
	bool last = world->player->combo == 1;               // o segundo golpe joga mais longe
	knock = away * ((data->heavy ? 48.0f : 150.0f) * std::clamp(std::sqrt(arm.postura), 0.8f, 1.5f) * (last ? 1.3f : 1.0f));
	jolt(data->heavy ? 0.16f : 0.34f, sgn(away.x) * (data->heavy ? 0.12f : 0.3f));
	world->debris(center(), hex(data->color), 3, away);
	if (data->style >= MELEE && state == "wind" && (!data->heavy || arm.postura >= 2)) { state = "rest"; act = 0.4f; left = data->hits; }
	if (kind == "morcego") act = 0.5f;
	else if (kind == "esqueleto" && act > 0 && !thrown) { act = 0; wait = 0.8f; }   // um golpe interrompe o arremesso
	world->popup(std::to_string(damage), pos, WHITE);
	sfx::play("hit", 0.1f, -5);
	if (hp <= 0) die();
}

void Enemy::die() {
	sfx::play("die", 0.15f);
	world->soul(center(), data->souls);
	float r = rnd();
	if (r < 0.6f) world->drop("coin", pos);
	else if (r < 0.85f) world->drop("heart", pos);
	if (data->souls >= 28) world->drop("coin", pos + V2(6, 2));
	if (*data->drop && rnd() < data->luck) world->drop(data->drop, pos + V2(-6, 2));
	if (kind == "esqueleto" && game.count("amuleto_osso") == 0 && rnd() < 0.3f) world->drop("amuleto_osso", pos + V2(-6, 2));
	vanish();
}

void Enemy::vanish() {
	if (dying) return;
	dying = true;
	art.mod = WHITE;
	world->burst(center(), hex(data->color), 14, knock.norm());
	world->debris(center(), hex(data->color), data->heavy ? 16 : 10, knock.norm());
	knock = knock * 1.35f;                                // sai voando
}

// ---------- o que todo chefe tem ----------

void Boss::wake() {
	awake = true;
	timer = 1.4f;
	sfx::play("rugido", 0, -4);
	if (!song.empty()) sfx::music(song);
	world->player->shake = 5;
	world->wave(center(), 1.4f);
}

void Boss::hurt(int damage, V2) {
	if (dying || !awake || away) return;
	if (stun > 0) damage = damage * 3 / 2;
	hp = std::max(0, hp - damage);
	flash = 0.07f;
	jolt(0.07f, sgn(center().x - world->player->pos.x) * 0.05f);
	world->debris(center(), hex("d8c8a8"), 2, (center() - world->player->center()).norm());
	world->popup(std::to_string(damage), pos + V2(0, -tall), hex(stun > 0 ? "ff9a3a" : "ffe27a"));
	sfx::play("hit", 0.1f, -5);
	if (hp <= 0 && !last_breath()) {
		dying = true;
		stun = 0;
		sfx::play("rugido", 0, -4);
		world->player->shake = 6;
		world->player->safe = 5;
		world->wave(center(), 1.4f);
	}
}

void Boss::stagger(float amount) {
	if (dying || !awake || stun > 0 || away) return;
	poise += amount;
	if (poise < poise_max) return;
	poise = 0;
	stun = 2.6f;
	state = "stun";
	art.at = {};
	sfx::play("quebra", 0, -3);
	world->popup("Postura quebrada!", pos + V2(-20, -tall - 14), hex("ff9a3a"));
	world->burst(center(), hex("ffe27a"), 26);
	world->wave(center(), 0.8f);
	world->player->shake = 4;
	story::hitstop(0.14f);
	broken();
}

bool Boss::falling(float dt, const char* color) {
	if (!dying) return false;
	dead_time += dt;
	art.at = {};
	art.pose("die", dead_time / 1.5f);
	if (blasts < 6 && dead_time >= blasts * 0.27f) {
		blasts++;
		world->burst(center() + V2(rnd(-14, 14), rnd(-14, 14)), hex(color), 16);
		sfx::play("die", 0.2f);
	}
	float k = std::clamp((dead_time - 1.62f) / 0.7f, 0.0f, 1.0f);
	Col c = hex(color);
	art.mod = Col::mix(WHITE, {1 + c.r * 2.5f, 1 + c.g * 2.5f, 1 + c.b * 2.5f, 0}, k);
	if (k >= 1) {
		world->soul(center(), souls);
		gone = true;
		world->boss_defeated(this);
	}
	return true;
}

void Boss::keep_inside(float m) {
	pos = {std::clamp(pos.x, room.x + m, room.x + room.w - m), std::clamp(pos.y, room.y + m * 0.8f + 6, room.y + room.h - 4)};
}

// ---------- tiros ----------

void Shot::update(float dt) {
	if (home > 0 && !friendly) {
		V2 want = (world->player->center() - pos).norm() * vel.len();
		vel = vel.toward(want, vel.len() * home * dt);
		art.rot = vel.angle();
	}
	if (bend != 0) { vel = V2::dir(vel.angle() + bend * dt) * vel.len(); art.rot = vel.angle(); }
	if (slow != 0) vel = vel * std::exp(-slow * dt);
	pos += vel * dt;
	life -= dt;
	if (frame == 8) art.rot += dt * 14;
	else if (frame == 10 || frame == 22 || frame == 24 || frame == 26 || frame == 29) art.rot += dt * 6;
	else if (frame >= 18) {
		if ((trail -= dt) <= 0) {
			trail = 0.06f;
			static const char* TAIL[] = {"8fbf3a", "a8e4ff", "c9a878", "ff8a2a", "b8c4ff", "ffe07a", "d8ccff", "a8f0ff", "9a7cff", "a8e6ea", "8a5cff", "ffd060"};
			world->burst(pos, hex(TAIL[std::min(frame - 18, 11)]), 1, -vel.norm());
		}
	}
	else if ((trail -= dt) <= 0) {
		trail = 0.04f;
		world->burst(pos, hex("f08030"), 2, -vel.norm());
	}
	if (life <= 0 || world->blocks_shot(pos)) return pop();
	if (friendly) {
		for (Foe* e : world->foes())
			if (e->center().dist(pos) < e->size() + 5) {
				e->stagger(5);
				e->hurt(damage, pos - vel * 0.05f);
				return pop();
			}
	} else {
		Player* pl = world->player;
		if (!pl->dead && pl->dash <= 0 && pl->center().dist(pos) < 4 + 4 * admin.body) {
			pl->hurt(damage, pos - vel * 0.05f);
			pop();
		}
	}
}

void Shot::pop() {
	static const char* END[] = {"8fbf3a", "a8e4ff", "c9a878", "ff8a2a", "b8c4ff", "ffe07a", "d8ccff", "a8f0ff", "9a7cff", "a8e6ea", "8a5cff", "ffd060"};
	world->burst(pos, hex(frame == 8 ? "c9bb95" : frame == 9 ? "f9a03c" : frame >= 18 ? END[std::min(frame - 18, 11)] : "c23b8f"), 10);
	gone = true;
	if (puddle.empty()) return;
	Zone* z = world->zone(Zone::CIRCLE, pos + V2(0, 6), 13, 0.05f, std::max(1, damage / 2), puddle);
	z->stays = z->quiet = true;
	z->live = 4.5f;
}

// ---------- corte da Quebra-Mundos ----------

void Slash::update(float dt) {
	age += dt;
	V2 way = vel.norm(), side = way.side();
	int steps = (int)std::ceil(vel.len() * dt / 6);
	for (int i = 0; i < steps; i++) {
		pos += vel * (dt / steps);
		for (int k = -2; k <= 2; k++) {
			V2 p = pos + side * (k * 9.0f) + way * (8.0f - std::abs(k) * 3.0f);
			world->shatter({(int)std::floor(p.x / T), (int)std::floor(p.y / T)}, way);
		}
	}
	for (Foe* e : world->foes())
		if (e->center().dist(pos) < e->size() + 22 && std::find(hits.begin(), hits.end(), e) == hits.end()) {
			hits.push_back(e);
			e->hurt(int(game.attack_power() * admin.damage), pos - way * 30);
			world->stardust(e->center(), 16, 6, way * 50);
		}
	for (Shot* s : world->shots()) if (!s->friendly && s->pos.dist(pos) < 26) s->pop();
	art.src.x = art.src.w * (int(age * 18) % 4);
	art.scale = 0.42f + 0.16f * std::min(1.0f, age * 6);
	art.mod.a = std::clamp((0.85f - age) * 5, 0.0f, 1.0f);
	lights[0].energy = 1.5f * art.mod.a;
	world->stardust(pos + side * rnd(-20, 20), 2, 3, -way * 24);
	if (age > 0.85f) gone = true;
}

// ---------- coisas no chão ----------

void Pickup::update(float dt) {
	age += dt;
	if (z > 0 || vz != 0) {                               // pula, quica e para
		vz -= 330 * dt;
		z += vz * dt;
		if (z <= 0) {
			z = 0;
			if (vz < -34) {
				vz *= -0.46f;
				vel = vel * 0.6f;
				jolt(0.24f);
				if (kind == "coin") sfx::play("coin", 0.3f, -26);
			} else { vz = 0; vel = {}; }
		}
	}
	if (!vel.zero()) {
		if (V2 next = pos + vel * dt; world->walkable(next) && !world->is_water(next)) pos = next;
		else vel = vel * -0.5f;
	}
	art.at.y = -7 - z + (z <= 0 ? std::sin(age * 5) * 1.5f : 0.0f);
	Player* pl = world->player;
	if (pl->dead || age < 0.35f) return;
	float d = pos.dist(pl->pos);
	if (d < 46 && age > 0.5f) {                           // o herói puxa, cada vez mais rápido
		pull = std::min(330.0f, pull + 620 * dt);
		pos = pos.toward(pl->pos, pull * dt);
	} else pull = 0;
	if (d < 9) {
		collect();
		gone = true;
	} else if ((kind == "coin" || kind == "heart") && age > 14) gone = true;
}

void Pickup::collect() {
	if (kind == "coin") {
		int n = rndi(2, 4);
		game.gold += n;
		world->popup(format("+%d", n), pos, hex("f9d65c"));
		sfx::play("coin");
	} else if (kind == "heart") {
		int n = 4 + game.max_hp() / 25;
		game.hp = std::min(game.max_hp(), game.hp + n);
		world->popup(format("+%d", n), pos, hex("ff8a95"));
		sfx::play("heal");
	} else if (kind == "crystal") {
		sfx::play("chest");
		story::got_crystal();
	} else {
		game.give(kind);
		sfx::play("chest");
		game.toast(item(kind).nome + "! Veja no inventário [I]");
	}
}
