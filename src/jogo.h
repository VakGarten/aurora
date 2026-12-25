#pragma once
// Estado do jogador: vida, itens, missão e salvamento. Acessível em todo lugar como "game".
#include "comum.h"
#include "dados.h"

struct Game {
	enum Trait { VIGOR, FOLEGO, FORCA, FE, TRAITS };
	int level = 1, hp = 14, gold = 0, souls = 0;
	int base_level = 1;                          // níveis de antes das fogueiras: crescem por igual
	int trait[TRAITS] = {0, 0, 0, 0};            // pontos escolhidos nas fogueiras
	int quest = 0;                               // primeiro ato: 0 nada, 1 aceita, 2 chefe derrotado, 3 concluída
	int cycle = 0, deaths = 0;                   // jornadas já terminadas; quedas
	int sips = 0;                                // goles que restam no frasco de brasa
	float mp = 6, stamina = 90, played = 0;
	std::map<std::string, int> bag;              // item -> quantidade
	std::map<std::string, std::string> equip;    // espaço -> item vestido
	std::set<std::string> opened;                // baús já abertos
	std::set<std::string> feitos;                // tudo o que já aconteceu na história
	std::set<std::string> fires;                 // fogueiras acesas, "mapa:coluna,linha"
	std::map<std::string, int> forge;            // arma -> reforço, de 0 a 5
	std::string fire_map, fire_at;               // último descanso
	int lost = 0;                                // almas deixadas no lugar da queda
	std::string lost_map;
	V2 lost_at;
	bool gate_open = false, met_boss = false;
	bool sky_ready = false;                      // o próximo golpe da Quebra-Mundos abre a cutscene
	std::string map_id = "vila", arrival = "P";

	float poison = 0;                            // segundos de veneno que faltam passar
	std::function<void(const std::string&)> toast = [](const std::string&) {};
	std::wstring save_path;
	bool look_in_godot = true;                   // aproveita o jogo salvo da versão em Godot

	void new_game();
	int count(const std::string& id) const;
	void give(const std::string& id, int n = 1);
	std::vector<std::string> owned() const;
	bool is_equipped(const std::string& id) const;
	std::string worn(const std::string& slot) const;
	std::string weapon() const;
	bool cosmic() const { return weapon() == "quebra_mundos"; }
	std::string use_item(const std::string& id);  // devolve o texto do que aconteceu
	void wear(const std::string& id);
	void wear_if_free(const std::string& id);
	void take_off(const std::string& slot);
	bool can_discard(const std::string& id) const;
	void discard(const std::string& id);
	std::vector<std::string> for_sale() const;

	float bonus(float Item::*stat) const;
	int bonus(int Item::*stat) const;
	bool did(const std::string& f) const { return feitos.count(f) > 0; }
	void mark(const std::string& f) { feitos.insert(f); }
	int flames() const { return did("chama:verde") + did("chama:azul") + did("chama:rubra"); }   // já devolvidas ao santuário
	int max_hp() const { return 11 + 3 * base_level + (level - base_level) + 7 * trait[VIGOR] + bonus(&Item::vida); }
	int max_mp() const { return 5 + base_level + 2 * trait[FE] + bonus(&Item::magia); }
	float max_stamina() const { return 90.0f + 9 * trait[FOLEGO] + bonus(&Item::folego); }
	int attack_power() const { return 1 + base_level + 2 * trait[FORCA] + bonus(&Item::atk) + forged(); }
	int magic_power() const { return 4 + int(base_level * 1.5f) + 3 * trait[FE] + bonus(&Item::feitico) + forged() / 2; }
	int forged() const;                          // ataque que o reforço da arma dá
	int max_sips() const { return count("frasco") ? std::min(8, 3 + count("caco")) : 0; }
	float magic_regen() const { return 0.6f + bonus(&Item::regen); }
	int defend(int damage) const;                // cada ponto de defesa segura 8%
	bool drink_potion();
	bool drink();                                // Q: primeiro o frasco, depois as poções
	int level_cost() const { return 30 + 22 * level + 3 * level * level; }
	void add_souls(int n);
	bool level_up(Trait t);
	void set_level(int n);
	void refill();                               // vida, magia, fôlego e frasco cheios
	void next_cycle();                           // nova jornada: guarda o que é seu, o mundo recomeça mais forte
	std::string objective() const;

	bool has_save() const;
	bool keep_copy() const;                      // guarda o jogo salvo ao lado, com um número, antes de recomeçar
	bool swap_copy() const;                      // troca o jogo salvo pela cópia mais nova
	void save() const;
	bool load();

private:
	void clamp();
};
extern Game game;

/// O que o console de admin pode mudar.
struct Admin {
	bool god = false;            // não perde vida
	bool endless = false;        // magia e poções não acabam
	bool ghost = false;          // atravessa paredes
	float damage = 1, speed = 1, time = 1;
	bool fps = true;             // quadros por segundo no topo da tela
	bool boxes = false;          // mostra as áreas de acerto
	bool sight = false;          // mostra o que cada inimigo está vendo
	float body = 1, foe_body = 1;                // tamanho do corpo do herói e dos inimigos, só para acertos
	float foe_speed = 1;                         // ritmo dos inimigos, dos tiros e das marcas no chão
	float phase[3] = {-1, -1, -1};               // golpe: preparo, corte e retorno em segundos (-1 = o normal da arma)
	float reach = -1, arc = 164, effort = -1;    // golpe: alcance (-1 = o da arma), abertura em graus e fôlego gasto (-1 = o da arma)
	float dash_time = 0.24f, dash_speed = 225, dash_rest = 0.6f, shield = 0.9f;   // esquiva; tempo sem levar dano depois de um golpe
};
extern Admin admin;
