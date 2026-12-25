#pragma once
// Barras, diálogos com retrato, menus, inventário, loja e avisos.
#include "corrotina.h"
#include "video.h"

namespace ui {
void box(const std::string& art, float margin, Rect r, Col c = WHITE);
void half(const std::string& art, V2 at, Col c = WHITE, bool flip = false);
void liquid(int kind, Rect r, float value, float ghost = 0);
void text(float x, float y, const std::string& s, Col c, float w = 0, Align a = ESQ);
void window(Rect r);
}  // namespace ui

/// Uma fala. Sem "who", quem fala é o dono da conversa.
struct Line {
	std::string who, text;
	bool feel = false;
	Line(const char* t) : text(t) {}
	Line(std::string t) : text(std::move(t)) {}
	Line(std::string w, std::string t, bool f = false) : who(std::move(w)), text(std::move(t)), feel(f) {}
};
using Lines = std::vector<Line>;
using Options = std::vector<std::string>;

/// Inventário e loja na mesma janela.
struct Bag {
	bool open = false, shop = false, bought = false, asking = false;
	std::vector<std::string> list;
	int tab = 0, top = 0, sel = 0;
	std::string on_slot;                         // espaço de equipamento em foco; "" = mochila
	std::string note;
	Col note_color;
	float age = 0, pop = 0;
	Signal closed;
	void show(bool as_shop);
	void update(float dt);
	void draw();
	std::string current() const;
private:
	void close();
	void refresh();
	void pick(const std::string& slot, int i);
	void go(V2 d);
	void moved();
	void set_tab(int i);
	void act();
	void ask_discard();
	void discard();
	void say(const std::string& t, Col c = GOLD) { note = t; note_color = c; }
	V2 cell(int i) const;
	void slot(V2 p, const std::string& id, bool focus, bool lit, Col tint = WHITE);
	void draw_stats();
	void draw_info();
};

struct Hud {
	enum Mode { NONE, PAGE, MENU, BAG, KEYS, TALE } mode = NONE;
	Bag bag;
	bool bars = false;
	float black = 0;                             // escurecimento da tela, de 0 a 1

	/// Mostra falas, uma por vez. "icon" troca o retrato pela figura de um item.
	Task<void> say(std::string who, Lines lines, int icon = -1);
	/// Fala com opções; devolve o número da escolhida.
	Task<int> ask(std::string who, std::string text, Options opts);
	/// Menu de tela cheia. Sem título, mostra o logotipo. Deixa o jogo pausado.
	Task<int> menu(std::string title, std::string sub, Options opts, float dim = 0.7f, int start = 0);
	Task<int> traits(int start);
	/// Páginas de texto sobre o céu escuro, para os finais.
	Task<void> tale(std::vector<std::string> pages);
	/// "Você morreu", com as almas que ficaram para trás.
	Task<void> death(int lost);
	void banner(const std::string& t, Col c);    // letreiro grande no meio da tela
	void shout(const std::string& who, const std::string& t);   // legenda curta no meio da luta
	Task<void> open_bag();
	Task<bool> open_shop();
	Task<void> show_keys();
	Task<void> fade(float to);
	void toast(const std::string& t);

	void update(float dt);
	void draw();
	Options options;
	int sel = 0;

private:
	std::string title, sub, who, text, toast_text;
	float dim = 0, age = 0, typed = 0, rise = 1, blink = 2, mouth = 0, time = 0, toast_age = 9;
	float hp_ghost = 1, hurt = 0;
	int last_hp = 0, icon = -1, face = 0, dead_souls = 0;
	std::string banner_text, shout_who, shout_text;
	Col banner_color;
	float banner_age = 9, shout_age = 9, dead_age = -1, soul_count = 0, tired = 0;
	bool feel = false, page_up = false, sheet = false;
	V2 last_mouse;
	Signal chosen, keys_closed;
	Task<int> page(std::string who, std::string text, Options opts, bool feel, int icon);
	void close_page();
	void talks(const std::string& who, bool on);
	Rect options_box() const;
	int rows() const { return mode == MENU ? std::min(7, (int)options.size()) : (int)options.size(); }
	int first_row() const { return std::clamp(sel - 3, 0, (int)options.size() - rows()); }
	bool asking() const { return mode == MENU || (mode == PAGE && !options.empty() && typed >= font::length(text)); }
	void draw_bars();
	void draw_page();
	void draw_menu();
	void draw_traits();
	float row_h() const { return sheet ? 23.0f : 12.0f; }
	void draw_keys();
	void draw_tale();
	void draw_banner();
};
extern Hud hud;
