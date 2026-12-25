#include "historia.h"
#include "entrada.h"
#include "hud.h"
#include "jogo.h"
#include "som.h"

namespace story {
std::unique_ptr<World> world;
bool playing = false, busy = false, paused = false, quit = false;
float real_dt = 0, stop = 0, lock_left = 0;
static const std::string HERO = "Peregrino", ELDER = "Ancião Baltazar", ZILDA = "Mercadora Zilda", IRIS = "Guarda Íris", KING = "Rei Sombrio", LUZIA = "Luzia", TOME = "Tomé", BENTO = "Bento",
	CINZA = "Peregrino Cinzento", TRAITOR = "Baltazar", NIGHT = "A Noite", SUN = "Sol", MOON = "Lua";

bool free() { return playing && !busy && !paused && hud.mode == Hud::NONE; }
void lock() { lock_left = 0.2f; }
bool locked() { return lock_left > 0; }
void hitstop(float s) { stop = std::max(stop, s); }

static Task<void> title();

static void load(const std::string& map, const std::string& at) {
	world.reset();
	world = std::make_unique<World>(map, at);
}

static Task<void> start(std::string map, std::string at) {
	busy = paused = true;
	co_await hud.fade(1);
	game.map_id = map;
	game.arrival = at;
	load(map, at);
	hud.bars = true;
	co_await hud.fade(0);
	paused = busy = false;
}

static Task<void> nightfall();

static Lines opening() {
	return {
		"Há três noites, o Cristal da Aurora foi roubado. Desde então, o sol não nasce direito.",
		{HERO, "Esse frio não é natural... O ancião deve saber de algo.", true},
		{HERO, "A casa dele fica à esquerda, no alto da vila. É só chegar perto e falar [E]."}};
}

static Task<void> title() {
	playing = false;
	sfx::hush(false);
	busy = false;
	game.new_game();
	load("vila", "P");
	world->player->hidden = true;
	hud.bars = false;
	Options opts = {"Novo jogo", "Controles", "Sair"};
	if (game.has_save()) opts.insert(opts.begin(), "Continuar");
	std::string choice = "Controles";
	while (choice == "Controles") {
		int i = co_await hud.menu("", "", opts, 0.45f);
		choice = opts[i];
		if (choice == "Controles") co_await hud.show_keys();
	}
	if (choice == "Sair") {
		quit = true;
		co_return;
	}
	if (choice == "Continuar" && !game.load()) game.new_game();
	co_await start(game.map_id, game.arrival);
	playing = true;
	if (game.quest >= 3 && !game.did("noite_caiu")) co_await nightfall();        // jogo salvo antes do segundo ato existir
	if (choice == "Novo jogo") co_await hud.say("", opening());
}

static Task<void> again(bool back) {
	busy = paused = true;
	co_await hud.fade(1);
	if (!back || !game.load()) game.new_game();
	admin = {};
	video::on = {};
	co_await start(game.map_id, game.arrival);
	game.save();
	if (back) {
		hud.toast("De volta ao jogo de antes");
		if (game.quest >= 3 && !game.did("noite_caiu")) co_await nightfall();
	} else co_await hud.say("", opening());
}
bool restart(bool back) {
	if (busy) return false;
	game.save();
	if (!(back ? game.swap_copy() : game.keep_copy())) return false;
	co::spawn(again(back));
	return true;
}

void begin() { co::spawn(title()); }

static Task<void> travel_to(std::string map, std::string at) {
	std::string from = game.map_id;
	co_await start(map, at);
	game.save();
	if (from != map) hud.banner(world->info->nome, hex("f0ce76"));
}
void travel(const std::string& map, const std::string& at) { if (!busy) co::spawn(travel_to(map, at)); }

static Task<void> pause() {
	busy = true;
	int pick = 2;
	while (pick == 2) {
		Options o = {"Continuar", "Inventário", "Controles", "Salvar", "Sair para o título"};
		pick = co_await hud.menu("Pausa", "Objetivo: " + game.objective(), o, 0.8f);
		if (pick == 2) co_await hud.show_keys();
	}
	busy = false;
	if (pick == 4) {
		co_await title();
		co_return;
	}
	if (pick == 1) {
		co_await hud.open_bag();
		co_return;
	}
	if (pick == 3) {
		game.save();
		hud.toast("Jogo salvo");
	}
	paused = false;
}

void update() {
	lock_left -= real_dt;
	stop -= real_dt;
	if (!free() || locked() || !world || world->player->dead) return;
	if (input::pressed(PAUSE)) co::spawn(pause());
	else if (input::pressed(BAG_KEY)) co::spawn(hud.open_bag());
}

/// As almas ficam onde você caiu. Se cair de novo antes de buscá-las, elas somem.
static Task<void> died() {
	busy = true;
	game.deaths++;
	game.lost = game.souls;
	game.souls = 0;
	game.lost_map = game.map_id;
	game.lost_at = world->player->pos;
	for (Boss* b : world->bosses(true))
		for (Spot* s : world->spots())
			if (s->kind == "nevoa" && b->room.has(s->inside) && b->room.has(game.lost_at)) game.lost_at = s->pos + (s->pos - s->inside).norm() * 20;   // do lado de fora da névoa
	sfx::hush(true);
	sfx::play("morte", 0, -2);
	co_await hud.death(game.lost);
	sfx::hush(false);
	game.refill();
	if (!game.fire_map.empty()) {
		game.map_id = game.fire_map;
		game.arrival = game.fire_at;
	}
	co_await start(game.map_id, game.arrival);
	game.save();
}
void player_died() { co::spawn(died()); }

void shout(const std::string& text) {
	Boss* b = world ? world->boss : nullptr;
	hud.shout(b ? b->name : "", text);
}

static Task<void> meet_boss() {
	Lines l = {
		"Mais um que veio buscar a manhã...",
		{HERO, "Devolva o Cristal. A vila está morrendo de frio.", true},
		{KING, "A noite é a única coisa que nunca me abandonou. Ajoelhe-se... ou junte-se a ela!", true}};
	co_await hud.say(KING, l);
}
static Task<void> meet(std::string id) {
	while (!free()) co_await Delay{0.05f};                // se a Quebra-Mundos estiver em cena, a conversa espera
	if (world->bosses(true).empty() || world->boss->dying) co_return;
	if (id == "lodo") {
		Lines l = {
			"A água do fosso para de se mexer. Alguma coisa muito grande acabou de prender a respiração.",
			{"Lodo", "...fome... flor... fome... FOME...", true},
			{HERO, "Tem uma luz verde dentro da barriga dele.", true}};
		co_await hud.say("", l);
	} else if (id == "ossario") {
		Lines l = {
			"Falta um.",
			"Contei mil e doze reis, rainhas e pajens. Deitei cada um. Fechei os olhos de cada um. E sempre falta um.",
			{HERO, "Eu não morri.", true},
			{"Ossário", "Isso se resolve.", true}};
		co_await hud.say("Ossário", l);
	} else if (id == "neva") {
		Lines l = {
			"Botas de couro. Coração rápido. Uma espada que range na bainha.",
			"Você é o quinto a subir esta escada. Os outros quatro estão lá fora, com nome na pedra.",
			{HERO, "Só preciso da chama azul.", true},
			{"Neva", "Eu furei os meus olhos para não ver o último pôr do sol. Acha que vou entregar o pouco que sobrou dele?", true}};
		co_await hud.say("Neva", l);
	} else if (id == "fole") {
		Lines l = {
			"O gigante não olha para você. Ele martela uma corrente. A outra ponta está presa no próprio pescoço.",
			{"Fole", "Encomenda... só com... hora marcada."},
			{HERO, "Quem prendeu você aqui?", true},
			{"Fole", "Eu. Se eu parar... o fogo para. Se o fogo parar... ela sobe. SAIA DA MINHA OFICINA!", true}};
		co_await hud.say("", l);
	} else if (id == "sol" || id == "lua") {
		Lines l = {
			{SUN, "Alto. O dia ainda não terminou."},
			{MOON, "Alto. A noite ainda não começou."},
			{HERO, "Baltazar passou por aqui?", true},
			{SUN, "O senhor astrônomo tem passe livre. Ele prometeu nos avisar quando for a hora de trocar a guarda."},
			{HERO, "Há quanto tempo ele prometeu isso?"},
			{MOON, "...Hoje de manhã.", true},
			{SUN, "...Sempre é hoje de manhã.", true}};
		co_await hud.say(SUN, l);
	} else if (id == "peregrino") {
		Lines l = {
			"Devagar. A neve daqui guarda quem cai nela.",
			"Eu fui o quarto que Baltazar mandou. Cheguei até a porta e entendi tudo. Então fiquei, para que não houvesse um quinto.",
			{HERO, "Eu não vim por ele. Não mais.", true},
			"...Essa espada enferrujada. Onde você arranjou essa espada?",
			{HERO, "Era do meu avô.", true},
			{CINZA, "Então me vença depressa. Não quero ter tempo de reconhecer o seu rosto.", true}};
		co_await hud.say(CINZA, l);
	} else if (id == "baltazar") {
		Lines l = {
			"Você demorou! Eu já não tenho joelhos para escadas, então esperei. É o que faço de melhor.",
			{HERO, "Você disse que o Rei tinha roubado a manhã.", true},
			"E você não perguntou nada. Os outros quatro também não. É o que mais gosto em heróis.",
			"O Cristal me rende uns vinte anos de cada vez. Mas as quatro chamas juntas... Com elas eu não morro nunca mais. E você teve a gentileza de reunir as três que faltavam.",
			{HERO, "O mundo inteiro está no escuro!", true},
			{TRAITOR, "E que preço tem uma noite, se ninguém acordar para reclamar?", true}};
		co_await hud.say(TRAITOR, l);
	} else if (id == "noite") {
		Lines l = {
			"Você não é ela.",
			"Todo mundo que desce traz cheiro de sol na roupa. Por um segundo eu sempre acho que é ela.",
			{HERO, "Quem?"},
			"Minha irmã. Ela disse que voltava antes do jantar. A mesa ainda está posta. Eu não deixo nada esfriar aqui.",
			"Só havia um homem que vinha me visitar. Usava uma coroa pesada e trazia bolo às quintas.",
			{NIGHT, "Hoje é quinta. E foi você quem veio.", true}};
		co_await hud.say(NIGHT, l);
	}
}
void boss_intro(const std::string& id) {
	if (id != "rei") {
		std::string seen = "viu:" + (id == "sol" || id == "lua" ? "solelua" : id);      // a dupla fala uma vez só
		if (game.did(seen)) return;
		game.mark(seen);
		co::spawn(meet(id));
		return;
	}
	if (game.met_boss) return hud.toast("O Rei Sombrio despertou!");
	game.met_boss = true;
	co::spawn(meet_boss());
}

static Task<void> gift(std::string id, std::string more = "") {
	game.give(id);
	game.wear_if_free(id);
	const Item& d = item(id);
	sfx::play("chest");
	Lines l = {more.empty() ? d.desc : more};
	co_await hud.say(d.nome, l, d.icon);
}

static Task<void> prize(std::string id) {
	hud.banner(id == "rei" ? "REI VENCIDO" : id == "peregrino" ? "DESCANSE, PEREGRINO" : id == "solelua" ? "GUARDA DISPENSADA" : id == "baltazar" ? "O TEMPO PASSOU" : "GUARDIÃO EM PAZ", hex("ffe9b0"));
	sfx::play("vitoria", 0, -3);
	if (id == "rei") co_return;
	co_await Delay{2.6f};
	while (!free()) co_await Delay{0.1f};
	if (id == "lodo") {
		Lines l = {
			"O monstro encolhe até sobrar um velho de avental, coberto de lama, com uma tesoura de poda na mão.",
			{"Lodo", "As flores... elas cresceram?"},
			{HERO, "Cresceram. Estão lindas."},
			"Ele sorri e vira terra boa."};
		co_await hud.say("", l);
		co_await gift("chama_verde");
		co_await gift("lasca");
	} else if (id == "ossario") {
		Lines l = {
			"O coveiro dos reis se deita no próprio caixão, com cuidado, e cruza as mãos.",
			{"Ossário", "Mil... e treze. Pronto. Acabou o serviço."}};
		co_await hud.say("", l);
		co_await gift("foice");
		co_await gift("lasca");
	} else if (id == "neva") {
		Lines l = {
			{"Neva", "Está quente. Por que está quente?"},
			{HERO, "É a minha mão."},
			{"Neva", "Ah. Eu tinha esquecido... que era assim."},
			"A neve cai para cima por um instante. Depois volta a cair como sempre."};
		co_await hud.say("", l);
		co_await gift("chama_azul");
		co_await gift("geada");
	} else if (id == "fole") {
		Lines l = {
			"A corrente se parte sozinha. Era ele quem segurava a outra ponta.",
			{"Fole", "Diga ao menino Tomé... que a têmpera dele... é boa. Sempre foi."},
			"O fogo da forja não se apaga. Só fica mais calmo."};
		co_await hud.say("", l);
		co_await gift("chama_rubra");
		co_await gift("martelo");
	} else if (id == "solelua") {
		Lines l = {
			{MOON, "Está escurecendo..."},
			{SUN, "Então acabou o meu turno."},
			{MOON, "E começou o meu. Boa noite, meu bem."},
			{SUN, "Bom descanso."},
			"Duas armas ficam no chão, uma do lado da outra. Atrás dos tronos, uma escada sobe para as estrelas."};
		co_await hud.say("", l);
		co_await gift("lanca");
		co_await gift("crescente");
		co_await gift("lasca");
	} else if (id == "peregrino") {
		Lines l = {
			"Bom braço. Pés ruins. Sempre os pés...",
			{HERO, "Vô?", true},
			{CINZA, "Não conte para a vila que virei isto. Conte que me perdi. Eu sempre me perdia mesmo."},
			{CINZA, "Leve a outra. A minha. Tem o nosso nome no punho. E se ela perguntar por alguém... não minta para ela, como o Rei mentiu.", true}};
		co_await hud.say(CINZA, l);
		co_await gift("vigia");
	} else if (id == "baltazar") {
		Lines l = {
			"Não, não, espere. Só mais um verão. Eu tenho tanta coisa anotada para ver...",
			{TRAITOR, "Trezentos anos... e eu passei todos... com medo do último.", true},
			"O vento leva a barba, o manto e as anotações. Fica o Cristal, vazio, e uma chama violeta que pula para a sua mão como um gato.",
			{HERO, "A quarta chama. Agora só falta ela.", true}};
		co_await hud.say(TRAITOR, l);
		game.mark("chama:violeta");
		co_await gift("alma");
	}
	game.save();
}
void boss_down(const std::string& id, V2) { co::spawn(prize(id == "sol" || id == "lua" ? "solelua" : id)); }

// ---------- o segundo ato começa ----------

static Task<void> darken(float to, float speed) {
	while (world && std::fabs(world->gloom - to) > 0.01f) {
		co_await Delay{0};
		world->gloom = toward(world->gloom, to, real_dt * speed);
	}
}

static Task<void> nightfall() {
	busy = paused = true;
	sfx::hush(true);
	co_await Delay{0.8f};
	sfx::play("lamento", 0, -3);
	world->player->shake = 3;
	co_await darken(0.85f, 0.55f);
	Lines a = {
		"Um pássaro para de cantar no meio da música. Depois outro. Depois todos.",
		"O sol, que mal tinha nascido, se apaga como uma vela entre dois dedos.",
		{HERO, "O Cristal... Onde está o Cristal? Onde está o ancião?", true},
		{IRIS, "Eu vi Baltazar sair pela estrada com ele debaixo do manto. Não olhou para trás. E... estava sorrindo.", true},
		{IRIS, "Seu avô me deixou uma carta antes de partir. Era para entregar quando o sol se apagasse. Eu achei que fosse só um jeito de falar."}};
	co_await hud.say("", a);
	co_await gift("carta");
	Lines b = {
		{HERO, "\"O homem que não envelhece.\" Baltazar já era velho quando o meu avô era criança.", true},
		{IRIS, "As pegadas dele vão até a caverna do Rei. Atrás do trono há uma escada. Ninguém nunca voltou de lá."},
		{HERO, "Então alguém precisa voltar.", true}};
	co_await hud.say("", b);
	game.mark("noite_caiu");
	game.mark("trono");
	sfx::hush(false);
	if (Spot* s = world->spot("elder")) s->gone = true;
	if (world->info->id == "caverna") world->open_way('3');
	co_await darken(0.7f, 0.5f);
	busy = paused = false;
	hud.banner("SEGUNDO ATO: O REINO DEBAIXO DO TRONO", hex("b8a4ff"));
	sfx::play("sino", 0, -4);
	game.save();
}
void night_falls() { co::spawn(nightfall()); }

static Task<void> crystal() {
	game.give("cristal");
	Lines l = {"O cristal brilha quente nas suas mãos. Leve-o de volta ao ancião!"};
	co_await hud.say("Cristal da Aurora", l, item("cristal").icon);
	game.save();
}
void got_crystal() { co::spawn(crystal()); }

// ---------- conversas ----------

static Task<void> elder() {
	if (game.quest == 0) {
		Lines a = {
			"Você acordou... Que bom. O Rei Sombrio levou o Cristal da Aurora para a caverna dele.",
			{HERO, "Então é por isso que o amanhecer não vem.", true},
			"Siga a estrada para o leste até a floresta. A caverna fica a nordeste.",
			"A sala dele está trancada, mas a chave ficou em um baú no fundo da caverna."};
		co_await hud.say(ELDER, a);
		Options o = {"Sim, eu vou!", "Ainda não..."};
		int r = co_await hud.ask(ELDER, "Você traria o cristal de volta?", o);
		if (r != 0) co_return;
		game.quest = 1;
		game.give("pocao", 2);
		sfx::play("chest");
		Lines b = {
			{ELDER, "Que a luz acompanhe você. Leve estas 2 poções e use com [Q].", true},
			"Quando um inimigo atacar, esquive com [L]: nada acerta você durante a esquiva."};
		co_await hud.say(ELDER, b);
		game.save();
	} else if (game.quest == 1) {
		game.hp = game.max_hp();
		game.mp = (float)game.max_mp();
		sfx::play("heal");
		Lines a = {"Descanse um pouco... pronto, sua vida e sua magia voltaram.", game.objective() + "."};
		co_await hud.say(ELDER, a);
	} else if (game.quest == 2) {
		Lines a = {
			{ELDER, "Este brilho... é o Cristal da Aurora! Você conseguiu!", true},
			{HERO, "Ele disse que a noite era a única coisa que nunca o abandonou."},
			"Então leve isto com você: ninguém precisa enfrentar a noite sem companhia.",
			{ELDER, "O sol vai voltar a nascer sobre a vila, e o seu nome será cantado por gerações.", true}};
		co_await hud.say(ELDER, a);
		game.bag["cristal"] = 0;
		game.quest = 3;
		game.save();
		sfx::play("levelup");
		Options o = {"Festejar com a vila"};
		co_await hud.menu("Fim", "A Vila de Aurora está salva.\n\nPelo menos foi isso que contaram a você.", o, 0.85f);
		co_await nightfall();
	} else {
		Lines a = {{ELDER, "Veja só que nascer do sol bonito. Tudo graças a você.", true}};
		co_await hud.say(ELDER, a);
	}
}

static Task<void> guard() {
	Lines a;
	if (game.did("amanhecer")) a = {{IRIS, "Bom dia! Faz tempo que eu não dizia isso a sério.", true}};
	else if (game.did("noite_caiu")) a = {"A vila acendeu todas as lamparinas que tem. Dá para uma semana. Talvez duas.", {IRIS, "Desça pela caverna do Rei. E desta vez, faça perguntas.", true}};
	else if (game.quest == 0) a = {"Alto! A floresta está tomada por gosmas. Fale com o ancião antes de sair."};
	else if (game.quest >= 2) a = {{IRIS, "Você derrotou o Rei Sombrio?! Vou contar para todo mundo!", true}};
	else a = {
		"Esqueletos erguem o braço antes de jogar um osso. Acerte antes, ou rebata o osso com a espada.",
		{HERO, "E a floresta? Algum conselho?"},
		"Dizem que há um baú escondido entre as árvores, no sudeste. Nunca voltei para conferir."};
	co_await hud.say(IRIS, a);
}

static Task<void> shop() {
	Lines a = {"Boas-vindas! Olhe com calma, mas não aperte as poções."};
	if (world->info->ato == 2) {
		if (!game.did("zilda")) {
			game.mark("zilda");
			a = {"Não me olhe assim! Onde tem gente com medo, tem gente comprando poção. Vim atrás das suas pegadas.",
				{ZILDA, "E... a vila estava silenciosa demais. Aqui pelo menos tem fogo.", true}};
		} else if (game.did("solelua")) a = {"Tenho um pressentimento de que hoje é dia de promoção. Não é. Mas o pressentimento é gostoso."};
		else a = {"Folha amarga para o brejo, éter para os fantasmas, poção para o resto. Ouro para mim."};
	}
	co_await hud.say(ZILDA, a);
	bool bought = co_await hud.open_shop();
	if (bought) {
		Lines b = {{ZILDA, "Boa escolha! Volte sempre, de preferência em um pedaço só.", true}};
		co_await hud.say(ZILDA, b);
	}
	game.save();
}

static Task<void> chest(Spot* s) {
	s->open_lid();
	game.opened.insert(s->key);
	sfx::play("chest");
	world->burst(s->pos + V2(0, -10), hex("ffe27a"), 16, {0, -1});
	auto& loot = chest_loot(s->key);
	std::vector<std::string> names;
	for (auto& id : loot) {
		game.give(id);
		game.wear_if_free(id);
		if (std::find(names.begin(), names.end(), item(id).nome) == names.end()) names.push_back(item(id).nome);
	}
	if (loot[0] == "lamina_aurora") game.wear("lamina_aurora");
	const Item& d = item(loot[0]);
	std::string text = d.desc;
	for (size_t i = 1; i < names.size(); i++) text += (i == 1 ? "\nTambém havia: " : ", ") + names[i];
	if (names.size() > 1) text += ".";
	Lines l = {text};
	co_await hud.say(d.nome, l, d.icon);
	game.save();
}

static Task<void> gate(Spot* s) {
	if (game.count("chave_rei") == 0) {
		Lines l = {"Está trancado. A chave deve estar em algum lugar desta caverna."};
		co_await hud.say(HERO, l);
		co_return;
	}
	game.gate_open = true;
	s->gone = true;
	world->set_gate(false);
	sfx::play("chest");
	Lines l = {{HERO, "A chave gira... Algo enorme respira lá dentro.", true}};
	co_await hud.say(HERO, l);
	game.save();
}

// ---------- fogueiras ----------

static Task<void> level_menu() {
	int sel = 0;
	while (true) {
		Game::Trait t[] = {Game::VIGOR, Game::FOLEGO, Game::FORCA, Game::FE};
		Game n = game;
		for (auto k : t) n.trait[k]++;
		n.level++;
		Options o = {
			format("Vigor %d: vida %d > %d", game.trait[0], game.max_hp(), n.max_hp()),
			format("Fôlego %d: %d > %d", game.trait[1], (int)game.max_stamina(), (int)n.max_stamina()),
			format("Força %d: ataque %d > %d", game.trait[2], game.attack_power(), n.attack_power()),
			format("Fé %d: feitiço %d > %d, magia %d > %d", game.trait[3], game.magic_power(), n.magic_power(), game.max_mp(), n.max_mp()),
			"Voltar"};
		bool can = game.souls >= game.level_cost();
		sel = co_await hud.menu(format("Nível %d", game.level), format("Almas: %d    Próximo nível: %d", game.souls, game.level_cost()) + (can ? "" : "\nFaltam almas. Volte com mais."), o, 0.8f, sel);
		if (sel == 4) co_return;
		if (game.level_up(t[sel])) sfx::play("levelup");
		else sfx::play("cansado");
	}
}

/// Devolve verdadeiro se viajou.
static Task<bool> travel_menu(std::string here) {
	std::vector<std::string> keys;
	Options o;
	for (auto& k : all_fires())
		if (game.fires.count(k) && k != here) {
			keys.push_back(k);
			o.push_back(fire_name(k));
		}
	if (keys.empty()) {
		Lines l = {"O fogo mostra só este lugar. Acenda outras fogueiras para viajar entre elas."};
		co_await hud.say("Fogueira", l);
		co_return false;
	}
	o.push_back("Voltar");
	int i = co_await hud.menu("Viajar", "As chamas se conhecem entre si.", o, 0.8f);
	if (i >= (int)keys.size()) co_return false;
	size_t cut = keys[i].find(':');
	int x = 0, y = 0;
	sscanf_s(keys[i].c_str() + cut + 1, "%d,%d", &x, &y);
	game.fire_map = keys[i].substr(0, cut);
	game.fire_at = format("%d,%d", x, y + 1);
	co_await travel_to(game.fire_map, game.fire_at);
	co_return true;
}

static Task<void> bonfire(Spot* s) {
	std::string key = s->key;
	int x = 0, y = 0;
	size_t cut = key.find(':');
	sscanf_s(key.c_str() + cut + 1, "%d,%d", &x, &y);
	game.fire_map = key.substr(0, cut);
	game.fire_at = format("%d,%d", x, y + 1);
	if (!game.fires.count(key)) {
		game.fires.insert(key);
		world->fire(s->pos + V2(0, -1), "fogo", 0.9f, WHITE, {1.05f, 0.62f, 0.30f}, 2.3f);
		world->burst(s->pos + V2(0, -8), hex("ffb040"), 30, {0, -1});
		sfx::play("fogueira", 0, -3);
		hud.banner("FOGUEIRA ACESA", hex("ffb868"));
		game.refill();
		game.save();
		if (!game.did("aviso_fogueira")) {
			game.mark("aviso_fogueira");
			busy = true;
			co_await Delay{1.2f};
			busy = false;
			Lines l = {
				"O fogo pega sozinho, como se estivesse esperando você.",
				"Descansar aqui cura tudo e deixa gastar almas para ficar mais forte. Mas quem você derrotou também se levanta.",
				"Se você cair, volta para a última fogueira. As almas ficam no lugar da queda: vá buscá-las."};
			co_await hud.say("Fogueira", l);
		}
		co_return;
	}
	sfx::play("fogueira", 0.05f, -8);
	game.refill();
	while (true) {
		Options o = {"Subir de nível", "Viajar", "Levantar"};
		int i = co_await hud.menu(fire_name(key), format("Almas: %d    Ouro: %d", game.souls, game.gold), o, 0.6f);
		if (i == 0) co_await level_menu();
		else if (i == 1) {
			if (co_await travel_menu(key)) co_return;
		} else break;
	}
	co_await start(game.fire_map, game.fire_at);
	game.save();
}

// ---------- gente do Santuário ----------

static Task<void> remember() {
	Lines l = {
		{HERO, "Achei três lágrimas pelo caminho. Em cada uma tem duas meninas correndo. E achei o diário do Rei."},
		{LUZIA, "\"Dia 9.131. Ela perguntou de novo pela irmã. Eu menti de novo.\""},
		{LUZIA, "Eu conheço esta varanda. Conheço este cachorro. Conheço esta mão pequena e gelada, que nunca queria soltar a minha...", true},
		{LUZIA, "O sol estava caindo. Eu segurei a mão dele para que não caísse. E prometi a ela que voltava antes do jantar.", true},
		{HERO, "Luzia...", true},
		{LUZIA, "Luzia era como ela me chamava, porque ainda não sabia falar direito. O meu nome é Aurora.", true},
		{LUZIA, "Eu caí junto com o sol. Acordei ao lado desta fogueira sem saber quem eu era. Só sabia que não podia deixar o fogo apagar."},
		{LUZIA, "Ela me procura há trezentos anos. E eu estava aqui. A quatro andares de distância.", true},
		{LUZIA, "Quando ela cair de joelhos, não levante a espada. Chame por mim.", true}};
	co_await hud.say(LUZIA, l);
	game.mark("aurora");
	sfx::play("cristal", 0, -3);
	hud.banner("ELA LEMBROU", hex("ffe9b0"));
	game.save();
}

static Task<void> luzia() {
	int tears = game.count("lagrima");
	if (!game.did("luzia")) {
		Lines a = {
			"Devagar. Se você correr, a brasa se assusta... Isso. Pode chegar.",
			"Eu cuido deste fogo. Não me pergunte há quanto tempo, nem o meu nome inteiro. Só sobrou \"Luzia\".",
			{HERO, "O sol se apagou. Um homem chamado Baltazar levou o Cristal da Aurora.", true},
			"O Cristal era só a tampa. O Rei Sombrio não roubou a manhã de ninguém. Ele trancou a Noite aqui embaixo e se sentou em cima da porta.",
			{HERO, "E eu o matei.", true},
			{LUZIA, "E você o matou.", true},
			"Quatro chamas prendiam a Noite. Os guardiões engoliram a luz delas para protegê-las, e a luz comeu o juízo deles. A verde está no Brejo; a azul, no Mosteiro; a rubra, na Forja.",
			"A quarta é violeta. Essa está com quem mandou você.",
			"O caminho do oeste leva ao Brejo. A escada do sul, à Catacumba, e de lá se chega à Forja. Comece por onde doer menos."};
		co_await hud.say(LUZIA, a);
		game.mark("luzia");
		co_await gift("frasco", "Brasa líquida. Beba com [Q]. São 3 goles, e qualquer fogueira enche de novo. Cacos de frasco aumentam a conta.");
		game.sips = game.max_sips();
		Lines b = {"Tomé, o ferreiro, trabalha ali ao lado. Leve lascas de estrela para ele. E descanse na fogueira antes de ir: ela gosta de companhia."};
		co_await hud.say(LUZIA, b);
		game.save();
		co_return;
	}
	if (tears >= 3 && game.count("diario") && !game.did("aurora")) {
		co_await remember();
		co_return;
	}
	Lines a;
	if (game.did("fim")) a = {"Sente um pouco. Ninguém está com pressa hoje."};
	else if (game.did("aurora")) a = {{LUZIA, "Eu pratiquei o pedido de desculpas trezentas vezes desde ontem. Nenhum ficou bom. Vá na frente, eu escuto você chamar.", true}};
	else if (game.did("baltazar")) a = {"Falta só ela, então.", tears > 0 ? "Essas lágrimas que você carrega... quando você chega perto, a brasa fica mais alta. Junte as três. E o diário do Rei, se ele deixou algum." : "Antes de descer, procure o que ela perdeu. Ouvi dizer que são três lágrimas: no brejo, no mosteiro e na cidadela."};
	else if (game.did("tres_chamas")) a = {"O portão branco abriu. Do outro lado fica a Cidadela, onde é sempre fim de tarde.", "Baltazar mora na torre mais alta. Era de se esperar: ele sempre olhou todo mundo de cima."};
	else {
		int have = game.count("chama_verde") + game.count("chama_azul") + game.count("chama_rubra");
		if (have) a = {"Você cheira a chama antiga. Os altares ficam em volta da fogueira: ponha cada uma no seu lugar."};
		else if (tears > 0) a = {{LUZIA, "O que é isso que você tem aí? Parece uma gota de... Não. Não sei. Doeu olhar. Guarde bem.", true}, "Se achar outras, traga para mim. E qualquer coisa que o Rei tenha escrito."};
		else if (game.flames() == 0) a = {"A verde fica no fundo do Brejo dos Afogados. O guardião de lá era o jardineiro. Olhe para a sombra dele, não para ele.", "Se um golpe grande avisar no chão, role para dentro dele ou para longe. Nunca fique para conferir."};
		else a = {format("Já são %d. Escute: o fogo mudou de voz.", game.flames()), "Pelo brejo se chega ao Mosteiro, no alto da neve. Pelo fundo da Catacumba, à Forja."};
	}
	co_await hud.say(LUZIA, a);
}

static Task<void> forge_menu() {
	static const int COST[] = {1, 1, 2, 3, 4};
	while (true) {
		std::string id = game.weapon();
		if (id == "quebra_mundos") {
			Lines l = {{TOME, "Isso aí não é uma arma, é um problema astronômico. Tire da minha bigorna.", true}};
			co_await hud.say(TOME, l);
			co_return;
		}
		int now = game.forge.count(id) ? game.forge[id] : 0;
		if (now >= 5) {
			Lines l = {"Essa não dá para melhorar. Se eu bater de novo, ela canta."};
			co_await hud.say(TOME, l);
			co_return;
		}
		int before = game.attack_power(), souls = 60 + 140 * now;
		game.forge[id] = now + 1;
		int after = game.attack_power();
		game.forge[id] = now;
		Options o = {"Forjar", "Trocar de arma", "Agora não"};
		int i = co_await hud.menu("Bigorna de Tomé", format("%s +%d   ataque %d > %d\nCusto: %d lasca(s) e %d almas\nVocê tem %d lasca(s) e %d almas", item(id).nome.c_str(), now + 1, before, after, COST[now], souls, game.count("lasca"), game.souls), o, 0.75f);
		if (i == 2) co_return;
		if (i == 1) {
			co_await hud.open_bag();
			continue;
		}
		if (game.count("lasca") < COST[now] || game.souls < souls) {
			sfx::play("cansado");
			hud.toast("Faltam lascas ou almas");
			continue;
		}
		game.give("lasca", -COST[now]);
		game.souls -= souls;
		game.forge[id] = now + 1;
		sfx::play("forja", 0, -3);
		if (Spot* s = world->spot("tome")) world->burst(s->pos + V2(14, -8), hex("ffb040"), 24, {0, -1});
		hud.toast(format("%s +%d", item(id).nome.c_str(), now + 1));
		game.save();
	}
}

static Task<void> tome() {
	Lines a;
	if (!game.did("tome")) {
		game.mark("tome");
		a = {"Martelo eu tenho. Bigorna eu tenho. Freguês é que anda em falta.",
			"Traga lascas de estrela e eu reforço a arma que estiver na sua mão, até cinco vezes. Elas caem do teto do mundo e vão parar em baús, vai entender.",
			{HERO, "Onde você aprendeu?"},
			{TOME, "Com o maior ferreiro que já existiu. Ele se acorrentou na própria forja e não me deixou ficar para ajudar.", true}};
	} else if (game.did("fole") && !game.did("tome_fole")) {
		game.mark("tome_fole");
		a = {{HERO, "Encontrei Fole. Ele descansou."}, {TOME, "...Ele falou alguma coisa?", true}, {HERO, "Que a sua têmpera é boa. Que sempre foi."},
			{TOME, "...", true}, {TOME, "Aquele velho teimoso. Trinta anos para me dizer isso.", true}, "Tome estas lascas. Eu guardava para uma ocasião. Acho que é esta."};
		co_await hud.say(TOME, a);
		game.give("lasca", 2);
		sfx::play("chest");
		hud.toast("+3 lascas estelares");
		game.give("lasca");
		co_return;
	} else if (game.did("baltazar")) a = {"Vai descer até o fim, não vai? Então deixa eu dar mais uma olhada nesse fio."};
	else a = {"Vamos ver essa lâmina."};
	co_await hud.say(TOME, a);
	co_await forge_menu();
}

static Task<void> bento() {
	Lines a;
	if (game.did("ossario") && !game.did("bento_fim")) {
		game.mark("bento_fim");
		a = {{HERO, "Ele terminou de contar. Eram mil e treze."}, {BENTO, "Mil e treze... Então ele se contou.", true},
			"Era meu pai, sabe? Eu descia todo dia para dizer que já podia parar. Ele me perguntava se eu estava vivo ou morto, e eu nunca sabia o que era melhor responder.",
			{BENTO, "Obrigado. Leve isto. Era o salário dele, que ninguém nunca veio buscar.", true}};
		co_await hud.say(BENTO, a);
		game.give("lasca", 2);
		game.give("alma", 2);
		sfx::play("chest");
		hud.toast("+2 lascas estelares, +2 almas errantes");
		game.save();
		co_return;
	}
	if (game.did("bento_fim")) a = {"Agora que está tudo quieto, dá até para ouvir as raízes crescendo. Recomendo."};
	else if (!game.did("bento")) {
		game.mark("bento");
		a = {"Fale baixo. Eles acabaram de dormir.",
			"Os guerreiros levantam quando sentem calor de gente. Dão dois golpes e param para respirar. Quer dizer, para lembrar de respirar. Bata nessa hora.",
			"A cripta do fundo está trancada. A chave tem dentes, e eu a deixei num baú do outro lado da ala oeste. Ela me mordeu.",
			{BENTO, "Se encontrar o velho lá embaixo... tenha paciência com ele.", true}};
	} else a = {"Parede que solta poeira sozinha não é parede: é porta com vergonha. Dê uma espadada nela."};
	co_await hud.say(BENTO, a);
}

static Task<void> altar(Spot* s) {
	std::string which = s->what, id = "chama_" + which;
	if (which == "violeta" || !game.count(id)) {
		Lines l = {which == "violeta" ? "Um altar com marcas de unha. A chama daqui foi arrancada, não emprestada." : format("Um altar vazio. O fundo está manchado de %s.", which == "verde" ? "verde" : which == "azul" ? "azul" : "vermelho")};
		co_await hud.say("Altar", l);
		co_return;
	}
	game.give(id, -1);
	game.mark("chama:" + which);
	world->light_flame(which);
	world->burst(s->pos + V2(0, -16), which == "verde" ? hex("8fe04a") : which == "azul" ? hex("7fd0ff") : hex("ff6a4a"), 40, {0, -1});
	world->wave(s->pos + V2(0, -12), 1.0f);
	sfx::play("fogueira", 0, -2);
	int n = game.flames();
	game.add_souls(300 * n);
	hud.banner(which == "verde" ? "A CHAMA VERDE VOLTOU" : which == "azul" ? "A CHAMA AZUL VOLTOU" : "A CHAMA RUBRA VOLTOU", hex("ffe9b0"));
	if (n == 3) {
		busy = true;
		co_await Delay{2.2f};
		busy = false;
		game.mark("tres_chamas");
		world->open_way('6');
		world->player->shake = 4;
		Lines l = {
			"Três encaixes se acendem no portão branco, a leste. Ele se abre sem fazer barulho nenhum.",
			{LUZIA, "A Cidadela. Faz trezentos anos que é a mesma tarde lá dentro. Cuidado: quem não envelhece também não aprende a perder.", true}};
		co_await hud.say("", l);
	}
	game.save();
}

static Task<void> lever(Spot* s) {
	s->active = false;
	s->art.src.x = 9 * 48.0f;
	sfx::play("alavanca", 0, -3);
	co_await Delay{0.5f};
	world->open_doors(s->what[0]);
	hud.toast("Uma porta se abriu em algum lugar");
	game.save();
}

static Task<void> door(Spot* s) {
	if (s->what != "chave_cripta") {
		Lines l = {"Não há fechadura deste lado. Deve existir uma alavanca."};
		co_await hud.say("", l);
		co_return;
	}
	if (!game.count("chave_cripta")) {
		Lines l = {"Trancada. O buraco da fechadura tem marcas de mordida."};
		co_await hud.say("", l);
		co_return;
	}
	world->open_doors('K');
	Lines l = {"A chave morde a fechadura com gosto. A porta desiste."};
	co_await hud.say("", l);
	game.save();
}

static Task<void> cross_fog(Spot* s) {
	busy = true;
	V2 to = s->inside;
	sfx::play("nevoa", 0, -5);
	co_await hud.fade(1);
	world->player->pos = to;
	world->player->facing = (to - s->pos).norm();
	world->snap_camera();
	busy = false;
	co_await hud.fade(0);
}

static Task<void> read(std::string who, std::string text) {
	Lines l = {text};
	co_await hud.say(who, l);
}

static void take_back(Spot* s) {
	s->gone = s->hidden = true;
	game.add_souls(game.lost);
	hud.toast(format("Almas recuperadas: %d", game.lost));
	game.lost = 0;
	world->found_lost();
	world->burst(s->pos + V2(0, -8), hex("a8e6ea"), 26);
	sfx::play("almas", 0, -4);
	game.save();
}

// ---------- os finais ----------

static Task<void> ending(char which) {
	busy = paused = true;
	co_await hud.fade(1);
	game.mark("noite");
	game.mark("fim");
	game.mark(std::string("final:") + which);
	if (which != 'b') game.mark("amanhecer");
	hud.bars = false;
	sfx::music(which == 'c' ? "music_village" : which == 'b' ? "music_vazio" : "music_santuario");
	std::vector<std::string> pages;
	std::string name;
	if (which == 'a') {
		name = "Final: O sol que caminha";
		pages = {
			"Você junta as quatro chamas nas mãos. Queima. Depois não queima mais.",
			"A Noite dorme. Você sobe a escada, e cada degrau fica claro depois que você passa.",
			"Na Vila de Aurora, um galo canta pela primeira vez em muito tempo. Íris tira o elmo. Zilda abre a janela e não reclama do preço de nada.",
			"Ninguém sabe explicar, mas naquela manhã o sol parecia andar com uma espada velha na cintura.",
			"Lá embaixo, a mesa continua posta. Para uma pessoa só."};
	} else if (which == 'b') {
		name = "Final: Às quintas-feiras";
		pages = {
			"Você solta a espada, puxa a cadeira e se senta.",
			"A Noite olha para você por muito tempo. Depois serve a sopa. Ainda está quente.",
			"O céu nunca mais clareou. Mas as estrelas chegaram mais perto, e os lampiões da vila aprenderam a durar.",
			"Dizem que há alguém novo guardando a porta debaixo do trono. Usa uma coroa pesada demais e não gosta de falar disso.",
			"Às quintas, leva bolo."};
	} else {
		name = "Final: Antes do jantar";
		pages = {
			"Naquele dia o céu ficou dividido ao meio. De um lado, estrelas. Do outro, o sol, um pouco sem jeito, como quem chega atrasado.",
			"Desde então é assim: uma chega quando a outra vai. Nenhuma fica sozinha por tempo demais.",
			"E na hora da passagem, por alguns minutos, as duas se dão as mãos. O céu fica cor-de-rosa. As pessoas chamam isso de aurora.",
			"Na vila, Íris dorme até tarde. Tomé ensina uma aprendiz. Bento planta flores onde antes só cavava.",
			"E você volta para casa com a espada do seu avô, devagar, porque pela primeira vez não há pressa nenhuma."};
	}
	hud.black = 0;
	co_await hud.tale(pages);
	std::vector<std::string> last = {name, format("Nível %d    Quedas: %d    Tempo: %dh%02d", game.level, game.deaths, (int)game.played / 3600, (int)game.played / 60 % 60), "A Lenda de Aurora\n\nObrigado por jogar."};
	co_await hud.tale(last);
	Options o = {"Continuar explorando", "Nova jornada (mais difícil)", "Voltar ao título"};
	std::string sub = which == 'c' ? "Você viu o amanhecer." : game.did("aurora") ? "Há outro jeito de terminar esta história." : "Alguém no Santuário talvez se lembre de mais do que diz.\nProcure três lágrimas e um diário.";
	int pick = co_await hud.menu("Fim", sub, o, 1);
	if (pick == 1) {
		game.next_cycle();
		game.save();
		co_await start("vila", "P");
		hud.banner(format("JORNADA %d", game.cycle + 1), hex("f0ce76"));
		game.save();
		co_return;
	}
	game.refill();
	game.map_id = "santuario";
	game.arrival = game.fire_at = "18,12";
	game.fire_map = "santuario";
	game.save();
	if (pick == 2) co_await title();
	else co_await start("santuario", "18,12");
}

static Task<void> last_choice() {
	while (busy || paused) co_await Delay{0.05f};
	busy = true;
	sfx::hush(true);
	co_await Delay{2.4f};
	Lines a = {
		"Ela cai de joelhos. As estrelas do vestido vão se apagando, uma por uma.",
		{NIGHT, "Chega... Está escuro até para mim.", true},
		{NIGHT, "Se vai me apagar, apague depressa. Eu só queria ter esperado mais um pouco. E se ela chegar hoje?", true}};
	co_await hud.say("", a);
	Options o = {"Reacender o sol", "Sentar à mesa"};
	if (game.did("aurora")) o.insert(o.begin(), "Chamar Aurora");
	int i = co_await hud.ask(NIGHT, "As quatro chamas tremem na sua mão. Ela não vai se defender.", o);
	std::string pick = o[i];
	if (pick == "Chamar Aurora") {
		world->fire(world->boss ? world->boss->pos + V2(-34, 10) : world->player->pos, "fogo", 1.2f, WHITE, {1.3f, 0.95f, 0.55f}, 3);
		sfx::play("cristal", 0, -2);
		sfx::hush(false);
		sfx::music("music_santuario");
		Lines b = {
			"Passos na escada. Alguém desceu correndo, sem lamparina. Não precisava de uma.",
			{LUZIA, "Demorei.", true},
			{NIGHT, "...", true},
			{NIGHT, "A comida esfriou.", true},
			{LUZIA, "Eu gosto fria.", true},
			{NIGHT, "Você detesta comida fria.", true},
			{LUZIA, "Detesto. Vem cá.", true}};
		co_await hud.say("", b);
	}
	sfx::hush(false);
	co_await ending(pick == "Reacender o sol" ? 'a' : pick == "Sentar à mesa" ? 'b' : 'c');
}
void face_death(const std::string&) { co::spawn(last_choice()); }

void interact(Spot* s) {
	if (!free()) return;
	if (s->art.sheet) s->art.face(world->player->pos - s->pos);
	if (s->kind == "elder") co::spawn(elder());
	else if (s->kind == "merchant") co::spawn(shop());
	else if (s->kind == "guard") co::spawn(guard());
	else if (s->kind == "chest") co::spawn(chest(s));
	else if (s->kind == "gate") co::spawn(gate(s));
	else if (s->kind == "fogueira") {
		if (!world->bosses(true).empty()) return hud.toast("Agora não!");
		co::spawn(bonfire(s));
	} else if (s->kind == "luzia") co::spawn(luzia());
	else if (s->kind == "tome") co::spawn(tome());
	else if (s->kind == "bento") co::spawn(bento());
	else if (s->kind == "altar") co::spawn(altar(s));
	else if (s->kind == "alavanca") co::spawn(lever(s));
	else if (s->kind == "porta") co::spawn(door(s));
	else if (s->kind == "nevoa") co::spawn(cross_fog(s));
	else if (s->kind == "almas") take_back(s);
	else if (s->kind == "pedra") co::spawn(read("Pedra gravada", stone_text(s->key)));
	else if (s->kind.rfind("fechada", 0) == 0) co::spawn(read("", s->what));
}
}  // namespace story
