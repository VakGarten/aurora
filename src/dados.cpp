#include "dados.h"

// Para criar um item: acrescente uma linha aqui e o desenho em art/icons.png (40x40 cada).
// regen = magia por segundo; vel 0.08 = 8% mais rápido; cura = vida extra por poção;
// esquiva = segundos a menos de espera; folego = fôlego a mais; almas 0.2 = 20% mais almas.
const std::vector<Item>& items() {
	static const std::vector<Item> all = {
		{.id = "pocao", .nome = "Poção rubra", .tipo = "uso", .icon = 0, .preco = 8, .desc = "Recupera boa parte da vida. Tem gosto de ferro e mel."},
		{.id = "eter", .nome = "Éter azul", .tipo = "uso", .icon = 1, .preco = 10, .desc = "Recupera toda a magia. Gela os dentes de quem bebe."},
		{.id = "espada_velha", .nome = "Espada enferrujada", .tipo = "arma", .icon = 2, .atk = 0, .desc = "Foi do seu avô. Corta mais por teimosia do que por fio."},
		{.id = "espada_aco", .nome = "Espada de aço", .tipo = "arma", .icon = 3, .preco = 30, .atk = 2, .desc = "Lâmina honesta, forjada para a guarda da vila."},
		{.id = "lamina_aurora", .nome = "Lâmina da Aurora", .tipo = "arma", .icon = 4, .atk = 4, .desc = "Guarda a luz do último amanhecer."},
		{.id = "quebra_mundos", .nome = "Quebra-Mundos", .tipo = "arma", .icon = 19, .atk = 999, .segredo = true, .desc = "Forjada no coração de uma galáxia. Nenhuma barreira aguenta: nem parede, nem portão, nem o próprio céu."},
		{.id = "escudo_carvalho", .nome = "Escudo de carvalho", .tipo = "escudo", .icon = 5, .preco = 25, .def = 2, .desc = "Tem marcas de dentes na borda. Melhor nele do que em você."},
		{.id = "elmo_ferro", .nome = "Elmo da Vigília", .tipo = "elmo", .icon = 6, .preco = 28, .def = 1, .vida = 3, .desc = "Quem o usou por último jurou nunca dormir em serviço."},
		{.id = "peitoral_couro", .nome = "Peitoral de couro", .tipo = "peito", .icon = 7, .preco = 35, .def = 2, .desc = "Couro fervido e ombreiras de aço. Range quando faz frio."},
		{.id = "cinto_viajante", .nome = "Cinto do viajante", .tipo = "cinto", .icon = 8, .preco = 18, .cura = 5, .desc = "As poções ficam à mão e não se perde uma gota: cada uma cura 5 a mais."},
		{.id = "botas_viajante", .nome = "Botas do viajante", .tipo = "botas", .icon = 9, .preco = 20, .vel = 0.1f, .desc = "Já conhecem o caminho. Você anda 10% mais rápido."},
		{.id = "capa", .nome = "Capa do crepúsculo", .tipo = "capa", .icon = 10, .esquiva = 0.2f, .desc = "Confunde os olhos de quem ataca. A esquiva volta mais depressa."},
		{.id = "diadema", .nome = "Diadema da lua", .tipo = "diadema", .icon = 11, .magia = 3, .desc = "Fica morno perto de coisas esquecidas."},
		{.id = "amuleto_osso", .nome = "Amuleto de osso", .tipo = "colar", .icon = 12, .vida = 6, .desc = "Os dentes ainda batem à noite."},
		{.id = "broche_safira", .nome = "Broche de safira", .tipo = "broche", .icon = 13, .feitico = 3, .desc = "A pedra guarda uma tempestade do tamanho de um polegar."},
		{.id = "medalha_vigilia", .nome = "Medalha da Vigília", .tipo = "broche", .icon = 14, .magia = 3, .regen = 0.6f, .desc = "Dada a quem velava o Cristal. A magia volta duas vezes mais rápido."},
		{.id = "anel_rubro", .nome = "Anel rubro", .tipo = "anel", .icon = 15, .preco = 45, .atk = 2, .desc = "A pedra pulsa junto com o seu coração."},
		{.id = "chave_rei", .nome = "Chave do Rei", .tipo = "chave", .icon = 16, .desc = "Pesada e fria. Abre o portão no norte da caverna."},
		{.id = "cristal", .nome = "Cristal da Aurora", .tipo = "chave", .icon = 17, .desc = "Quente como pão recém-saído do forno. Precisa voltar para a vila."},
		{.id = "pagina", .nome = "Página rasgada", .tipo = "chave", .icon = 18, .desc = "\"O Rei guardou o Cristal para que ninguém visse a noite chegar. Ela nunca mais foi embora.\""},
		// ----- segundo ato -----
		{.id = "foice", .nome = "Foice do Ossário", .tipo = "arma", .icon = 20, .atk = 8, .ritmo = 1.12f, .alcance = 5, .postura = 1.1f, .peso = 1.1f, .poder = "vida", .desc = "Colhe um pouco de vida a cada corte. Quem a usou por último não parou a tempo."},
		{.id = "geada", .nome = "Geada", .tipo = "arma", .icon = 21, .atk = 10, .poder = "gelo", .desc = "A espada da abadessa. O frio dela deixa os inimigos lentos."},
		{.id = "martelo", .nome = "Martelo de Fole", .tipo = "arma", .icon = 22, .atk = 19, .ritmo = 1.65f, .alcance = 3, .postura = 2.6f, .peso = 1.7f, .poder = "fogo", .desc = "Pesado e lento. Abala a postura de qualquer um e ainda guarda a brasa da forja."},
		{.id = "lanca", .nome = "Lança do Meio-Dia", .tipo = "arma", .icon = 23, .atk = 13, .ritmo = 1.1f, .alcance = 13, .postura = 1.2f, .peso = 1.1f, .poder = "luz", .desc = "Alcança longe. O segundo golpe solta um raio de sol."},
		{.id = "crescente", .nome = "Lâminas do Crescente", .tipo = "arma", .icon = 24, .atk = 10, .ritmo = 0.74f, .postura = 0.8f, .peso = 0.7f, .poder = "lua", .desc = "Leves como o luar. O segundo golpe solta uma lua."},
		{.id = "vigia", .nome = "Espada do Vigia", .tipo = "arma", .icon = 25, .atk = 7, .postura = 1.3f, .desc = "Igual à do seu avô, mas afiada. O nome da sua família está gravado no punho."},
		{.id = "elmo_cav", .nome = "Elmo da Cidadela", .tipo = "elmo", .icon = 26, .def = 2, .vida = 8, .desc = "A pluma azul nunca perdeu a cor."},
		{.id = "peito_cav", .nome = "Peitoral da Cidadela", .tipo = "peito", .icon = 27, .def = 3, .vida = 6, .desc = "Polido todas as manhãs por alguém que esqueceu o motivo."},
		{.id = "escudo_sol", .nome = "Escudo do Sol", .tipo = "escudo", .icon = 28, .def = 3, .folego = 12, .desc = "Ainda está morno do último meio-dia."},
		{.id = "botas_lodo", .nome = "Botas de rã", .tipo = "botas", .icon = 29, .vel = 0.06f, .desc = "O veneno do brejo não passa por elas, e o lodo não prende os pés."},
		{.id = "capa_noite", .nome = "Capa de estrelas", .tipo = "capa", .icon = 30, .def = 1, .esquiva = 0.28f, .desc = "Um retalho do vestido dela. A esquiva volta num piscar de olhos."},
		{.id = "diadema_estrela", .nome = "Diadema da estrela", .tipo = "diadema", .icon = 31, .magia = 6, .feitico = 6, .desc = "Caiu do céu e nunca esfriou."},
		{.id = "anel_brasa", .nome = "Anel de brasa", .tipo = "anel", .icon = 32, .atk = 4, .feitico = 4, .desc = "Queima um pouco. Vale a pena."},
		{.id = "anel_folego", .nome = "Anel do corredor", .tipo = "anel", .icon = 33, .preco = 90, .folego = 30, .depois = "lodo", .desc = "O dono chegou primeiro em todas as corridas, menos na última."},
		{.id = "anel_almas", .nome = "Anel do coletor", .tipo = "anel", .icon = 34, .almas = 0.3f, .desc = "As almas vêm com mais vontade: 30% a mais."},
		{.id = "colar_cinza", .nome = "Colar de cinza", .tipo = "colar", .icon = 35, .vida = 14, .folego = 10, .desc = "Um carvão que se recusa a apagar."},
		{.id = "lasca", .nome = "Lasca estelar", .tipo = "chave", .icon = 36, .desc = "Pedaço de estrela. Tomé usa para reforçar armas, no Santuário."},
		{.id = "alma", .nome = "Alma errante", .tipo = "uso", .icon = 37, .desc = "Ainda procura alguém. Use para receber 400 almas."},
		{.id = "caco", .nome = "Caco de frasco", .tipo = "chave", .icon = 38, .desc = "O frasco de brasa ficou maior: mais um gole a cada descanso."},
		{.id = "antidoto", .nome = "Folha amarga", .tipo = "uso", .icon = 39, .preco = 12, .depois = "luzia", .desc = "Mastigue para curar o veneno. Não recomendo saborear."},
		{.id = "chama_verde", .nome = "Chama Verde", .tipo = "chave", .icon = 40, .desc = "Ardia no fundo do brejo. Cheira a chuva."},
		{.id = "chama_azul", .nome = "Chama Azul", .tipo = "chave", .icon = 41, .desc = "Ardia no alto do mosteiro. Não queima: gela."},
		{.id = "chama_rubra", .nome = "Chama Rubra", .tipo = "chave", .icon = 42, .desc = "Ardia no fundo da forja. Bate como um coração."},
		{.id = "chave_cripta", .nome = "Chave da cripta", .tipo = "chave", .icon = 43, .desc = "Tem dentes. De verdade."},
		{.id = "lagrima", .nome = "Lágrima da Noite", .tipo = "chave", .icon = 44, .desc = "Dentro dela, duas meninas correm num campo ao amanhecer. Existem três."},
		{.id = "carta", .nome = "Carta sem remetente", .tipo = "chave", .icon = 45, .desc = "\"Se você está lendo, eu não voltei. A espada fica com você. Não confie no homem que não envelhece.\""},
		{.id = "diario", .nome = "Diário do Rei", .tipo = "chave", .icon = 46, .desc = "\"Dia 9.131. Ela perguntou de novo pela irmã. Eu menti de novo.\""},
		{.id = "frasco", .nome = "Frasco de brasa", .tipo = "chave", .icon = 47, .desc = "Presente de Luzia. Beba com Q; enche de novo em qualquer fogueira."},
	};
	return all;
}

const Item* find_item(const std::string& id) {
	for (auto& i : items()) if (i.id == id) return &i;
	return nullptr;
}
const Item& item(const std::string& id) {
	auto* i = find_item(id);
	return i ? *i : items()[0];
}

const std::vector<std::pair<std::string, std::string>>& slots() {
	static const std::vector<std::pair<std::string, std::string>> s = {
		{"escudo", "Escudo"}, {"arma", "Arma"}, {"botas", "Botas"}, {"capa", "Capa"}, {"elmo", "Elmo"}, {"peito", "Peitoral"},
		{"cinto", "Cinto"}, {"diadema", "Diadema"}, {"colar", "Colar"}, {"broche", "Broche"}, {"anel", "Anel"}};
	return s;
}
bool is_slot(const std::string& t) {
	for (auto& s : slots()) if (s.first == t) return true;
	return false;
}

// Mapas desenhados com letras; cada letra é um bloco de 16x16 unidades.
// Pode editar à vontade: só mantenha todas as linhas de um mapa com o mesmo tamanho.
//
// Terreno:  . grama   , mato   * flores   = caminho   ~ água   B ponte   T árvore
//           F cerca   w poço   l lampião   x lápide   + cruz   u barril   o rocha
//           R telhado   H parede   W janela   D porta  (uma casa é RRRRR / RRRRR / HWDWH)
//           : chão da caverna   # parede   t tocha   % piso do chefe   G portão
// Coisas:   P início do jogo   e ancião   m mercadora   g guarda   c baú
//           s gosma   r gosma vermelha   b morcego   k esqueleto   X chefe
// Saídas:   1 vila <-> floresta (chega em "a")   2 floresta <-> caverna (chega em "z")
static const std::vector<std::string> VILA = {
	"TTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
	"T..,....T......*....T....,.....T",
	"T..RRRRR....,..RRRRR......*....T",
	"T..RRRRR.......RRRRR..FFFFFFF..T",
	"T..HWDWH..*....HWDWH..F*,*,*F..T",
	"T....=...u.....u.=....F,*,*,F..T",
	"T.*..=..e.....,..=....FFF.FFF..T",
	"T..l.=...........=..m...*.=.l..T",
	"T.,..======================....T",
	"T............==......,.........T",
	"T..*........l==.O...*......g...T",
	"T.....w......===============a==1",
	"T............==============a===1",
	"T..,.........P=...l.....,...l..T",
	"T.....RRRRR..==....~~~~~~......T",
	"T.....RRRRR..==...~~~~~~~~..x+.T",
	"T..*..HWDWH..==...~~~~~~~~.....T",
	"T.......======....,~~~~~~..x.x.T",
	"T..,...........*...........,...T",
	"TTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
};

static const std::vector<std::string> FLORESTA = {
	"TTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTo2oTTTTTT",
	"T....,....TTT.......T....,......TTT.z.TT.c.T",
	"T..s....*..T....s....T....r......T..=.O.*..T",
	"T..........T..........T..........T..=......T",
	"T....,...............,.......T......=l.b...T",
	"TT.......s....T.................r...=......T",
	"TTT.........TTTT.....*....TT........=...,..T",
	"T.....,....TTTTTT........TTTT...=====......T",
	"T...........TTTT....s.....TT....=......r...T",
	"T..===========...x...........l...=.........T",
	"1a==.....s...====....+.,.....*...=....TT...T",
	"1a==............==....x..........=...TTTT..T",
	"T..l.,...........=......s....=====....TT...T",
	"T.....*.........l=...........=.............T",
	"TT........~~~~~~~B~~~~~~~~...=.......,.....T",
	"TTT.....~~~~~~~~~B~~~~~~~~~..=......r......T",
	"TT.......~~~~~~~~B~~~~~~~~...=.............T",
	"T...s............=...........=....*.....b..T",
	"T........,.......=============.............T",
	"T..*........b..........,...........TTT.....T",
	"T.....TT..........s.........b.....TTcTT....T",
	"T....TTTT.....o........*...........T.TT....T",
	"T.c,..TT.....,.................r.......,...T",
	"TTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
};

static const std::vector<std::string> CAVERNA = {
	"########################################",
	"##########################t###tt3##t##t#",
	"#t####t#####t####t########%%%%%%%%%%%%##",
	"#::k::::###:::b::::c######%%%%%%%%%%%%##",
	"#:::::::###:::::o:::######%%%%%%X%%%%%##",
	"#::o::::::::::k:::::######%%%%%%%%%%%%##",
	"#:::::::###:::::::::######%%%%%%%%%%%%##",
	"#:::c:::###::o::::::######%%%%%%%%%%%%##",
	"###########:::::::::######%%%%%%%%%%%%##",
	"#############::#############t#GG#t######",
	"#############::###############::########",
	"##t####t#####::####t#######t##::##t#####",
	"#:::::::::::::::::::::::##::::::::::::##",
	"#::::b::::::::::::::::::##:::::O:::b::##",
	"#::::::::o::::::::::k:::::::::o:::::::##",
	"#:::::::::::::::::::::::::::::::::k:::##",
	"#::o::::::::k:::::::::::##::::::::::::##",
	"####::####################::::::::::o:##",
	"####::####################:::::::b::::##",
	"##t#::#t####t######t#########::#########",
	"#:::::::::::::::######t######::####t####",
	"#::::::::O::::::######:::::::::::::::::#",
	"#:::::z:::::b:::######:::k:::::o:::::::#",
	"#::::::::::o::::######:::::::::::::::c:#",
	"#:::::::::::::::######::o:::::::k::::::#",
	"######2#################################",
};

const std::vector<MapInfo>& act_two();               // mapas.cpp

const std::vector<MapInfo>& maps() {
	// luz = claridade geral; fog = cor e quantidade de névoa; tone = cor puxada nas sombras e nos claros
	static const std::vector<MapInfo> all = [] {
		std::vector<MapInfo> m = {
			{.id = "vila", .nome = "Vila de Aurora", .musica = "music_village", .linhas = VILA, .chao = '.', .luz = {0.66f, 0.62f, 0.76f}, .fog = {0.62f, 0.52f, 0.60f, 0.10f},
				.tone_low = {0.10f, 0.05f, 0.16f, 0.45f}, .tone_high = {1.08f, 1.00f, 0.88f, 0.8f}, .saidas = {{'1', {"floresta", "a"}}}, .ar = "brasa", .raios = 0.10f, .luz_heroi = 0.35f, .alcance_heroi = 1.5f},
			{.id = "floresta", .nome = "Floresta Sussurrante", .musica = "music_forest", .linhas = FLORESTA, .chao = '.', .luz = {0.46f, 0.52f, 0.66f}, .fog = {0.50f, 0.62f, 0.70f, 0.26f},
				.tone_low = {0.02f, 0.10f, 0.15f, 0.45f}, .tone_high = {1.05f, 1.03f, 0.90f, 0.8f}, .saidas = {{'1', {"vila", "a"}}, {'2', {"caverna", "z", 7}}}, .ar = "vagalume", .raios = 0.22f, .luz_heroi = 0.75f, .alcance_heroi = 1.9f},
			{.id = "caverna", .nome = "Caverna do Rei Sombrio", .musica = "music_cave", .linhas = CAVERNA, .chao = ':', .luz = {0.25f, 0.22f, 0.34f}, .fog = {0.42f, 0.36f, 0.56f, 0.13f},
				.tone_low = {0.07f, 0.02f, 0.14f, 0.40f}, .tone_high = {1.04f, 1.00f, 0.92f, 0.8f},
				.saidas = {{'2', {"floresta", "z"}}, {'3', {"santuario", "1", 15, "trono", "O trono do Rei foi arrastado muitas vezes. Há marcas no chão, mas ele não se move."}}}},
		};
		for (auto& x : act_two()) m.push_back(x);
		return m;
	}();
	return all;
}
const MapInfo& map_info(const std::string& id) {
	for (auto& m : maps()) if (m.id == id) return m;
	return maps()[0];
}

