#pragma once
// Tudo o que vai para a placa de vídeo (Vulkan ou OpenGL). O jogo só enche as listas
// abaixo a cada quadro; video::render() faz os passes na ordem certa.
#include "comum.h"

struct Tex { unsigned id = 0; int w = 1, h = 1; };

struct Vertex { V2 pos, uv; Col color; float fx[4] = {0, 0, 0, 0}; };
/// Vértice com profundidade, para os cacos de vidro da cutscene.
struct Glass { float pos[4]; V2 uv; Col color; float fx[4]; };

/// Lista de retângulos com imagem, desenhados na ordem em que entram.
struct Batch {
	struct Run { Tex* tex; int from, count; };
	std::vector<Vertex> v;
	std::vector<Run> runs;
	void clear() { v.clear(); runs.clear(); }
	void quad(Tex* t, const Vertex (&q)[4]);
	/// "src" em pixels da imagem; "dst" em unidades do jogo.
	void image(Tex* t, Rect src, Rect dst, Col c = WHITE, bool flip = false);
	void whole(Tex* t, V2 at, Col c = WHITE);        // a imagem inteira, 1 pixel por unidade
	void rect(Rect r, Col c);
};

struct LightSpot {
	V2 pos;
	Col color;
	float reach;                                     // alcance em unidades
	const std::vector<float>* walls = nullptr;       // distância da parede em RAYS direções
};

namespace video {
constexpr float W = 320, H = 180;                    // tamanho da tela em unidades
constexpr int RAYS = 512;

/// Efeitos que podem ser ligados e desligados no console (comando "shader").
struct Switches { bool luz = true, sombra = true, agua = true, reflexo = true, vento = true, nevoa = true, brilho = true, cor = true, tubo = false, relevo = true, raios = true, molhado = true, feixes = true, calor = true, nuvens = true; };
extern Switches on;

struct Scene {
	V2 cam;
	V2i cells;
	Tex *mask = nullptr, *base = nullptr, *path = nullptr, *arena = nullptr;
	Col liquid[4]{{0.075f, 0.15f, 0.27f, 1}, {0.16f, 0.36f, 0.47f, 1}, {0.38f, 0.62f, 0.68f, 1}, {0.74f, 0.87f, 0.86f, 1}};   // fundo, meio, claro e espuma
	float liquid_kind = 0;                           // 0 água, 1 veneno, 2 lava, 3 abismo de estrelas
	Col ambient, fog{0, 0, 0, 0}, tone_low{0, 0, 0, 0}, tone_high{1, 1, 1, 0};
	float hurt = 0, danger = 0, rays = 0, wet = 0, polish = 0, heat = 0;
	V2 wave_at, rift_at;
	float wave_r = 0, wave_k = 0, rift_r = 1, rift_k = 0;
	std::vector<LightSpot> lights;
	bool ready = false;
};
extern Scene scene;
extern Batch shadows, mirror, walls, world, ui;      // de baixo para cima
extern float clock;

/// O que a cutscene liga (src/cena.cpp). Os Col são só quatro números; veja o significado em shaders/comum.glsl.
struct Cine {
	bool on = false;
	bool space = false;                              // desenha o espaço atrás de tudo
	bool world = true;                               // desenha o mundo (inteiro, ou em cacos se "glass" tiver algo)
	V2 look{160, 90};                                // ponto do mundo que fica no meio da tela
	float near_by = 1, roll = 0;                     // aproximação e inclinação da câmera
	struct Block {
		Col world{1, 1, 1, 0}, space{0, 1, 0, 1}, galaxy{0, 0, 60, 0}, galaxy2{0, 0, 0.5f, 0}, planet{0, 0, 20, 0}, nova{0, 0, 1, 0}, fx{0, 0, 0, 0}, shock{0, 0, 0, 0}, view{160, 90, 0, 0};
	} b;
	Batch far_art, far_light, art, light, top_art, top_light;   // espaço < far_art < far_light < mundo < art < light < top_art < top_light
	std::vector<Glass> glass;
	void clear();
	/// Ponto do mundo -> ponto da tela, já com a aproximação.
	V2 at(V2 p) const;
};
extern Cine cine;

bool init(bool test, const std::string& want, std::string& error);
std::string engine(std::string* note = nullptr);
void resize(int w, int h);
bool reload_shaders(std::string& error);             // recompila os .glsl sem fechar o jogo
int zoom();                                          // pixels por unidade
V2 to_game(int x, int y);                            // ponto da janela em unidades do jogo
void render(float dt, bool vsync);
bool photo(const std::wstring& path);                // salva a tela em PNG
int errors(std::string& last);                       // erros avisados pelo driver
std::string card();                                  // nome da placa e versão do Vulkan ou do OpenGL
void close();

Tex* tex(const std::string& name);                   // art/<name>.png, guardada depois da primeira vez
void forget(const std::string& name);                // tira da memória uma imagem que só volta a aparecer bem depois
Tex* white();
Tex* blob();                                         // mancha redonda para sombras de contato
Tex* make(int w, int h, const std::vector<uint8_t>& rgba);
void drop(Tex* t);
}  // namespace video

enum Align { ESQ, CENTRO, DIR };
namespace font {
float width(const std::string& s);
std::vector<std::string> wrap(const std::string& s, float w);
/// Uma linha de texto com sombra. (x, y) é o canto de cima; "w" só importa para alinhar.
void draw(Batch& b, float x, float y, const std::string& s, Col c, float w = 0, Align a = ESQ, int size = 1, bool shadow = true);
int length(const std::string& s);                    // letras, não bytes
std::string head(const std::string& s, int letters);
}  // namespace font
