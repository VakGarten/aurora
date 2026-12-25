#pragma once
// O mapa e tudo o que vive nele.
#include "dados.h"
#include "video.h"

constexpr float T = 16;          // tamanho de um bloco

struct Sprite {
	Tex* tex = nullptr;
	Rect src;                    // recorte, em pixels da imagem
	V2 foot;                     // ponto do recorte que fica na posição, em pixels
	V2 at;                       // deslocamento em relação ao dono
	float scale = 0.5f, rot = 0;
	bool flip = false, glow = false, sky = false;   // sky: só a silhueta, cheia de estrelas
	Col mod;
	float sway = 0;              // balanço do vento, em pixels
	float fat = 0, tilt = 0;     // mola: achatado (+) ou esticado (-); inclinado para um lado
	void cell(Tex* t, int cols, int i);          // quadro "i" de uma tira; o pé fica no centro
};

/// Sprite animado: uma linha por animação e direção (0 baixo, 1 cima, 2 lado).
struct Anim : Sprite {
	struct Clip { const char* name; int row, frames; float fps; };
	struct Sheet { const char* id; int cell, foot, dirs; std::vector<Clip> clips; };
	const Sheet* sheet = nullptr;
	std::string now = "idle";
	int dir = 0;
	float clock = 0;
	void setup(const std::string& id);
	void face(V2 d);
	int loop(const char* name, float dt, float speed = 1);
	int pose(const char* name, float k);         // k de 0 a 1
private:
	const Clip& clip(const std::string& n) const;
	void apply(int f);
};

struct Light {
	V2 at;
	Col color;
	float energy, reach;
	bool cast, flicker;
	float phase = 0;
	std::vector<float> walls;                    // só para focos parados com sombra
	bool measured = false;
	V2i cell{-1, -1};                            // bloco que segura este foco
};

struct World;
struct Player;
struct Foe;

/// Qualquer coisa que tem lugar no mapa. É desenhada na ordem do pé (y).
struct Thing {
	World* world = nullptr;
	V2 pos;
	Anim art;
	std::vector<Light> lights;
	float shade = 0, shade_long = 1;             // largura da sombra de contato (0 = sem sombra)
	float bump = 0;                              // desempate na ordem de desenho
	float wade = 0;                              // quanto do corpo está dentro do líquido, em unidades
	bool gone = false, hidden = false;
	std::string kind;
	V2i cell{-1, -1};                            // objeto parado: o bloco dele
	virtual ~Thing() = default;
	virtual void update(float) {}
	virtual void idle(float) {}                  // continua com o jogo pausado
	virtual Foe* foe() { return nullptr; }
	virtual V2 center() const { return pos + V2(0, -8); }
	/// Balança como gelatina: "squash" achata (ou estica, se negativo) e "lean" inclina. Volta sozinho.
	void jolt(float squash, float lean = 0) { fat_v += squash * 22; tilt_v += lean * 22; }
	void spring(float dt);
	float fat_v = 0, tilt_v = 0;
};

/// Quem apanha: inimigos comuns e o chefe.
struct Foe : Thing {
	float radius = 7;
	float size() const;                          // raio que vale nos acertos: o do corpo vezes o do console
	bool dying = false;
	Foe* foe() override { return dying ? nullptr : this; }
	virtual void hurt(int damage, V2 from) = 0;
	virtual void vanish() = 0;
	virtual void slay() { hurt(99999, center()); }
	float chill = 0;                             // frio da Geada: deixa lento
	float haste = 1;                             // ritmo dele e das marcas que ele deixa no chão
	virtual void stagger(float) {}               // abalo na postura (só chefes)
};

/// Morador, baú, fogueira, alavanca ou portão: algo com quem se interage pela tecla E.
struct Spot : Thing {
	bool active = true, talking = false, chest = false;
	Rect body;                                   // vazio = não bloqueia
	std::string key;                             // baú, fogueira e pedra: "mapa:coluna,linha"
	std::string what;                            // porta: o que abre; altar: qual chama; passagem: o recado
	float up = 24;                               // altura do [E]
	V2 inside;                                   // névoa: onde o herói aparece do outro lado
	void idle(float dt) override;
	void open_lid();
};

/// Fogo animado: fogueiras, braseiros e as chamas do santuário.
struct Flame : Thing {
	float t = rnd(0, 8), size = 1;
	Flame(V2 p, const char* art, float scale, Col tint, Col light, float reach);
	void idle(float dt) override;
	void light_up(float k) { size = k; }
	Col glow;
};

/// Marca no chão que avisa onde o golpe vai cair, e depois acerta.
struct Zone : Thing {
	enum Shape { CIRCLE, LINE, CONE, RING } shape = CIRCLE;
	float r = 20, wide = 8;                      // raio (ou comprimento); largura da linha, ou metade do ângulo do cone
	V2 dir{1, 0};
	float warn = 0.7f, live = 0.12f, age = 0;    // aviso; tempo em que machuca
	float pace = 1;                              // ritmo do dono na hora em que foi criada
	float grow = 0;                              // RING: velocidade com que o anel abre
	int damage = 5;
	std::string look = "raio";                   // cor, partículas e som
	bool struck = false, quiet = false, stays = false;   // stays: fica no chão machucando (poças)
	const Foe* owner = nullptr;                  // some se o dono morrer
	std::function<void()> then;                  // roda na hora do golpe
	void update(float dt) override;
	bool covers(V2 p, float pad = 0) const;
	Sprite edge;                                 // o contorno; art é o miolo que vai enchendo
private:
	float drawn = -1;                            // raio do desenho atual
	void shape_now();
};

struct Shot : Thing {
	V2 vel;
	int damage = 1, frame = 9;
	bool friendly = false;
	float life = 2.2f, trail = 0;
	float home = 0, bend = 0, slow = 0;          // persegue o herói; faz curva; freia
	std::string puddle;                          // deixa uma poça onde cai
	void update(float dt) override;
	void pop();
};

/// Meia-lua de luz da Quebra-Mundos: atravessa tudo e quebra o que tocar.
struct Slash : Thing {
	V2 vel;
	float age = 0;
	std::vector<Foe*> hits;
	void update(float dt) override;
};

struct Pickup : Thing {
	float age = 0, z = 0, vz = 0, pull = 0;       // pula do chão, quica e depois é puxado pelo herói
	V2 vel;
	void update(float dt) override;
private:
	void collect();
};

struct Player : Thing {
	V2 facing{0, 1}, knock, dash_dir{0, 1};
	V2 going;                                    // velocidade média: os inimigos miram por ela
	V2 drag;                                     // força que puxa o herói neste quadro (chefes)
	float swing = 0, combo_time = 0, dash = 0, dash_wait = 0, ghost = 0, cast = 0, flinch = 0, safe = 0, shake = 0, dead_time = 0;
	int combo = 0, step_frame = -1;
	bool queued = false, dead = false, thrown = false, cosmic = false;
	std::string held;                            // desenho atual: muda com a arma
	float phases[3] = {0.09f, 0.145f, 0.105f};
	float dust = 0, breath = 0, toxin = 0, resist = 0, sick = 0, swing_total = 0.34f, slowed = 0;   // espera do fôlego; veneno acumulado; relógio do veneno
	std::vector<Thing*> swing_hits;
	Player();
	V2 center() const override { return pos + V2(0, -9); }
	void update(float dt) override;
	void hurt(int damage, V2 from);
	void poison(float amount);                   // enche a barra de veneno
	bool spend(float stamina);                   // gasta fôlego; falso se não havia nenhum
	float reach() const;                         // até onde o golpe chega
	static float effort();                       // fôlego de um golpe com a arma atual
	static void swing_phases(float (&t)[3]);     // duração do preparo, do corte e do retorno
	bool cutting() const { int f = swing_frame(); return f >= 2 && f <= 5; }
	bool in_arc(V2 p, float r) const;
private:
	void timers(float dt);
	void swamp(float dt);
	void actions(V2 in);
	void start_swing();
	int swing_frame() const;
	void strike();
	void animate(V2 in, float dt);
	void hold_sword(float dt);                   // troca de roupa e brilho da Quebra-Mundos
};

struct Enemy : Foe {
	enum Style { SLIME, BAT, BONES, MELEE, ARCHER, CASTER, LEAPER, WOLF, BREATH, EYE, BLINK };
	struct Kind {
		const char *id, *art; int hp, dmg, souls; float speed; const char* color; Style style = SLIME;
		float reach = 20, wind = 0.5f, rest = 0.9f, sight = 125;   // alcance do golpe, aviso, descanso e visão
		int hits = 1; bool heavy = false, shield = false, flies = false;  // golpes seguidos; não se abala; defende de frente; atravessa tudo
		const char* drop = ""; float luck = 0;
	};
	static const std::vector<Kind>& kinds();
	const Kind* data;
	int hp;
	V2 knock, move, home;
	float flash = 0, time, wait, act = 0, dead_time = 0;
	bool thrown = false;
	int left = 0;                                // golpes que faltam na sequência
	std::string state = "walk";
	V2 aim;
	// o que ele sabe do herói
	V2 look{0, 1}, last_seen, stroll;            // para onde olha; onde viu o herói por último; passeio
	bool visible = false, hunting = false;       // está vendo agora; está atrás dele
	float notice = 0, lost = 0, search = 0, stroll_wait = 0;   // quanto já percebeu; há quanto tempo perdeu de vista; ainda procurando
	float sight() const;                         // até onde enxerga
	static constexpr float CONE = 0.45f;         // cosseno da metade do campo de visão (uns 63 graus para cada lado)
	void alert(V2 where, bool loud = true);      // percebeu, ou foi avisado por outro
	Enemy(const std::string& kind, V2 p);
	V2 center() const override;
	void update(float dt) override;
	void hurt(int damage, V2 from) override;
	void vanish() override;
private:
	void watch(float dt);                        // olhos e memória
	void bounce(V2 want, V2 was);                // foi jogado contra a parede
	float wind() const, rest() const, speed() const;   // da tabela, já com a dificuldade
	int harm() const;
	void wander();
	V2 pl_lead(float s) const;
	float slam = 0;                              // força do último golpe, para o choque na parede
	void slime(V2 to, bool sees, float dt);
	void bat(V2 to, bool sees, float dt);
	void skeleton(V2 to, bool sees, float dt);
	void fighter(V2 to, bool sees, float dt);    // todos os inimigos do segundo ato
	void attack(V2 to);
	void die();
};

/// O que todo chefe tem. As lutas ficam em chefes.cpp; as cutscenes dos golpes especiais, em especial.cpp.
struct Boss : Foe {
	std::string id, name, song;                  // id também é o feito que a vitória registra
	int max_hp = 220, hp = 220, souls = 600, blasts = 0;
	bool awake = false, away = false;            // away: no ar ou sumido, nada acerta
	Rect room;                                   // a arena
	std::string state = "walk";                  // walk, warn, charge, rest ou stun
	float timer = 1.2f, flash = 0, dead_time = 0, tall = 16;
	float ghost = 1;
	float poise = 0, poise_max = 100, stun = 0;  // abalo acumulado; atordoado por quanto tempo
	V2 center() const override { return pos + V2(0, -tall); }
	virtual bool enraged() const { return hp <= max_hp / 2; }
	virtual void wake();
	virtual bool show() { return false; }        // usa o golpe especial agora (console)
	void hurt(int damage, V2 from) override;
	void stagger(float amount) override;
	void vanish() override {}
	void keep_inside(float margin);
protected:
	bool falling(float dt, const char* color);   // a queda, igual para todos; verdadeiro enquanto cai
	virtual void broken() {}                     // a postura quebrou
	virtual bool last_breath() { return false; } // verdadeiro: ainda não acabou
	friend struct World;
};

/// Cria o chefe pelo nome usado nos mapas. Nulo se não existir.
std::unique_ptr<Boss> make_boss(const std::string& id);
struct BossInfo { std::string id, nome, mapa, porta; };   // porta: onde o console deixa você
const std::vector<BossInfo>& boss_list();

struct Spark {
	V2 pos, vel;
	float life, total, size, gravity;
	Col from, to;
	bool glow;
};
struct Emitter {
	V2 pos, box;
	float rate, life, vmin, vmax, smin, smax, spread, due = 0;
	V2 dir;
	Col from, to;
	bool glow;
	V2i cell{-1, -1};
	bool follow = false;                         // acompanha a câmera
};
/// Pedaço de uma barreira quebrada, com o próprio desenho dela.
struct Chunk {
	Tex* tex;
	Rect src;
	V2 pos, vel;                                 // no chão
	float z, vz, rot, spin, life;
	bool flip;
	Col color = WHITE;
};
struct Popup { V2 pos; std::string text; Col color; float age; float side = 0; };

struct World {
	const MapInfo* info = nullptr;
	V2i size;
	Player* player = nullptr;
	Boss* boss = nullptr;                        // o chefe da luta atual, ou o primeiro do mapa
	Rect boss_room;
	float gloom = 0;                             // escuridão extra que um chefe pode trazer, de 0 a 1
	Spot* target = nullptr;
	bool leaving = false;
	V2 cam;                                      // centro da câmera, já suavizado
	V2 kick;                                     // tranco da câmera na direção de um golpe

	World(const std::string& id, const std::string& arrival);
	~World();
	void update(float dt);
	void ambient(float dt);                      // luzes, partículas e moradores: anda mesmo pausado
	void draw();
	void draw_boxes(V2 cam);                     // comando "hitbox"
	void draw_sight(V2 cam);                     // comando "visao"

	bool blocks_shot(V2 p) const;
	bool walkable(V2 p) const;
	/// Dá para ver de "a" até "b"? Paredes, árvores, casas e portas tapam.
	bool clear(V2 a, V2 b) const;
	/// Anda e desliza nas paredes. Devolve se encostou em alguma.
	bool slide(V2& pos, V2 move, V2 at, float radius, bool over_water = false) const;
	bool is_water(V2 p) const;
	void unstick();                              // tira o herói de dentro de uma parede ou da água
	bool try_interact();
	void set_gate(bool closed);
	Enemy* add_enemy(const std::string& kind, V2 p);
	Shot* shoot(V2 p, V2 vel, int damage, bool friendly, int frame);
	Zone* zone(Zone::Shape s, V2 p, float r, float warn, int damage, const std::string& look, const Foe* owner = nullptr);
	void soul(V2 p, int n);                      // almas que voam até o herói
	bool in_danger(V2 p, float soon) const;      // algum golpe vai cair aqui logo?
	bool reveal(V2 p);                           // bateu em uma parede falsa?
	void open_doors(char letter, bool loud = true);
	void light_flame(const std::string& which);  // chama devolvida ao altar
	void drop_lost();                            // as almas da última queda
	void found_lost() { for (auto& e : emitters) if (e.cell == V2i{-9, -9}) e.rate = 0; }
	void clear_fog(Rect room);
	void open_way(char letter);
	Flame* fire(V2 p, const char* art, float scale, Col tint, Col light, float reach);
	void drop(const std::string& kind, V2 p);
	void popup(const std::string& t, V2 p, Col c);
	void burst(V2 p, Col c, int n = 10, V2 dir = {});
	void debris(V2 p, Col c, int n, V2 dir = {});       // pedacinhos que voam, quicam e ficam um pouco no chão
	void swipe(V2 c, V2 aim, float r, float half, float k, Col col);   // rastro de um golpe em arco, no ponto k de 0 a 1
	void hack(V2 c, V2 aim, float r);                   // o golpe do herói no cenário: corta mato e quebra barris
	void fade_copy(const Thing& t);              // rastro da esquiva
	void wave(V2 p, float force);                // onda de choque na tela
	void boss_defeated(Boss* b);
	/// Quebra a barreira do bloco (a casa inteira, se for uma casa). "quiet" some sem estilhaços.
	bool shatter(V2i c, V2 push, bool quiet = false);
	void shatter_view();                         // tudo o que está na tela, de uma vez
	void slash(V2 p, V2 dir);
	void stardust(V2 p, int n, float spread, V2 drift = {0, -8});
	V2 scar_at;
	float scar = 0;                              // rachadura no chão, até sair do mapa
	std::vector<Foe*> foes();
	std::vector<Shot*> shots();
	std::vector<Spot*> spots();
	std::vector<Boss*> bosses(bool awake_only = false);
	std::vector<Zone*> zones();
	Spot* spot(const std::string& kind);
	std::string cell_key(V2i c) const { return format("%s:%d,%d", info->id.c_str(), c.x, c.y); }
	V2 find(char letter) const;                  // posição da primeira letra do mapa
	void snap_camera();
	V2 hold(V2 at) const;                        // a câmera mais perto de "at" que não sai do mapa

private:
	struct Tall { size_t still; Rect area; };
	struct Copy { Thing t; float life, total = 0.25f, alpha = 0.45f; };
	std::vector<std::string> ground, under;      // o que bloqueia; o que se vê no chão
	std::string floor_, path_, arena_, tiles_;   // desenhos deste lugar
	std::map<V2i, char> exits;
	std::vector<V2i> gates, fogs;
	std::string arte;                            // "_brejo"; vazio no primeiro ato
	std::vector<Thing> stills;                   // objetos parados
	std::vector<Tall> tall;                      // somem quando o herói passa atrás
	std::vector<std::unique_ptr<Thing>> things, fresh;
	std::vector<Copy> copies;
	std::vector<Light> lamps;
	std::vector<V2> torches;
	std::vector<Rect> occluders;
	std::vector<Emitter> emitters;
	std::vector<Spark> sparks;
	std::vector<Popup> popups;
	std::vector<Chunk> chunks;
	bool broken = false;                         // o terreno mudou neste quadro
	void physics(float dt);                      // molas, mato que se dobra, corpos que se empurram
	float crash_wait = 0;
	Tex* mask = nullptr;
	float time = 0, wave_age = 9, wave_force = 0;
	V2 wave_at;

	char at(V2i c) const { return c.x < 0 || c.y < 0 || c.x >= size.x || c.y >= size.y ? 0 : ground[c.y][c.x]; }
	void read_ground();
	void read_things();
	void dress_deep(V2i c);
	void draw_fog(Rect view);
	void make_mask();
	struct Portal { int kind = -1, n = 1, k = 0; };
	char wall_at(V2i c) const;
	Portal portal(V2i c) const;
	bool is_front(V2i c) const;
	int wall_mask(V2i c) const;
	bool has_cap(V2i c) const;                   // tem chão atrás: ganha topo
	bool behind_wall(V2i c) const;               // chão que o topo da parede de baixo tapa em parte
	void lift(V2i c, size_t still, size_t lamp, size_t emitter);
	void draw_cap(V2i c, Tex* tiles);
	int wall_ornament(V2i c) const;
	int floor_mark(V2i c) const;
	void adorn(V2i c);
	int wall_tile(V2i c) const;                  // quadro em tiles.png ou -1
	V2i house_origin(V2i c) const;
	Thing& prop(const char* art, Rect src, V2 foot, V2 p);
	void dress(V2i c);
	void make_occluders();
	void rebuild();
	void crumble(const Thing& t, V2 push);
	void lamp(V2 p, Col c, float energy, float reach, bool cast, bool flicker);
	void spawn(char c, V2i cell);
	void place(const std::string& what, V2i cell);   // "inimigo:lobo", "coisa:5", "fogueira"...
	Rect arena(V2i c) const;                     // o piso de chefe em volta deste bloco
	V2i arrive(char letter) const;               // bloco de chegada ao lado de uma passagem

	template <class X> X* add(std::unique_ptr<X> t) { t->world = this; X* p = t.get(); fresh.push_back(std::move(t)); return p; }
	void settle();
	void measure(Light& l, V2 p) const;
	V2 shadow_dir(V2 p) const;
	void draw_sprite(Batch& b, const Thing& t, bool reflect);
	void draw_shadow(const Thing& t, V2 dir);
};
