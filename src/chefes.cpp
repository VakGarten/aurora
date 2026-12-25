// As lutas dos chefes do segundo ato.
// Cada golpe é uma lista de passos: anda, avisa, acerta, descansa. think() escolhe o próximo golpe quando a lista acaba.
// Todo dano vem de uma marca no chão (Zone) ou de um tiro (Shot), então sempre dá para ver e desviar.
#include "cena.h"
#include "historia.h"
#include "jogo.h"
#include "mundo.h"
#include "som.h"
#include <deque>

namespace {
// Dificuldade de todos os chefes, por cima dos números de cada um.
constexpr float TOUGH = 1.3f, HARM = 1.3f;
constexpr float FAST = 1.16f, FURY = 1.27f, LAST = 1.36f, CAST = 1.12f;
constexpr float REST = 0.62f, FURY_REST = 0.45f;
constexpr float CHAIN = 0.2f, FURY_CHAIN = 0.34f;
constexpr float DESPAIR = 0.25f, HUNT = 3.0f, PUNISH = 2.5f;
constexpr int ULTS = 3;

struct Guardian : Boss {
	struct Step {
		const char* clip;                        // animação; "" mantém a atual
		float time;
		const char* state;
		std::function<void(float, bool)> act;    // recebe de 0 a 1, e se é o primeiro quadro
		bool loop = false;
	};
	std::deque<Step> plan;
	float spent = 0, speed = 40, dt_now = 0, calm = 0;
	bool first = true, changed = false;
	int dmg = 16;
	V2 aim{0, 1}, push;
	std::string look = "chao", last;
	const char* blood = "c9a878";
	Zone* mark = nullptr;                        // a marca que ainda acompanha a mira
	int ults = 0;                                // especiais já usados nesta luta
	bool casting = false, chained = false, asked = false;       // no meio do especial; já emendou um golpe
	float pull = 0;
	float hunt = 0, punish = 0;

	// ---------- o golpe especial ----------
	virtual const char* motto() const = 0;       // a frase embaixo da placa. O nome está pintado nela: Placa(...), em ferramentas/Pinta<Chefe>.cs
	virtual void special() = 0;                  // os passos do ataque, depois da cutscene
	virtual float ult_at(int i) const { return i == 0 ? 0.75f : i == 1 ? 0.45f : 0.15f; }
	V2 middle() const { return {room.x + room.w / 2, room.y + room.h / 2 + 10}; }
	void unleash() {
		ults++;
		for (Zone* z : world->zones()) if (z->owner == this) z->gone = true;
		for (Shot* s : world->shots()) if (!s->friendly) s->pop();
		broken();
		plan.clear();
		spent = 0;
		first = true;
		poise = 0;
		casting = true;
		haste = CAST;
		call([this] { cena::special(this, motto()); });
		add({"", 0.12f, "warn", {}});
		special();
		call([this] { casting = false; });
		add({"idle", 1.5f, "rest", [this](float, bool) { art.tilt = std::sin(spent * 9) * 0.03f; }, true});      // ficou sem ar: a sua hora
	}
	bool show() override {
		if (!awake || dying) return false;
		return asked = true;                     // na primeira brecha: ele pode estar tonto ou mergulhado
	}
	/// Uma parede de lâminas que cobre a arena inteira, com as faixas pares ou ímpares livres.
	void rows(int n, int odd, bool across, float t, float power) {
		float size = (across ? room.h : room.w) / n;
		for (int i = odd % 2; i < n; i += 2) {
			if (across) line({room.x, room.y + size * (i + 0.5f)}, {1, 0}, room.w, size - 3, t, power);
			else line({room.x + size * (i + 0.5f), room.y}, {0, 1}, room.h, size - 3, t, power);
		}
	}

	Guardian(const char* id_, const char* name_, const char* song_, const char* art_, int hp_, int dmg_, int souls_, float speed_, float radius_, float tall_, const char* look_, const char* blood_) {
		id = id_;
		name = name_;
		song = song_;
		kind = std::string("chefe_") + id_;
		max_hp = hp = int(hp_ * TOUGH * (1 + 0.6f * game.cycle));
		dmg = (int)std::ceil(dmg_ * HARM);
		souls = souls_;
		speed = speed_;
		radius = radius_;
		tall = tall_;
		look = look_;
		blood = blood_;
		art.setup(art_);
		shade = radius_ * 2.2f;
	}
	Player* hero() const { return world->player; }
	V2 to() const { return hero()->pos - pos; }
	float far_() const { return to().len(); }
	bool angry() const { return enraged(); }
	bool desperate() const { return enraged() && hp <= max_hp * DESPAIR; }
	void hound(float dt) {
		hunt -= dt;
		punish -= dt;
		if (casting || away || stun > 0 || hero()->dead) return;
		if (punish <= 0 && hero()->cast > 0.37f && far_() >= 60) {
			punish = PUNISH;
			circle(goal_in(hero()->pos), 24, 0.6f, 0.9f);
		}
		if (desperate() && hunt <= 0) {
			hunt = HUNT;
			circle(goal_in(hero()->pos + hero()->going * 0.35f), 20, 0.8f, 0.8f);
		}
	}

	// ---------- passos ----------
	void add(Step s) { plan.push_back(std::move(s)); }
	void call(std::function<void()> f) { add({"", 0, "warn", [f](float, bool once) { if (once) f(); }}); }
	void rest(float t) { add({"idle", t * (angry() ? FURY_REST : REST), "rest", {}, true}); }
	/// Anda até ficar a "near_" do herói, no máximo por "t" segundos.
	void walk(float t, float near_, float fast = 1) {
		add({"walk", t, "walk", [this, near_, fast](float, bool) {
			face(to());
			if (far_() > near_) push = to().norm() * (speed * fast * (angry() ? 1.25f : 1.0f));
			else spent = 99;
		}, true});
	}
	/// Aviso: mira o herói durante a primeira parte e depois trava.
	void wind(const char* clip, float t, float track = 0.6f) {
		add({clip, t, "warn", [this, track](float k, bool once) {
			if (once || k < track) {
				aim = to().norm();
				if (aim.zero()) aim = {0, 1};
				face(aim);
			}
			art.at.x = k > 0.7f ? rnd(-0.6f, 0.6f) : 0;
			art.fat = 0.07f * k;
		}});
	}
	/// Aviso com um leque no chão, que acerta quando o aviso acaba.
	void sweep(const char* clip, float t, float r, float half, float power = 1, float lunge = 60) {
		t *= rnd(0.85f, 1.25f);
		add({clip, t, "warn", [=, this](float k, bool once) {
			if (once || k < 0.5f) {
				aim = to().norm();
				if (aim.zero()) aim = {0, 1};
				face(aim);
			}
			if (once) {
				mark = world->zone(Zone::CONE, pos, r, t, int(dmg * power), look, this);
				mark->wide = half;
				mark->quiet = true;
			}
			if (mark) { mark->pos = pos; mark->dir = aim; }
			art.fat = 0.08f * k;                 // recua e junta força
			art.tilt = -aim.x * 0.10f * k;
			if (k >= 1) mark = nullptr;
		}});
		add({"slash", 0.3f, "charge", [=, this](float k, bool once) {
			if (once) {
				sfx::play("swing", 0.1f, -4);
				jolt(-0.2f, aim.x * 0.3f);
				world->kick += aim * 2.5f;
			}
			if (k < 0.8f) for (int i = 0; i < 2; i++) world->swipe(center(), aim, r * (0.7f + 0.25f * i), half, k * 1.4f, hex(blood).mul(1.4f));
			if (lunge != 0) push = aim * (lunge * (1 - k));
		}});
	}
	/// O golpe em si: só a animação e um avanço curto.
	void blow(const char* clip, float t, float lunge = 0, std::function<void()> f = {}) {
		add({clip, t, "charge", [=, this](float k, bool once) {
			if (once) {
				sfx::play("swing", 0.1f, -4);
				jolt(-0.16f, aim.x * 0.2f);
				if (f) f();
			}
			if (lunge != 0) push = aim * (lunge * (1 - k));
		}});
	}
	/// Pula e cai no lugar marcado.
	void leap(float t, float high, float r, float power, std::function<void()> land = {}) {
		add({"hit", t, "charge", [=, this](float k, bool once) {
			static V2 from, goal;
			if (once) {
				from = pos;
				jolt(-0.35f);
				mark = world->zone(Zone::CIRCLE, hero()->pos, r, t, int(dmg * power), look, this);
				away = true;
			}
			if (k < 0.55f) goal = goal_in(hero()->pos);
			if (mark) mark->pos = goal;
			pos = from + (goal - from) * std::min(1.0f, k * 1.05f);
			art.at.y = -high * std::sin(k * PI);
			art.pose(art.sheet->clips.size() > 5 ? "raise" : "hit", 0.2f + 0.5f * k);
			if (k >= 1) {
				away = false;
				art.at.y = 0;
				mark = nullptr;
				hero()->shake = 4.5f;
				jolt(0.42f);                     // se esparrama e balança
				world->debris(pos, {0.45f, 0.4f, 0.34f}, 14);
				if (land) land();
			}
		}});
	}
	/// Some e reaparece em outro lugar.
	void vanish_to(std::function<V2()> where, float t = 0.35f) {
		add({"", t, "charge", [=, this](float k, bool once) {
			if (once) {
				away = true;
				world->burst(center(), hex(blood), 26);
				world->fade_copy(*this);
				sfx::play("magia", 0.1f, -10);
			}
			art.mod.a = 0;
			ghost = true;
			if (k >= 1) {
				pos = goal_in(where());
				keep_inside(radius + 4);
				away = ghost = false;
				face(to());
				world->burst(center(), hex(blood), 26);
			}
		}});
	}
	V2 goal_in(V2 p) const {
		float m = radius + 4;
		return {std::clamp(p.x, room.x + m, room.x + room.w - m), std::clamp(p.y, room.y + m, room.y + room.h - 6)};
	}

	// ---------- formas prontas ----------
	Zone* circle(V2 p, float r, float t, float power = 1) { return world->zone(Zone::CIRCLE, p, r, t, int(dmg * power), look, this); }
	Zone* line(V2 p, V2 d, float r, float wide, float t, float power = 1) {
		Zone* z = world->zone(Zone::LINE, p, r, t, int(dmg * power), look, this);
		z->dir = d;
		z->wide = wide;
		return z;
	}
	void ring(V2 p, float reach, float fast, float power = 0.7f, float wait = 0) {
		Zone* z = world->zone(Zone::RING, p, 6, wait, int(dmg * power), look, this);
		z->grow = fast;
		z->wide = reach;
		z->quiet = true;
	}
	void fan(int n, float open, float fast, int frame, float power = 0.6f, float bend = 0) {
		for (int i = 0; i < n; i++) {
			float a = aim.angle() + (n > 1 ? open * (i / (n - 1.0f) - 0.5f) : 0);
			world->shoot(center() + V2::dir(a) * radius, V2::dir(a) * fast, int(dmg * power), false, frame)->bend = bend;
		}
	}
	void burst(int n, float fast, int frame, float turn, float power = 0.55f, float bend = 0) {
		for (int i = 0; i < n; i++) {
			V2 d = V2::dir(turn + TAU * i / n);
			Shot* s = world->shoot(center() + d * radius * 0.6f, d * fast, int(dmg * power), false, frame);
			s->bend = bend;
			s->life = 3.4f;
		}
	}
	V2 anywhere(float m = 14) const { return {rnd(room.x + m, room.x + room.w - m), rnd(room.y + m, room.y + room.h - m)}; }
	/// Marcas espalhadas em volta do herói, uma depois da outra.
	void rain(int n, float r, float spread, float from, float gap, float power = 0.7f) {
		for (int i = 0; i < n; i++) {
			V2 p = i == 0 ? hero()->pos : hero()->pos + V2::dir(rnd(0, TAU)) * rnd(r, spread);
			circle(goal_in(p), r, from + gap * i, power);
		}
	}
	int helpers() const {
		int n = 0;
		for (Foe* f : world->foes()) if (f != this && !dynamic_cast<Boss*>(f) && room.has(f->pos)) n++;
		return n;
	}
	void summon(const char* who, int n) {
		for (int i = 0; i < n; i++) {
			V2 p = goal_in(pos + V2(i % 2 ? 40.0f : -40.0f, 14 + 12.0f * (i / 2)));
			world->add_enemy(who, p)->alert(hero()->pos, false);
			world->burst(p + V2(0, -8), hex(blood), 20);
		}
		sfx::play("magia", 0.1f, -6);
	}
	void roar(const char* clip = "raise") {
		add({clip, 0.9f, "warn", [this](float k, bool once) {
			if (once) {
				sfx::play("rugido", 0.05f, -4);
				world->wave(center(), 1.2f);
				hero()->shake = 5;
			}
			art.at.x = rnd(-0.8f, 0.8f);
			if (k >= 1) art.at.x = 0;
		}});
	}
	/// Sorteia um golpe diferente do anterior.
	std::string pick(std::vector<std::string> o) {
		if (o.size() > 1) std::erase(o, last);
		return last = o[rndi(0, (int)o.size() - 1)];
	}
	void face(V2 d) { if (!d.zero()) art.face(d); }

	// ---------- a cada quadro ----------
	virtual void think() = 0;
	virtual void second_wind() {}                // na virada para a segunda metade da vida
	virtual void every(float) {}
	void stagger(float amount) override { Boss::stagger(amount * (casting ? 0.2f : 0.6f)); }
	void broken() override {
		plan.clear();
		mark = nullptr;
		away = ghost = casting = false;
		pull = 0;
		for (Zone* z : world->zones()) if (z->owner == this && !z->struck) z->gone = true;
	}
	bool ghost = false;
	void update(float dt) override {
		flash = std::max(0.0f, flash - dt);
		wade = 0;
		if (falling(dt, blood)) return;
		if (!awake) {
			art.loop("idle", dt);
			art.mod = WHITE;
			return;
		}
		calm = std::max(0.0f, calm - dt);
		poise = std::max(0.0f, poise - 6 * dt);
		chill = std::max(0.0f, chill - dt);
		dt_now = dt;
		push = {};
		if (!casting) haste = desperate() ? LAST : angry() ? FURY : FAST;
		if (pull > 0) {                          // quem está longe é puxado mais forte
			pull -= dt;
			V2 d = pos - hero()->pos;
			if (d.len() > 20) hero()->drag = d.norm() * 38;
			world->stardust(pos + V2::dir(rnd(0, TAU)) * rnd(60, 120), 1, 6, (pos - hero()->pos).norm() * 20);
		}
		if (stun > 0) {
			stun -= dt;
			art.loop(art.sheet->clips.size() > 9 ? "stun" : "idle", dt, 0.6f);
			art.at.x = rnd(-0.3f, 0.3f);
			if (stun <= 0) { art.at = {}; spent = 0; first = true; rest(0.25f); }
		} else {
			if (!changed && enraged()) {
				changed = true;
				broken();
				spent = 0;
				first = true;
				second_wind();
			}
			if (asked && !casting && !away && !hero()->dead) {
				asked = false;
				game.feitos.erase("cena:" + (id == "lua" ? std::string("sol") : id));
				unleash();
				ults--;
			}
			if (ults < ULTS && !casting && !away && !hero()->dead && hp <= max_hp * ult_at(ults)) unleash();
			// não dá folga: emenda golpes, e aproveita quando você bebe
			if (!plan.empty() && plan.front().state == std::string("rest") && plan.front().clip == std::string("idle") && !casting && plan.size() == 1) {
				if (first) {
					bool go = !chained && rnd() < (angry() ? FURY_CHAIN : CHAIN);
					chained = go;
					if (go) spent = 99;
				} else if (hero()->cast > 0.37f && far_() < 130) spent = 99;
			}
			for (int guard = 0; guard < 6; guard++) {
				if (plan.empty()) { think(); spent = 0; first = true; }
				if (plan.empty()) break;
				Step& s = plan.front();
				state = s.state;
				spent += dt * haste * (chill > 0 ? 0.8f : 1.0f) * (guard == 0 ? 1.0f : 0.0f);
				float k = s.time <= 0 ? 1.0f : std::min(1.0f, spent / s.time);
				timer = std::max(0.0f, s.time - spent);
				if (*s.clip) {
					if (s.loop) art.loop(s.clip, dt, state == "walk" && angry() ? 1.3f : 1.0f);
					else art.pose(s.clip, std::min(0.999f, k));
				}
				bool once = first;
				first = false;
				if (s.act) {
					auto act = s.act;                      // o passo pode mexer na lista
					act(k, once);
				}
				if (k < 1 && spent < s.time) break;
				if (!plan.empty()) plan.pop_front();
				spent = 0;
				first = true;
			}
		}
		every(dt);
		hound(dt);
		if (!away) {
			world->slide(pos, push * (dt * haste) * (chill > 0 ? 0.8f : 1.0f), {0, -6}, std::min(radius, 11.0f));
			keep_inside(radius * 0.8f);
		}
		tint();
	}
	virtual void tint() {
		art.mod = flash > 0 ? Col{2.6f, 2.6f, 2.6f, 1} : stun > 0 ? Col{1.25f, 1.15f, 0.8f, 1} : chill > 0 ? Col{0.75f, 0.92f, 1.3f, 1} : enraged() ? Col{1.18f, 0.92f, 0.92f, 1} : WHITE;
		if (ghost) art.mod.a = 0;
	}
};

// ---------- 0. Rei Sombrio ----------
struct King : Guardian {
	float pace = 0;
	King() : Guardian("rei", "Rei Sombrio", "music_boss", "boss", 250, 5, 700, 32, 16, 16, "noite", "c23b8f") {
		kind = "boss";
		poise_max = 120;
		shade = 34;
		lights.push_back({{0, -22}, {0.85f, 0.3f, 0.65f}, 0.8f, 1.1f * 64, false, true});
	}
	void wake() override { Guardian::wake(); sfx::play("roar", 0); }
	void charge(float t) {
		add({"warn", t, "warn", [this, t](float k, bool once) {
			if (once || k < 0.55f) { aim = to().norm(); face(aim); }
			if (once) { mark = line(pos, aim, 118, 22, t); mark->quiet = true; }
			if (mark) { mark->pos = pos; mark->dir = aim; }
			art.at.x = rnd(-0.6f, 0.6f);
			if (k >= 1) { mark = nullptr; art.at.x = 0; }
		}});
		add({"charge", 0.5f, "charge", [this](float k, bool once) {
			if (once) { sfx::play("dash"); jolt(-0.2f, aim.x * 0.3f); }
			push = aim * 230;
			world->fade_copy(*this);
			if (!hero()->dead && center().dist(hero()->center()) < size() + 3 * admin.body) hero()->hurt(dmg, center());
			if (k >= 1) { hero()->shake = 3.5f; jolt(0.25f); world->burst(pos, {0.5f, 0.42f, 0.45f}, 16); }
		}, true});
	}
	void slash(float t) {
		sweep("warn", t, 46, 1.05f, 1, 70);
		plan.back().clip = "charge";
	}
	void think() override {
		std::vector<std::string> o = {"investida", "circulo", "espadas"};
		if (far_() < 60) { o.push_back("corte"); o.push_back("corte"); }
		if (helpers() < 2) o.push_back("gosmas");
		std::string a = pick(o);
		if (a == "corte") {
			walk(1.2f, 34);
			slash(0.62f);
			slash(0.42f);
			if (angry()) slash(0.36f);
			rest(1.0f);
		} else if (a == "investida") {
			walk(0.5f, 60);
			for (int i = 0; i < (angry() ? 3 : 2); i++) charge(i ? 0.5f : 0.72f);
			rest(1.1f);
		} else if (a == "circulo") {
			wind("warn", 0.7f, 1);
			float turn = rnd(0, 1);
			for (int i = 0; i < (angry() ? 3 : 2); i++) {
				call([this, i, turn] { burst(12, 86, 10, turn + i * 0.26f, 0.8f); sfx::play("fire"); hero()->shake = 2.5f; world->wave(center(), 0.7f); });
				add({"warn", 0.5f, "warn", {}});
			}
			rest(1.0f);
		} else if (a == "espadas") {
			wind("warn", 0.6f, 1);
			call([this] { rain(angry() ? 9 : 6, 14, 70, 0.75f, 0.14f, 1); });
			rest(1.4f);
		} else {
			roar("warn");
			call([this] { summon(angry() ? "gosma_vermelha" : "gosma", 2); });
			rest(0.8f);
		}
	}
	void every(float dt) override {
		if (state == "walk" && (pace -= dt) <= 0) {
			pace = angry() ? 0.34f : 0.46f;
			sfx::play("step", 0.1f, -4);
			hero()->shake = std::max(hero()->shake, 0.7f);
			jolt(0.05f);
		}
	}
	void second_wind() override { roar("warn"); call([this] { ring(pos, 130, 105, 0.8f); }); }
	const char* motto() const override { return "Cinco espadas, e nenhum juiz."; }        // TRIBUNAL DAS SOMBRAS
	void special() override {
		for (int i = 0; i < 4; i++) {
			call([this, i] { rows(7, i, i == 2, 0.95f, 1); sfx::play("swing", 0.1f, -4); });
			add({"warn", 0.95f, "warn", {}});
			call([this] { hero()->shake = 3.5f; });
		}
		charge(0.5f);
		charge(0.42f);
		call([this] { burst(16, 92, 10, 0, 0.8f); ring(pos, 150, 110, 0.9f); });
	}
};

// ---------- 1. Lodo, o Jardineiro Voraz ----------
struct Lodo : Guardian {
	Lodo() : Guardian("lodo", "Lodo, o Jardineiro Voraz", "music_besta", "lodo", 480, 15, 900, 36, 21, 15, "lodo", "8fbf3a") { poise_max = 110; }
	void bite(float t) {
		sweep("wind", t, 50, 0.85f, 1, 110);
		plan.back().clip = "hit";
	}
	void think() override {
		std::string a = pick(far_() > 90 ? std::vector<std::string>{"pulo", "cuspe", "pulo"} : std::vector<std::string>{"mordida", "pulo", "cuspe", "mordida"});
		if (angry() && helpers() < 1 && rnd() < 0.18f) a = "filhotes";
		else if (angry() && rnd() < 0.22f) a = "chuva";
		if (a == "mordida") {
			walk(1.6f, 38);
			bite(0.62f);
			if (angry()) bite(0.42f);
			rest(0.9f);
		} else if (a == "pulo") {
			for (int i = 0; i < (angry() ? 3 : 2); i++) {
				wind("wind", i ? 0.22f : 0.5f, 1);
				leap(angry() ? 0.72f : 0.85f, 84, 34, 1.15f, [this] { if (angry()) ring(pos, 105, 120, 0.6f); });
			}
			rest(1.35f);
		} else if (a == "cuspe") {
			wind("wind", 0.55f);
			blow("hit", 0.35f, -40, [this] {
				int n = angry() ? 5 : 3;
				for (int i = 0; i < n; i++) {
					V2 d = V2::dir(aim.angle() + (i - (n - 1) / 2.0f) * 0.3f);
					Shot* s = world->shoot(center() + d * 14, d * rnd(100, 130), int(dmg * 0.6f), false, 18);
					s->life = rnd(0.7f, 1.2f);
					s->puddle = "lodo";
				}
				sfx::play("lodo", 0.1f, -4);
			});
			rest(0.8f);
		} else if (a == "chuva") {
			roar("wind");
			call([this] { rain(11, 17, 95, 0.9f, 0.13f); });
			rest(1.6f);
		} else {
			roar("wind");
			call([this] { summon("sapo", 2); });
			rest(0.6f);
		}
	}
	void second_wind() override { roar("wind"); call([this] { ring(pos, 150, 110); }); }
	const char* motto() const override { return "Tudo o que afunda, alimenta."; }        // BANQUETE DO BREJO
	void special() override {
		for (int i = 0; i < 4; i++) {
			float t = i ? 0.75f : 1.0f;
			add({"", t, "warn", [this, t](float k, bool once) {              // nada por baixo do chão até você
				if (once) { world->burst(pos, hex(blood), 24, {0, -1}); mark = circle(hero()->pos, 33, t, 1.1f); away = ghost = true; sfx::play("lodo", 0.1f, -6); }
				if (k < 0.62f) pos = goal_in(hero()->pos);
				if (mark) mark->pos = pos;
				if (rnd() < 0.6f) world->debris(pos + V2(rnd(-20, 20), rnd(-9, 9)), {0.36f, 0.42f, 0.2f}, 1);
				if (k >= 1) {
					away = ghost = false;
					mark = nullptr;
					hero()->shake = 5;
					jolt(-0.45f);
					world->debris(pos, {0.4f, 0.5f, 0.22f}, 20);
				}
			}});
			add({"hit", 0.34f, "charge", [this, i](float k, bool once) {
				art.at.y = -26 * std::sin(k * PI);
				if (once) for (int n = 0; n < 6; n++) {
					Shot* s = world->shoot(center(), V2::dir(TAU * n / 6 + i * 0.5f) * 105, int(dmg * 0.5f), false, 18);
					s->life = 0.75f;
					if (n % 3 == 0) s->puddle = "lodo";
				}
				if (k >= 1) { art.at.y = 0; jolt(0.4f); }
			}});
		}
		wind("wind", 0.5f, 1);
		leap(1.0f, 130, 52, 1.3f, [this] { ring(pos, 170, 110, 0.7f); ring(pos, 170, 110, 0.7f, 0.5f); });
	}
};

// ---------- 2. Ossário, Coveiro dos Reis ----------
struct Ossario : Guardian {
	Ossario() : Guardian("ossario", "Ossário, Coveiro dos Reis", "music_ossos", "ossario", 880, 22, 1500, 34, 14, 24, "osso", "d8c9a0") {
		lights.push_back({{0, -30}, {0.4f, 0.9f, 0.75f}, 0.7f, 80, false, true});
	}
	void think() override {
		std::vector<std::string> o = {"ceifa", "racha", "ossos", "cova"};
		if (far_() < 60) o.push_back("ceifa");
		if (angry() && helpers() < 1) o.push_back("mortos");
		std::string a = pick(o);
		if (a == "ceifa") {
			walk(1.8f, 42);
			sweep("wind", 0.68f, 66, 1.2f);
			sweep("wind", 0.45f, 66, 1.2f);
			if (angry()) sweep("wind", 0.38f, 72, 1.5f, 1.1f);
			rest(1.0f);
		} else if (a == "racha") {
			walk(0.6f, 90);
			wind("raise", 0.55f, 1);
			call([this] {
				for (int i = angry() ? -1 : 0; i <= (angry() ? 1 : 0); i++) line(pos, V2::dir(aim.angle() + i * 0.42f), 190, 18, 0.42f, 1.15f);
			});
			add({"raise", 0.42f, "warn", [this](float, bool) { art.pose("raise", 0.99f); }});
			blow("slam", 0.35f, 0, [this] { hero()->shake = 3.5f; });
			rest(1.25f);
		} else if (a == "ossos") {
			wind("cast", 0.6f);
			for (int i = 0; i < (angry() ? 3 : 2); i++) {
				call([this, i] { burst(14, 78, 8, i * TAU / 28); sfx::play("impacto", 0.2f, -8); });
				add({"cast", 0.45f, "warn", {}});
			}
			rest(0.8f);
		} else if (a == "cova") {
			for (int i = 0; i < (angry() ? 3 : 1); i++) {
				vanish_to([this] { return hero()->pos; }, 0.4f);
				add({"raise", 0.75f, "warn", [this](float k, bool once) {      // a terra treme embaixo de você
					if (once) { mark = circle(hero()->pos, 31, 0.75f, 1.2f); away = ghost = true; }
					if (k < 0.55f) pos = goal_in(hero()->pos);
					if (mark) mark->pos = pos;
					if (rnd() < 0.5f) world->burst(pos + V2(rnd(-16, 16), rnd(-8, 8)), hex("8a7458"), 2, {0, -1});
					if (k >= 1) { away = ghost = false; mark = nullptr; hero()->shake = 4; }
				}});
				blow("slash", 0.4f);
			}
			rest(1.2f);
		} else {
			roar();
			call([this] { summon("guerreiro", 2); });
			rest(0.5f);
		}
	}
	void second_wind() override { roar(); call([this] { burst(18, 90, 8, 0); summon("guerreiro", 2); }); }
	const char* motto() const override { return "Ele cavou uma cova a mais."; }        // COLHEITA DOS REIS
	void special() override {
		vanish_to([this] { return middle(); }, 0.4f);
		for (int i = 0; i < 6; i++) {
			float t = i < 3 ? 1.0f : 0.84f;
			call([this, i, t] { rows(i % 3 == 2 ? 5 : 6, i, i % 3 == 2, t, 1.15f); });
			add({"raise", t, "warn", {}});
			blow("slash", 0.2f, 0, [this, i] { hero()->shake = 4; if (i % 2) burst(10, 80, 8, i * 0.3f); });
		}
	}
};

// ---------- 3. Neva, a Abadessa Cega ----------
struct Neva : Guardian {
	Neva() : Guardian("neva", "Neva, a Abadessa Cega", "music_duelo", "neva", 1120, 26, 2300, 58, 11, 19, "gelo", "a8e4ff") {
		poise_max = 90;
		lights.push_back({{0, -20}, {0.5f, 0.8f, 1.2f}, 0.7f, 90, false, true});
	}
	void pierce(float t) {
		add({"wind", t, "warn", [this, t](float k, bool once) {
			if (once || k < 0.5f) { aim = to().norm(); face(aim); }
			if (once) { mark = line(pos, aim, 128, 15, t); mark->quiet = true; }
			if (mark) { mark->pos = pos; mark->dir = aim; }
			if (k >= 1) mark = nullptr;
		}});
		add({"thrust", 0.26f, "charge", [this](float, bool once) {
			if (once) sfx::play("dash", 0.1f, -3);
			push = aim * 470;
			world->fade_copy(*this);
			world->burst(pos, hex("d8f0ff"), 2);
		}});
	}
	void think() override {
		std::vector<std::string> o = {"estocada", "danca", "espinhos", "cacos"};
		if (far_() < 50) o.push_back("danca");
		if (angry()) { o.push_back("nevasca"); o.push_back("nevasca"); }
		std::string a = pick(o);
		if (a == "estocada") {
			int n = angry() ? 3 : 2;
			for (int i = 0; i < n; i++) pierce(i ? 0.40f : 0.58f);
			rest(1.1f);
		} else if (a == "danca") {
			walk(1.5f, 30, 1.2f);
			sweep("wind", 0.45f, 48, 0.95f, 0.9f, 90);
			sweep("wind", 0.30f, 48, 0.95f, 0.9f, 90);
			sweep("raise", 0.52f, 56, 3.2f, 1.1f, 0);
			rest(1.0f);
		} else if (a == "espinhos") {
			wind("cast", 0.55f, 1);
			call([this] {
				for (int w = angry() ? -1 : 0; w <= (angry() ? 1 : 0); w++)
					for (int i = 1; i <= 9; i++) circle(pos + V2::dir(aim.angle() + w * 0.55f) * (i * 19.0f), 12, 0.30f + 0.085f * i, 0.85f);
			});
			blow("slam", 0.5f);
			rest(0.9f);
		} else if (a == "cacos") {
			wind("raise", 0.5f);
			call([this] { burst(14, 88, 19, rnd(0, 1), 0.55f, 0.45f); sfx::play("gelo", 0.1f, -6); });
			if (angry()) { add({"raise", 0.4f, "warn", {}}); call([this] { burst(14, 88, 19, rnd(0, 1), 0.55f, -0.45f); }); }
			rest(0.8f);
		} else {                                 // some na nevasca; linhas de vento cruzam onde você está
			vanish_to([this] { return anywhere(30); }, 0.5f);
			for (int i = 0; i < 3; i++) {
				call([this] {
					float a0 = rnd(0, PI);
					for (int k = 0; k < 3; k++) {
						V2 d = V2::dir(a0 + k * PI / 3);
						line(hero()->pos - d * 120, d, 240, 12, 0.72f, 0.8f);
					}
				});
				add({"cast", 0.62f, "warn", {}});
			}
			pierce(0.45f);
			rest(1.2f);
		}
	}
	void second_wind() override { roar("cast"); call([this] { ring(pos, 170, 105); }); }
	const char* motto() const override { return "Primeiro o corte. Depois, o som."; }        // SILÊNCIO BRANCO
	void special() override {
		add({"", 0.3f, "charge", [this](float, bool once) { if (once) { away = ghost = true; world->burst(center(), hex(blood), 30); } }});
		for (int i = 0; i < 8; i++) {            // cortes que atravessam a arena, passando por onde você está
			call([this] {
				V2 d = V2::dir(rnd(0, TAU));
				line(hero()->pos - d * 130, d, 260, 14, 0.62f, 0.85f);
			});
			add({"", i < 4 ? 0.36f : 0.28f, "warn", {}});
		}
		add({"", 0.45f, "warn", {}});
		for (int odd = 0; odd < 3; odd++) {       // o chão congela em xadrez
			call([this, odd] {
				for (float y = room.y + 13; y < room.y + room.h; y += 26)
					for (float x = room.x + 13; x < room.x + room.w; x += 26)
						if ((int((x - room.x) / 26) + int((y - room.y) / 26)) % 2 == odd % 2) circle({x, y}, 13.5f, 0.95f, 0.9f)->quiet = true;
				sfx::play("gelo", 0.1f, -4);
			});
			add({"", 0.95f, "warn", {}});
		}
		call([this] { pos = goal_in(hero()->pos + V2(0, -50)); away = ghost = false; world->burst(center(), hex(blood), 30); face(to()); });
		pierce(0.5f);
	}
};

// ---------- 4. Fole, o Ferreiro Acorrentado ----------
struct Fole : Guardian {
	float ember = 0;
	Fole() : Guardian("fole", "Fole, o Ferreiro Acorrentado", "music_besta", "fole", 1800, 40, 3400, 30, 18, 28, "fogo", "ff8a2a") {
		poise_max = 150;
		lights.push_back({{0, -26}, {1.1f, 0.5f, 0.2f}, 1.0f, 110, false, true});
	}
	void pound(float t, bool stuck) {
		add({"raise", t, "warn", [this, t](float k, bool once) {
			if (once || k < 0.55f) { aim = to().norm(); face(aim); }
			if (once) mark = circle(pos, 40, t, 1.2f);
			if (mark) mark->pos = pos + aim * 32;
			if (k >= 1) mark = nullptr;
		}});
		blow("slam", 0.3f, 0, [this] {
			hero()->shake = 5;
			ring(pos + aim * 32, angry() ? 150.0f : 100.0f, 115, 0.6f);
		});
		if (stuck) add({"slam", 1.35f, "rest", [this](float, bool) { art.pose("slam", 0.99f); art.at.x = rnd(-0.3f, 0.3f); }});   // o martelo ficou preso: sua hora
	}
	void think() override {
		std::vector<std::string> o = {"martelo", "volta", "fendas", "lava"};
		if (far_() > 90) o.push_back("carga");
		if (angry()) o.push_back("carga");
		std::string a = pick(o);
		if (a == "martelo") {
			walk(1.8f, 52);
			if (angry()) pound(0.7f, false);
			pound(0.85f, true);
			rest(0.4f);
		} else if (a == "volta") {
			walk(1.6f, 48);
			sweep("wind", 0.72f, 70, 1.35f, 1, 80);
			if (angry()) sweep("wind", 0.55f, 74, 3.2f, 1.1f, 0);
			rest(1.0f);
		} else if (a == "fendas") {
			wind("raise", 0.7f, 1);
			call([this] {
				int n = angry() ? 7 : 5;
				for (int i = 0; i < n; i++) line(pos, V2::dir(aim.angle() + TAU * i / n), 190, 13, 0.55f, 0.9f);
			});
			add({"raise", 0.55f, "warn", [this](float, bool) { art.pose("raise", 0.99f); }});
			blow("slam", 0.4f, 0, [this] { hero()->shake = 5; });
			rest(1.3f);
		} else if (a == "lava") {
			wind("cast", 0.6f);
			call([this] {
				for (int i = 0; i < (angry() ? 7 : 5); i++) {
					Zone* z = circle(goal_in(i ? hero()->pos + V2::dir(rnd(0, TAU)) * rnd(20, 80) : hero()->pos), 17, 0.85f + i * 0.12f, 0.6f);
					z->stays = true;
					z->live = 5;
				}
			});
			rest(0.9f);
		} else {
			wind("wind", 0.65f);
			add({"walk", 0.95f, "charge", [this](float, bool once) {
				if (once) sfx::play("rugido", 0.1f, -8);
				push = aim * 205;
				if (!hero()->dead && center().dist(hero()->center()) < size() + 5 + 4 * admin.body) hero()->hurt(dmg, center());
				if (rnd() < 0.6f) world->burst(pos, hex("ff8a2a"), 3, {0, -1});
			}, true});
			rest(1.1f);
		}
	}
	void every(float dt) override {
		if (angry() && (ember -= dt) <= 0) {
			ember = 0.1f;
			world->burst(center() + V2(rnd(-14, 14), rnd(-18, 10)), hex("ffa040"), 1, {0, -1});
		}
	}
	void second_wind() override {
		roar();
		call([this] { for (int i = 0; i < 3; i++) ring(pos, 170, 100, 0.6f, i * 0.55f); });
		rest(1.2f);
	}
	const char* motto() const override { return "A corrente nunca foi para prendê-lo."; }        // CORAÇÃO DA FORJA
	void special() override {
		for (int i = 0; i < 5; i++) {
			wind("raise", i ? 0.2f : 0.45f, 1);
			leap(0.92f, 74, 42, 1.15f, [this, i] {
				float a0 = i * 0.5f;
				for (int n = 0; n < 5; n++) line(pos, V2::dir(a0 + TAU * n / 5), 210, 12, 0.55f, 0.8f);
				if (i % 2) ring(pos, 150, 112, 0.6f, 0.2f);
			});
			add({"slam", 0.5f, "warn", [this](float, bool) { art.pose("slam", 0.99f); }});
		}
		wind("raise", 0.6f, 1);
		blow("slam", 0.4f, 0, [this] {
			hero()->shake = 7;
			for (int i = 0; i < 4; i++) ring(pos, 200, 108, 0.65f, i * 0.52f);
			for (int i = 0; i < 6; i++) { Zone* z = circle(goal_in(pos + V2::dir(TAU * i / 6) * 74), 18, 0.7f, 0.55f); z->stays = true; z->live = 4; }
		});
		add({"slam", 1.7f, "rest", [this](float, bool) { art.pose("slam", 0.99f); }});
	}
};

// ---------- 5. Sol e Lua ----------
struct Twin : Guardian {
	bool sun, alone = false;
	Twin(bool s) : Guardian(s ? "sol" : "lua", s ? "Sol, Guarda do Dia" : "Lua, Guarda da Noite", "music_reis", s ? "sol" : "lua", s ? 1400 : 1100, s ? 44 : 35, s ? 3200 : 2800, s ? 38.0f : 62.0f, s ? 12.0f : 10.0f, s ? 19.0f : 16.0f, s ? "sol" : "lua", s ? "ffd860" : "b8c4ff"), sun(s) {
		poise_max = s ? 130.0f : 80.0f;
		lights.push_back({{0, -20}, s ? Col{1.1f, 0.85f, 0.4f} : Col{0.55f, 0.62f, 1.15f}, 0.8f, 90, false, true});
	}
	bool enraged() const override { return alone; }
	float ult_at(int i) const override { return !alone ? -1.0f : i == 0 ? 2.0f : i == 1 ? 0.5f : 0.2f; }
	const char* motto() const override { return sun ? "O dia guarda a noite que perdeu." : "A noite guarda o dia que perdeu."; }        // ÚLTIMO ECLIPSE
	void special() override {
		vanish_to([this] { return middle(); }, 0.4f);
		float way = rnd() < 0.5f ? 1.0f : -1.0f, a0 = rnd(0, TAU);
		for (int i = 0; i < 26; i++) {           // três braços de luz que giram; no meio, trocam de lado
			call([this, i, way, a0] {
				look = i % 2 ? "sol" : "lua";
				float a = a0 + way * 0.21f * (i < 14 ? i : 28 - i);
				for (int k = 0; k < 3; k++) line(pos, V2::dir(a + TAU * k / 3), 230, 12, 0.72f, 0.85f)->quiet = i % 3 > 0;
				if (i % 8 == 5) ring(pos, 200, 105, 0.7f);
			});
			add({"raise", 0.19f, "warn", [this](float, bool) { art.pose("raise", 0.99f); }});
		}
		call([this] { circle(pos, 74, 0.9f, 1.3f); });
		add({"raise", 0.9f, "warn", {}});
		blow("slam", 0.3f, 0, [this] { hero()->shake = 6; ring(pos, 200, 125, 0.8f); burst(14, 100, sun ? 29 : 22, 0); });
	}
	Twin* other() const {
		for (Boss* b : world->bosses()) if (b != this && !b->dying) if (auto* t = dynamic_cast<Twin*>(b)) return t;
		return nullptr;
	}
	/// Os golpes do Sol são pesados e marcam o chão.
	void day(const std::string& a) {
		look = "sol";
		if (a == "disco") {
			walk(1.5f, 44);
			sweep("wind", 0.7f, 60, 1.1f);
			sweep("raise", 0.6f, 46, 3.2f, 1.1f, 0);
			rest(1.0f);
		} else if (a == "lancas") {
			wind("raise", 0.55f, 1);
			for (int i = 0; i < (alone ? 4 : 3); i++) {
				call([this] { V2 d = V2::dir(rnd(0, TAU)); line(hero()->pos - d * 130, d, 260, 15, 0.7f, 0.95f); });
				add({"raise", 0.38f, "warn", [this](float, bool) { art.pose("raise", 0.99f); }});
			}
			rest(1.0f);
		} else {
			wind("raise", 0.8f, 1);
			call([this] { circle(pos, 46, 0.5f, 1.2f); });
			add({"raise", 0.5f, "warn", [this](float, bool) { art.pose("raise", 0.99f); }});
			blow("slam", 0.35f, 0, [this] { hero()->shake = 4; ring(pos, 150, 110, 0.6f); fan(7, 1.6f, 130, 29, 0.55f); });
			rest(1.2f);
		}
	}
	/// Os da Lua são rápidos e vêm de longe.
	void night(const std::string& a) {
		look = "lua";
		if (a == "passo") {
			for (int i = 0; i < (alone ? 3 : 2); i++) {
				float t = i ? 0.4f : 0.55f;
				add({"wind", t, "warn", [this, t](float k, bool once) {
					if (once || k < 0.5f) { aim = to().norm(); face(aim); }
					if (once) { mark = line(pos, aim, 118, 14, t); mark->quiet = true; }
					if (mark) { mark->pos = pos; mark->dir = aim; }
					if (k >= 1) mark = nullptr;
				}});
				add({"thrust", 0.25f, "charge", [this](float, bool once) {
					if (once) sfx::play("dash", 0.1f, -3);
					push = aim * 450;
					world->fade_copy(*this);
				}});
			}
			rest(0.9f);
		} else if (a == "luas") {
			wind("cast", 0.5f);
			call([this] { fan(alone ? 7 : 5, 1.5f, 105, 22, 0.6f, 0.5f); sfx::play("magia", 0.1f, -6); });
			add({"cast", 0.35f, "warn", {}});
			call([this] { fan(alone ? 7 : 5, 1.5f, 105, 22, 0.6f, -0.5f); });
			rest(0.8f);
		} else {
			vanish_to([this] { return hero()->pos - hero()->facing * 26; }, 0.35f);
			sweep("wind", 0.42f, 42, 1.0f, 1, 80);
			sweep("wind", 0.28f, 42, 1.0f, 1, 80);
			rest(1.0f);
		}
	}
	void think() override {
		Twin* o = other();
		if (!o && !alone) {                      // ficou sem o par: absorve a luz dele
			alone = true;
			changed = true;
			look = sun ? "sol" : "lua";
			hp = std::max(hp, max_hp * 3 / 5);
			hero()->safe = std::max(hero()->safe, 0.6f);
			return;                              // e o especial começa no próximo quadro
		}
		if (o && (o->state == "warn" || o->state == "charge") && rnd() < 0.72f) {      // um de cada vez, quase sempre
			float side = sun ? 1.0f : -1.0f;
			add({"walk", 0.6f, "walk", [this, side](float, bool) {
				face(to());
				push = (to().norm().side() * side + to().norm() * (far_() > 110 ? 0.8f : -0.5f)) * (speed * 0.7f);
			}, true});
			return;
		}
		static const std::vector<std::string> D = {"disco", "lancas", "aurora"}, N = {"passo", "luas", "costas"};
		bool use_day = alone ? rnd() < 0.5f : sun;
		std::string a = pick(use_day ? D : N);
		if (use_day) day(a);
		else night(a);
	}
	void tint() override {
		Guardian::tint();
		if (flash <= 0 && stun <= 0) art.mod = alone ? Col{1.25f, 1.1f, 1.25f, 1} : WHITE;
		if (ghost) art.mod.a = 0;
	}
};

// ---------- 6. O Peregrino Cinzento ----------
struct Cinza : Guardian {
	float dodge = 0;
	bool drank = false;
	int before = 0;
	Cinza() : Guardian("peregrino", "O Peregrino Cinzento", "music_duelo", "peregrino", 860, 27, 2600, 84, 8, 10, "raio", "c8c4cc") { poise_max = 60; }
	void cut(const char* clip, float t) {
		add({clip, t, "warn", [=, this](float k, bool once) {
			if (once || k < 0.6f) { aim = to().norm(); face(aim); }
			if (once) {
				mark = world->zone(Zone::CONE, pos, 33, t, dmg, look, this);
				mark->wide = 1.0f;
				mark->quiet = true;
			}
			art.pose(clip, 0.18f * k);
			if (mark) { mark->pos = pos; mark->dir = aim; }
			if (k >= 1) mark = nullptr;
		}});
		add({clip, 0.26f, "charge", [=, this](float k, bool once) {
			if (once) sfx::play("swing", 0.1f, -4);
			art.pose(clip, 0.2f + 0.79f * k);
			push = aim * (130 * (1 - k));
		}});
	}
	void roll(V2 d) {
		add({"dash", 0.26f, "charge", [this, d](float k, bool once) {
			if (once) { away = true; sfx::play("dash", 0.1f, -8); face(d); }
			push = d * 215;
			world->fade_copy(*this);
			if (k >= 1) away = false;
		}});
	}
	void run(float t, float near_) { walk(t, near_); plan.back().clip = "run"; }
	void think() override {
		if (!drank && !casting && hp < max_hp * 0.42f) {     // ele também tem um frasco: bata para interromper
			drank = true;
			roll(-to().norm());
			call([this] { before = hp; });
			add({"cast", 1.0f, "rest", [this](float k, bool) {
				if (hp < before) { plan.clear(); return; }
				if (k >= 1) {
					hp = std::min(max_hp, hp + max_hp / 4);
					sfx::play("frasco");
					world->burst(center(), hex("f0a040"), 18);
				}
			}});
			return;
		}
		std::string a = pick(far_() > 80 ? std::vector<std::string>{"fogo", "corre", "corre"} : std::vector<std::string>{"combo", "combo", "rola", "fogo"});
		if (a == "combo" || a == "corre") {
			run(1.4f, 24);
			cut("atk1", 0.36f);
			cut("atk2", 0.24f);
			if (angry()) cut("atk1", 0.24f);
			rest(0.75f);
		} else if (a == "rola") {
			roll(to().norm().side() * (rnd() < 0.5f ? 1.0f : -1.0f));
			cut("atk1", 0.3f);
			if (angry()) cut("atk2", 0.22f);
			rest(0.7f);
		} else {
			for (int i = 0; i < (angry() ? 3 : 1); i++) {
				wind("cast", 0.34f, 1);
				call([this] { fan(1, 0, 165, 9, 0.7f); sfx::play("fire"); });
			}
			rest(0.6f);
		}
	}
	const char* motto() const override { return "Ele já passou por aqui. Antes de você."; }        // MIL PASSOS
	void special() override {
		add({"", 0.2f, "charge", [this](float, bool once) { if (once) { away = ghost = true; sfx::play("dash", 0.1f, -4); } }});
		for (int i = 0; i < 12; i++) {
			call([this, i] {
				V2 d = V2::dir(i * 2.4f + rnd(-0.3f, 0.3f)), from = hero()->pos + hero()->going * 0.25f;
				line(from - d * 120, d, 240, 12, 0.6f, 0.8f)->quiet = i % 2 > 0;
				pos = goal_in(from - d * 60);
				art.pose("dash", 0.5f);
				face(d);
				art.mod.a = 1;
				world->fade_copy(*this);
				sfx::play("swing", 0.2f, -8);
			});
			add({"", i < 6 ? 0.25f : 0.19f, "warn", {}});
		}
		add({"", 0.5f, "warn", {}});
		call([this] { pos = goal_in(hero()->pos - hero()->facing * 30); away = ghost = false; world->burst(center(), hex(blood), 20); });
		cut("atk1", 0.4f);
		cut("atk2", 0.24f);
		cut("atk1", 0.24f);
	}
	void every(float dt) override {
		dodge -= dt;
		// lê os seus golpes, como você lê os dele
		if (dodge <= 0 && stun <= 0 && !casting && hero()->swing > 0 && far_() < 40 && (state == "walk" || state == "rest") && rnd() < 0.5f) {
			dodge = 2.4f;
			plan.clear();
			spent = 0;
			first = true;
			roll((-to().norm() + to().norm().side() * rnd(-0.8f, 0.8f)).norm());
		} else if (hero()->swing > 0 && dodge <= 0) dodge = 0.4f;
	}
	void tint() override { Guardian::tint(); if (flash <= 0 && stun <= 0 && !ghost) art.mod = WHITE; }
};

// ---------- 7. Baltazar ----------
struct Baltazar : Guardian {
	int stayed = 0;
	Baltazar() : Guardian("baltazar", "Baltazar, o que Não Envelhece", "music_reis", "baltazar", 1300, 35, 5200, 40, 10, 19, "noite", "9a7cff") {
		poise_max = 100;
		lights.push_back({{0, -22}, {0.8f, 0.55f, 1.2f}, 0.9f, 100, false, true});
	}
	void away_from_hero() { vanish_to([this] { for (int i = 0; i < 20; i++) { V2 p = anywhere(26); if (p.dist(hero()->pos) > 85) return p; } return anywhere(26); }, 0.35f); }
	void think() override {
		std::vector<std::string> o = {"orbes", "estrelas", "relogio", "luneta"};
		if (far_() < 48) o.push_back("cajado");
		if (angry()) for (const char* c : {"verde", "azul", "rubra"}) o.push_back(c);
		std::string a = pick(o);
		look = "noite";
		if (a != "cajado" && (far_() < 60 ? rnd() < 0.6f : ++stayed >= 3)) { stayed = 0; away_from_hero(); }      // nem sempre foge: dá tempo de alcançar
		if (a == "cajado") {
			sweep("wind", 0.45f, 46, 1.0f);
			sweep("raise", 0.5f, 52, 3.2f, 1, 0);
			rest(0.6f);
		} else if (a == "orbes") {
			wind("cast", 0.45f);
			float t0 = rnd(0, 1);
			for (int i = 0; i < (angry() ? 5 : 4); i++) {
				call([this, i, t0] { burst(9, 80, 24, t0 + i * 0.23f, 0.5f); sfx::play("magia", 0.2f, -10); });
				add({"cast", 0.26f, "warn", {}});
			}
			rest(1.1f);
		} else if (a == "estrelas") {
			wind("raise", 0.5f);
			call([this] { rain(angry() ? 14 : 10, 16, 100, 0.8f, 0.12f, 0.8f); });
			rest(1.7f);
		} else if (a == "relogio") {             // doze ponteiros caem em ordem à sua volta
			wind("cast", 0.4f);
			call([this] {
				V2 c = hero()->pos;
				float a0 = -PI / 2;
				for (int i = 0; i < 12; i++) line(c, V2::dir(a0 + TAU * i / 12), 150, 11, 0.75f + 0.11f * i, 0.85f);
				if (angry()) hero()->slowed = 0.9f;
			});
			rest(2.0f);
		} else if (a == "luneta") {
			for (int i = 0; i < (angry() ? 4 : 3); i++) {
				add({"thrust", 0.55f, "warn", [this](float k, bool once) {
					if (once || k < 0.6f) { aim = to().norm(); face(aim); }
					if (once) mark = line(pos + V2(0, -2), aim, 230, 13, 0.55f);
					if (mark) mark->dir = aim;
					if (k >= 1) mark = nullptr;
				}});
				add({"thrust", 0.14f, "charge", {}});
			}
			rest(1.1f);
		} else if (a == "verde") {
			wind("cast", 0.4f);
			call([this] {
				look = "lodo";
				for (int i = 0; i < 7; i++) { Zone* z = circle(goal_in(i ? hero()->pos + V2::dir(rnd(0, TAU)) * rnd(25, 90) : hero()->pos), 18, 0.8f + 0.08f * i, 0.55f); z->stays = true; z->live = 4; }
			});
			rest(0.8f);
		} else if (a == "azul") {
			wind("cast", 0.4f, 1);
			call([this] {
				look = "gelo";
				for (int w = -2; w <= 2; w++) for (int i = 1; i <= 9; i++) circle(pos + V2::dir(aim.angle() + w * 0.4f) * (i * 20.0f), 12, 0.3f + 0.08f * i, 0.8f);
			});
			rest(1.1f);
		} else {
			wind("raise", 0.4f);
			call([this] { look = "fogo"; for (int i = 0; i < 3; i++) ring(pos, 190, 105, 0.65f, i * 0.6f); });
			rest(2.0f);
		}
	}
	const char* motto() const override { return "Doze badaladas. Nenhuma delas passa."; }        // MEIA-NOITE ETERNA
	void special() override {
		call([this] { look = "noite"; });
		vanish_to([this] { return middle(); }, 0.4f);
		float a0 = -PI / 2;
		for (int i = 0; i < 25; i++) {           // dois ponteiros em sentidos contrários, cada vez mais depressa
			call([this, i, a0] {
				line(pos, V2::dir(a0 + i * TAU / 24), 220, 13, 0.78f, 0.9f)->quiet = i % 2 > 0;
				line(pos, V2::dir(a0 - i * TAU / 24 * 1.5f), 220, 13, 0.78f, 0.9f)->quiet = true;
				if (i % 4 == 3) { circle(goal_in(hero()->pos), 17, 1.0f, 0.8f); sfx::play("sino", 0.02f, -14); }
			});
			add({"cast", i < 12 ? 0.27f : 0.2f, "warn", {}});
		}
		call([this] { sfx::play("sino", 0, -4); hero()->slowed = 0.6f; for (int i = 0; i < 4; i++) ring(pos, 210, 104, 0.7f, 0.4f + i * 0.5f); });
		add({"raise", 1.6f, "warn", {}});
	}
	void second_wind() override {
		roar("cast");
		call([this] { story::shout("Chega! Eu ainda tenho quatro chamas e todo o tempo do mundo."); look = "noite"; circle(pos, 80, 0.9f, 1.2f); });
		rest(1.2f);
	}
};

// ---------- 8. A Noite Sem Fim ----------
struct Noite : Guardian {
	int phase = 1;
	bool over = false;
	Noite() : Guardian("noite", "A Noite Sem Fim", "music_noite", "noite", 3300, 42, 9000, 26, 22, 38, "noite", "8a5cff") {
		poise_max = 190;
		shade = 50;
		lights.push_back({{0, -44}, {0.65f, 0.5f, 1.3f}, 1.3f, 150, false, true});
	}
	bool enraged() const override { return hp <= max_hp * 0.62f; }
	float ult_at(int i) const override { return i == 0 ? 0.8f : i == 1 ? 0.5f : 0.18f; }
	const char* motto() const override { return "Fique. Só mais um pouco."; }        // O FIM DE TODAS AS LUZES
	void special() override {
		vanish_to([this] { return middle(); }, 0.5f);
		call([this] {
			pull = 6.2f;
			Zone* z = circle(pos, 34, 1.0f, 0.5f);
			z->stays = true;
			z->live = 5.2f;
			sfx::play("lamento", 0, -3);
		});
		add({"cast", 0.9f, "warn", {}});
		for (int i = 0; i < 14; i++) {
			call([this, i] {
				burst(7, 80, 26, i * 0.23f, 0.5f);
				if (i % 5 == 2) for (int k = 0; k < 4; k++) line(pos, V2::dir(i * 0.4f + TAU * k / 4), 210, 14, 0.9f, 0.85f);
				if (i % 5 == 4) ring(pos, 200, 100, 0.65f);
			});
			add({"cast", 0.36f, "warn", {}});
		}
		call([this] { circle(pos, 88, 1.0f, 1.3f); });
		add({"raise", 1.0f, "warn", {}});
		blow("slam", 0.4f, 0, [this] { hero()->shake = 8; world->wave(center(), 1.6f); for (int i = 0; i < 3; i++) ring(pos, 215, 112, 0.7f, i * 0.5f); });
	}
	void hands() {
		walk(1.7f, 62);
		sweep("wind", 0.78f, 92, 0.9f, 1, 40);
		sweep("wind", 0.52f, 92, 0.9f, 1, 40);
	}
	void think() override {
		if (phase == 2 && hp <= max_hp * 0.27f) {
			phase = 3;
			roar("stun");
			call([this] { story::shout("Por que ninguém nunca fica?"); });
			rest(0.8f);
			return;
		}
		std::vector<std::string> o = {"maos", "queda", "chuva", "espiral"};
		if (phase >= 2) { o.push_back("cruz"); if (helpers() < 1 && phase == 2) o.push_back("sombras"); }
		if (phase == 3) o = {"choro", "cruz", "espiral", "chuva", "choro"};
		std::string a = pick(o);
		if (a == "maos") {
			hands();
			rest(1.1f);
		} else if (a == "queda") {
			for (int i = 0; i < (phase > 1 ? 3 : 2); i++) {
				float t = i ? 0.62f : 0.85f;
				add({"raise", t, "warn", [this, t](float k, bool once) {
					if (once) mark = circle(hero()->pos, 40, t, 1.15f);
					if (k < 0.6f) { aim = to().norm(); face(aim); if (mark) mark->pos = hero()->pos; }
					if (k >= 1) mark = nullptr;
				}});
				blow("slam", 0.28f, 0, [this] { hero()->shake = 4; });
			}
			call([this] { ring(pos, 200, 110, 0.6f); });
			rest(1.3f);
		} else if (a == "chuva") {
			wind("raise", 0.6f, 1);
			call([this] { rain(phase == 1 ? 12 : 17, 16, 115, 0.8f, 0.1f, 0.75f); });
			rest(1.8f);
		} else if (a == "espiral") {
			wind("cast", 0.55f, 1);
			float t0 = rnd(0, 1), way = rnd() < 0.5f ? 1.0f : -1.0f;
			for (int i = 0; i < (phase == 1 ? 7 : 9); i++) {
				call([this, i, t0, way] { burst(8, 82, 26, t0 + way * i * 0.2f, 0.5f); });
				add({"cast", 0.2f, "warn", {}});
			}
			rest(1.2f);
		} else if (a == "cruz") {
			vanish_to([this] { return V2(room.x + room.w / 2, room.y + room.h / 2 + 16); }, 0.5f);
			for (int i = 0; i < (phase == 2 ? 3 : 4); i++) {
				call([this, i] { for (int k = 0; k < 6; k++) line(pos, V2::dir(i * PI / 6 + TAU * k / 6), 200, 15, 0.78f, 0.9f); });
				add({"cast", 0.7f, "warn", {}});
			}
			rest(1.4f);
		} else if (a == "sombras") {
			roar("cast");
			call([this] { summon("sombra", 2); });
			rest(0.8f);
		} else {                                 // cada soluço abre um anel: role através dele
			vanish_to([this] { return V2(room.x + room.w / 2, room.y + room.h / 2 + 16); }, 0.5f);
			call([this] { sfx::play("lamento", 0, -2); for (int i = 0; i < 5; i++) ring(pos, 210, 100, 0.7f, 0.3f + i * 0.72f); });
			add({"stun", 3.6f, "warn", {}, true});
			rest(1.3f);
		}
	}
	void every(float dt) override {
		float want = phase == 1 ? 0.15f : phase == 2 ? 0.72f : 0.42f;
		world->gloom = toward(world->gloom, over ? 0.0f : want, dt * 0.4f);
		if (rnd() < dt * 9) world->stardust(center() + V2(rnd(-24, 24), rnd(-20, 30)), 1, 3, {0, -5});
	}
	void second_wind() override {
		phase = 2;
		roar("cast");
		call([this] { story::shout("Apaguem tudo. No escuro, ninguém vê quem falta."); ring(pos, 210, 110); });
		rest(1.4f);
	}
	/// Ela não morre: cai de joelhos, e a escolha é sua.
	bool last_breath() override {
		if (over) return true;
		over = true;
		hp = 1;
		awake = false;
		broken();
		plan.clear();
		away = true;
		for (Foe* f : world->foes()) if (f != this) f->vanish();
		for (Shot* s : world->shots()) s->pop();
		for (Zone* z : world->zones()) z->gone = true;
		hero()->safe = 99;
		world->wave(center(), 1.6f);
		story::face_death(id);
		return true;
	}
	void update(float dt) override {
		if (over) {
			art.at = {};
			art.loop("stun", dt, 0.5f);
			art.mod = WHITE;
			world->gloom = toward(world->gloom, 0, dt * 0.5f);
			return;
		}
		Guardian::update(dt);
	}
};
}  // namespace

std::unique_ptr<Boss> make_boss(const std::string& id) {
	if (id == "rei") return std::make_unique<King>();
	if (id == "lodo") return std::make_unique<Lodo>();
	if (id == "ossario") return std::make_unique<Ossario>();
	if (id == "neva") return std::make_unique<Neva>();
	if (id == "fole") return std::make_unique<Fole>();
	if (id == "sol" || id == "lua") return std::make_unique<Twin>(id == "sol");
	if (id == "peregrino") return std::make_unique<Cinza>();
	if (id == "baltazar") return std::make_unique<Baltazar>();
	if (id == "noite") return std::make_unique<Noite>();
	return nullptr;
}

const std::vector<BossInfo>& boss_list() {
	static const std::vector<BossInfo> all = {
		{"rei", "Rei Sombrio", "caverna", "30,10"}, {"lodo", "Lodo", "brejo", "10,20"}, {"ossario", "Ossário", "catacumba", "29,34"}, {"neva", "Neva", "mosteiro", "25,17"},
		{"peregrino", "Peregrino Cinzento", "mosteiro", "15,36"}, {"fole", "Fole", "forja", "35,36"}, {"solelua", "Sol e Lua", "cidadela", "30,17"},
		{"baltazar", "Baltazar", "observatorio", "17,17"}, {"noite", "A Noite", "vazio", "50,16"}};
	return all;
}
