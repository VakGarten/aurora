#pragma once
// Itens, mapas, inscrições e baús do jogo.
#include "comum.h"

struct Item {
	std::string id, nome, tipo;      // tipo: "uso", "chave" ou o nome de um espaço
	int icon = 0, preco = 0;
	int atk = 0, def = 0, vida = 0, magia = 0, feitico = 0, cura = 0, folego = 0;
	float regen = 0, vel = 0, esquiva = 0, almas = 0;
	float ritmo = 1, alcance = 0, postura = 1, peso = 1;   // só armas: duração do golpe, alcance extra, abalo no chefe e custo de fôlego
	std::string poder;               // só armas: "vida", "gelo", "fogo", "luz" ou "lua"
	std::string depois;              // só aparece na loja depois deste feito
	bool segredo = false;            // só aparece pelo console: não vem em "dar tudo", loja ou baú
	std::string desc;
};
const std::vector<Item>& items();                    // na ordem do inventário
const Item* find_item(const std::string& id);        // nullptr se não existir
const Item& item(const std::string& id);
const std::vector<std::pair<std::string, std::string>>& slots();   // espaço -> nome bonito
bool is_slot(const std::string& tipo);

/// Passagem para outro mapa. Com "feito", fica fechada até esse feito acontecer.
struct Exit {
	std::string map, at;
	int tile = -1;                   // desenho na parede: 7 caverna, 14 passagem, 15 escada
	std::string feito, fechado;      // o que falta e o que se lê enquanto está fechada
	std::string marca;               // feito que atravessar esta passagem registra (atalhos)
};
/// Água, veneno, lava ou abismo, conforme "tipo" (0, 1, 2, 3).
struct Liquid { Col fundo{0.075f, 0.15f, 0.27f, 1}, meio{0.16f, 0.36f, 0.47f, 1}, claro{0.38f, 0.62f, 0.68f, 1}, espuma{0.74f, 0.87f, 0.86f, 1}; int tipo = 0; };
struct MapInfo {
	std::string id, nome, musica;
	std::vector<std::string> linhas;
	char chao;
	Col luz, fog, tone_low, tone_high;
	std::map<char, Exit> saidas;
	std::string arte;                              // sufixo de chao_, trilha_, arena_ e tiles_; vazio = desenho do primeiro ato
	std::map<char, std::string> coisas;            // letra -> o que nasce ali (veja World::place)
	std::string ar = "poeira";                     // o que flutua no ar
	float raios = 0, luz_heroi = 0.95f, alcance_heroi = 2.0f;
	int arvore = 0, enfeite = 0;                   // desenho de "T" em grandes.png; enfeites por mil blocos de chão
	std::vector<std::string> enfeites;
	Liquid liquido;
	bool raso = false;                             // dá para andar no líquido (devagar)
	int ato = 1;
};
const std::vector<MapInfo>& maps();
const MapInfo& map_info(const std::string& id);
const std::vector<std::string>& chest_loot(const std::string& key);
const std::string& stone_text(const std::string& key);           // o que está gravado na pedra "mapa:coluna,linha"

/// Fogueiras acesas aparecem no menu de viagem com este nome.
std::string fire_name(const std::string& key);
std::vector<std::string> all_fires();
