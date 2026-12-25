#include "video.h"
#include "gl.h"
#include <wincodec.h>
#include <wrl/client.h>
#include <sstream>
using Microsoft::WRL::ComPtr;

// ---------- listas ----------

void Batch::quad(Tex* t, const Vertex (&q)[4]) {
	if (!t) return;
	if (runs.empty() || runs.back().tex != t) runs.push_back({t, (int)v.size(), 0});
	for (int i : {0, 1, 2, 2, 1, 3}) v.push_back(q[i]);
	runs.back().count += 6;
}

void Batch::image(Tex* t, Rect s, Rect d, Col c, bool flip) {
	if (!t) return;
	float u0 = s.x / t->w, u1 = (s.x + s.w) / t->w, v0 = s.y / t->h, v1 = (s.y + s.h) / t->h;
	if (flip) std::swap(u0, u1);
	Vertex q[4] = {{{d.x, d.y}, {u0, v0}, c}, {{d.x + d.w, d.y}, {u1, v0}, c}, {{d.x, d.y + d.h}, {u0, v1}, c}, {{d.x + d.w, d.y + d.h}, {u1, v1}, c}};
	quad(t, q);
}

void Batch::whole(Tex* t, V2 p, Col c) { image(t, {0, 0, (float)t->w, (float)t->h}, {p.x, p.y, (float)t->w, (float)t->h}, c); }
void Batch::rect(Rect r, Col c) { if (r.w > 0 && r.h > 0) image(video::white(), {0, 0, 1, 1}, r, c); }

namespace video {
Switches on;
Scene scene;
Cine cine;
Batch shadows, mirror, walls, world, ui;
float clock = 0;

// Todas as imagens guardam a primeira linha em cima, como nos PNG. O OpenGL faz o
// contrário só na janela, por isso o último passe vira a imagem (Pass::flip).
struct Target {
	GLuint tex[3] = {}, fbo = 0, depth = 0;
	int w = 0, h = 0;
};
struct Frame {                                   // igual a shaders/comum.glsl
	float cam[2], zoom, time;
	float cells[2], light_from[2];
	float light_size[2], hurt, danger;
	Col ambient, fog, tone_low, tone_high, wave, rift, extra;
	float sw[12];
	Col liquid[4], liquid_more;
};
struct Pass { float size[2], from[2], scale, flip, pad[2]; };
enum Sampler { POINT, POINT_WRAP, SOFT, SOFT_WRAP };

static HDC dc = nullptr;
static HGLRC rc = nullptr;
static BOOL(WINAPI* swap_interval)(int) = nullptr;
static int win_w = 1280, win_h = 720, k = 0;
static Target t_shadow, t_mirror, t_light, t_scene, t_final, t_bloom[5], t_space, t_snap, t_cine;
static GLuint vao_flat = 0, vao_glass = 0, vao_none = 0, vb_flat = 0, vb_glass = 0, ub[3] = {}, samplers[4] = {}, ray_tex = 0;
constexpr int ROWS = 48;                         // focos com sombra ao mesmo tempo
static std::map<std::string, GLuint> programs;
static std::map<std::string, Tex> loaded;
static ComPtr<IWICImagingFactory> wic;
static int error_count = 0;
static std::string error_text;

// ---------- imagens ----------

static GLuint texture(int w, int h, GLenum inner, GLenum format, GLenum type, const void* px) {
	GLuint id;
	glGenTextures(1, &id);
	glActiveTexture(GL_TEXTURE_0);
	glBindTexture(GL_TEXTURE_2D, id);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, inner, w, h, 0, format, type, px);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	return id;
}

Tex* make(int w, int h, const std::vector<uint8_t>& px) { return new Tex{texture(w, h, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, px.data()), w, h}; }
void drop(Tex* t) {
	if (!t) return;
	if (t->id) glDeleteTextures(1, &t->id);
	delete t;
}

Tex* tex(const std::string& name) {
	auto it = loaded.find(name);
	if (it != loaded.end()) return &it->second;
	Tex& t = loaded[name];
	ComPtr<IWICBitmapDecoder> dec;
	ComPtr<IWICBitmapFrameDecode> fr;
	ComPtr<IWICFormatConverter> conv;
	std::string path = "art/" + name + ".png", file = read_asset(path);
	ComPtr<IWICStream> flow;
	UINT w = 1, h = 1;
	std::vector<uint8_t> px(4, 255);
	if (!file.empty() && SUCCEEDED(wic->CreateStream(&flow)) && SUCCEEDED(flow->InitializeFromMemory((BYTE*)file.data(), (DWORD)file.size())) &&
		SUCCEEDED(wic->CreateDecoderFromStream(flow.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &dec)) && SUCCEEDED(dec->GetFrame(0, &fr)) &&
		SUCCEEDED(wic->CreateFormatConverter(&conv)) &&
		SUCCEEDED(conv->Initialize(fr.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) {
		conv->GetSize(&w, &h);
		px.resize(size_t(w) * h * 4);
		conv->CopyPixels(nullptr, w * 4, (UINT)px.size(), px.data());
	} else {
		error_count++;
		error_text = "Imagem não encontrada: " + path;
		OutputDebugStringW(wide(error_text + "\n").c_str());
	}
	t.w = (int)w;
	t.h = (int)h;
	t.id = texture(t.w, t.h, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
	return &t;
}

void forget(const std::string& name) {
	auto it = loaded.find(name);
	if (it == loaded.end()) return;
	glDeleteTextures(1, &it->second.id);
	loaded.erase(it);
}

Tex* white() {
	static Tex* t = make(1, 1, {255, 255, 255, 255});
	return t;
}
Tex* blob() {
	static Tex* t = [] {
		std::vector<uint8_t> px(32 * 32 * 4, 0);
		for (int y = 0; y < 32; y++)
			for (int x = 0; x < 32; x++) {
				float d = V2(x - 15.5f, y - 15.5f).len() / 16.0f;
				px[(y * 32 + x) * 4 + 3] = (uint8_t)(255 * std::clamp((1.0f - d) / 0.55f, 0.0f, 1.0f));
			}
		return make(32, 32, px);
	}();
	return t;
}

// ---------- preparo ----------

static void target(Target& t, int w, int h, GLenum inner, int count = 1, bool depth = false) {
	if (t.w == w && t.h == h) return;
	if (t.fbo) {
		glDeleteFramebuffers(1, &t.fbo);
		glDeleteTextures(3, t.tex);
		if (t.depth) glDeleteRenderbuffers(1, &t.depth);
	}
	t = {};
	t.w = w;
	t.h = h;
	glGenFramebuffers(1, &t.fbo);
	glBindFramebuffer(GL_FBO, t.fbo);
	GLenum list[3] = {GL_COLOR_0, GL_COLOR_0 + 1, GL_COLOR_0 + 2};
	for (int i = 0; i < count; i++) {
		t.tex[i] = texture(w, h, inner, GL_RGBA, GL_FLOAT, nullptr);
		glFramebufferTexture2D(GL_FBO, list[i], GL_TEXTURE_2D, t.tex[i], 0);
	}
	if (depth) {
		glGenRenderbuffers(1, &t.depth);
		glBindRenderbuffer(GL_RBO, t.depth);
		glRenderbufferStorage(GL_RBO, GL_DEPTH24, w, h);
		glFramebufferRenderbuffer(GL_FBO, GL_DEPTH_AT, GL_RBO, t.depth);
	}
	glDrawBuffers(count, list);
	if (glCheckFramebufferStatus(GL_FBO) != GL_FBO_OK) { error_count++; error_text = "alvo de desenho incompleto"; }
}

/// Compila uma função de um .glsl. Todo arquivo enxerga o comum.glsl.
static GLuint compile(GLenum kind, const std::string& file, const std::string& entry, std::string& error) {
	std::string common = read_asset("shaders/comum.glsl"), body = read_asset("shaders/" + file);
	if (common.empty() || body.empty()) { error += file + ": arquivo não encontrado\n"; return 0; }
	std::string code = std::string("#version 430 core\n") + (kind == GL_VERTEX ? "#define VERTEX\n" : "") + "#line 1 1\n" + common + "\n#line 1 2\n" + body + "\nvoid main() { " + entry + "(); }\n";
	const char* text = code.c_str();
	GLuint s = glCreateShader(kind);
	glShaderSource(s, 1, &text, nullptr);
	glCompileShader(s);
	GLint ok = 0;
	glGetShaderiv(s, GL_COMPILED, &ok);
	if (ok) return s;
	char log[2048] = "";
	glGetShaderInfoLog(s, sizeof log, nullptr, log);
	error += file + " (" + entry + "): " + log + "\n";
	glDeleteShader(s);
	return 0;
}

bool reload_shaders(std::string& error) {
	struct Entry { const char *file, *name, *vertex; };
	static const Entry LIST[] = {
		{"luz.glsl", "ps_luz", "vs_main"}, {"chao.glsl", "ps_chao", "vs_main"}, {"sprite.glsl", "ps_sprite", "vs_main"}, {"sprite.glsl", "ps_puro", "vs_main"},
		{"sprite.glsl", "ps_sombra", "vs_main"}, {"sprite.glsl", "ps_ui", "vs_main"}, {"pos.glsl", "ps_claro", "vs_full"}, {"pos.glsl", "ps_desce", "vs_full"},
		{"pos.glsl", "ps_sobe", "vs_full"}, {"pos.glsl", "ps_final", "vs_full"}, {"pos.glsl", "ps_janela", "vs_full"}, {"espaco.glsl", "ps_espaco", "vs_full"},
		{"cena.glsl", "ps_mundo", "vs_main"}, {"cena.glsl", "ps_copia", "vs_full"}, {"cena.glsl", "ps_cena", "vs_main"}, {"cena.glsl", "ps_traco", "vs_main"},
		{"cena.glsl", "ps_caco", "vs_caco"}, {"cena.glsl", "ps_cine", "vs_full"}};
	std::map<std::string, GLuint> fresh, vertex;
	for (const char* v : {"vs_main", "vs_full", "vs_caco"}) vertex[v] = compile(GL_VERTEX, "vertice.glsl", v, error);
	bool good = error.empty();
	for (auto& e : LIST) {
		if (!good) break;
		GLuint f = compile(GL_FRAGMENT, e.file, e.name, error);
		if (!f) { good = false; break; }
		GLuint p = fresh[e.name] = glCreateProgram();
		glAttachShader(p, vertex[e.vertex]);
		glAttachShader(p, f);
		glLinkProgram(p);
		glDeleteShader(f);
		GLint ok = 0;
		glGetProgramiv(p, GL_LINKED, &ok);
		if (!ok) {
			char log[2048] = "";
			glGetProgramInfoLog(p, sizeof log, nullptr, log);
			error += std::string(e.name) + ": " + log + "\n";
			good = false;
		}
	}
	for (auto& [n, v] : vertex) if (v) glDeleteShader(v);
	if (good) std::swap(programs, fresh);        // só troca quando tudo compilou
	for (auto& [n, p] : fresh) glDeleteProgram(p);
	return good;
}

static void APIENTRY complain(GLenum, GLenum type, GLuint, GLenum, GLsizei, const GLchar* text, const void*) {
	if (type != GL_DEBUG_ERROR) return;
	error_count++;
	error_text = text;
	OutputDebugStringA((std::string("OpenGL: ") + text + "\n").c_str());
}

static void layout(GLuint& vao, GLuint& vb, int first, size_t stride, std::initializer_list<size_t> offsets) {
	glGenVertexArrays(1, &vao);
	glGenBuffers(1, &vb);
	glBindVertexArray(vao);
	glBindBuffer(GL_ARRAY_BUF, vb);
	const int sizes[4] = {first, 2, 4, 4};
	int i = 0;
	for (size_t o : offsets) {
		glEnableVertexAttribArray(i);
		glVertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE, (GLsizei)stride, (const void*)o);
		i++;
	}
}

bool init(HWND__* win, bool test, std::string& error) {
	(void)CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) { error = "WIC não disponível"; return false; }
	dc = GetDC(win);
	PIXELFORMATDESCRIPTOR pf{sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
	int n = ChoosePixelFormat(dc, &pf);
	if (!n || !SetPixelFormat(dc, n, &pf)) { error = "Não foi possível criar a tela"; return false; }
	HGLRC first = wglCreateContext(dc);          // um contexto simples, só para pedir o moderno
	if (!first || !wglMakeCurrent(dc, first)) { error = "O OpenGL não iniciou nesta placa de vídeo"; return false; }
	auto create = (HGLRC(WINAPI*)(HDC, HGLRC, const int*))wglGetProcAddress("wglCreateContextAttribsARB");
	bool debug = test;
#ifdef _DEBUG
	debug = true;
#endif
	const int want[] = {0x2091, 4, 0x2092, 3, 0x9126, 1, 0x2094, debug ? 1 : 0, 0};      // versão 4.3, núcleo, avisos de erro
	rc = create ? create(dc, nullptr, want) : nullptr;
	wglMakeCurrent(nullptr, nullptr);
	wglDeleteContext(first);
	if (!rc || !wglMakeCurrent(dc, rc) || !gl::load()) { error = "O jogo precisa de OpenGL 4.3. Atualize o driver da placa de vídeo."; return false; }
	swap_interval = (BOOL(WINAPI*)(int))wglGetProcAddress("wglSwapIntervalEXT");
	if (debug) {
		glEnable(GL_DEBUG_OUT);
		glEnable(GL_DEBUG_SYNC);
		glDebugMessageCallback(complain, nullptr);
	}
	if (!reload_shaders(error)) return false;

	layout(vao_flat, vb_flat, 2, sizeof(Vertex), {offsetof(Vertex, pos), offsetof(Vertex, uv), offsetof(Vertex, color), offsetof(Vertex, fx)});
	layout(vao_glass, vb_glass, 4, sizeof(Glass), {offsetof(Glass, pos), offsetof(Glass, uv), offsetof(Glass, color), offsetof(Glass, fx)});
	glGenVertexArrays(1, &vao_none);
	glGenBuffers(3, ub);
	for (int i = 0; i < 3; i++) glBindBufferBase(GL_UNIFORM_BUF, i, ub[i]);
	glGenSamplers(4, samplers);
	for (int i = 0; i < 4; i++) {
		GLint wrap = i % 2 ? GL_REPEAT : GL_CLAMP_EDGE, filter = i < 2 ? GL_NEAREST : GL_LINEAR;
		glSamplerParameteri(samplers[i], GL_TEXTURE_MIN_FILTER, filter);
		glSamplerParameteri(samplers[i], GL_TEXTURE_MAG_FILTER, filter);
		glSamplerParameteri(samplers[i], GL_TEXTURE_WRAP_S, wrap);
		glSamplerParameteri(samplers[i], GL_TEXTURE_WRAP_T, wrap);
	}
	ray_tex = texture(RAYS, ROWS, GL_TEX_R32F, GL_RED, GL_FLOAT, nullptr);
	RECT r;
	GetClientRect(win, &r);
	resize(r.right, r.bottom);
	return true;
}

std::string card() { return std::string((const char*)glGetString(GL_RENDERER)) + ", OpenGL " + (const char*)glGetString(GL_VERSION); }
int errors(std::string& last) { last = error_text; return error_count; }

void resize(int w, int h) {
	if (!rc || w < 1 || h < 1) return;
	win_w = w;
	win_h = h;
	// Número par de pixels por unidade: assim cada pixel da arte fica inteiro.
	float fit = std::min(w / W, h / H);
	k = std::clamp((int)std::ceil(fit / 2.0f - 0.01f) * 2, 2, 12);
	int sw = (int)W * k, sh = (int)H * k;
	target(t_shadow, sw, sh, GL_TEX_R8);
	target(t_mirror, sw, sh, GL_RGBA8);
	target(t_scene, sw, sh, GL_TEX_RGBA16F);
	target(t_final, sw, sh, GL_RGBA8);
	target(t_light, (int)W * 2 + 4, (int)H * 2 + 4, GL_TEX_RGBA16F, 3);
	for (int i = 0; i < 5; i++) target(t_bloom[i], 320 >> i, 180 >> i, GL_TEX_RGBA16F);
	target(t_space, 640, 360, GL_TEX_RGBA16F);
	target(t_snap, sw, sh, GL_RGBA8);
	target(t_cine, sw, sh, GL_TEX_RGBA16F, 1, true);
}

int zoom() { return k; }

static Rect picture() {        // onde a imagem fica dentro da janela
	float s = std::min(win_w / W, win_h / H);
	float w = std::round(W * s), h = std::round(H * s);
	return {std::floor((win_w - w) / 2), std::floor((win_h - h) / 2), w, h};
}

V2 to_game(int x, int y) {
	Rect r = picture();
	return {(x - r.x) / r.w * W, (y - r.y) / r.h * H};
}

void Cine::clear() {
	for (Batch* x : {&far_art, &far_light, &art, &light, &top_art, &top_light}) x->clear();
	glass.clear();
}
V2 Cine::at(V2 p) const {
	V2 d = (p - look) * near_by;
	float c = std::cos(roll), s = std::sin(roll);
	return V2(W / 2, H / 2) + V2(d.x * c - d.y * s, d.x * s + d.y * c);
}

// ---------- quadro ----------

enum Mix { NONE, ALPHA, ADD, MAX, PRE };
static void mixing(Mix m) {
	if (m == NONE) return glDisable(GL_BLEND);
	glEnable(GL_BLEND);
	glBlendEquation(m == MAX ? GL_EQ_MAX : GL_EQ_ADD);
	if (m == ALPHA) glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
	else if (m == PRE) glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
	else glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
}

template <class X> static void fill(int slot, const X& v) {
	glBindBuffer(GL_UNIFORM_BUF, ub[slot]);
	glBufferData(GL_UNIFORM_BUF, sizeof v, &v, GL_STREAM);
}

static void aim(const Target& t, V2 from, float scale, Mix m) {
	glBindFramebuffer(GL_FBO, t.fbo);
	glViewport(0, 0, t.w, t.h);
	mixing(m);
	fill(1, Pass{{(float)t.w, (float)t.h}, {from.x, from.y}, scale, 1, {}});
}
static void wipe(int i, float r, float g, float b, float a) {
	const float c[4] = {r, g, b, a};
	glClearBufferfv(GL_COLOR, i, c);
}

static void see(int slot, GLuint id, Sampler s = POINT) {
	glActiveTexture(GL_TEXTURE_0 + slot);
	glBindTexture(GL_TEXTURE_2D, id);
	glBindSampler(slot, samplers[s]);
}

static void draw(const Batch& b, const char* ps, bool own = true) {
	if (b.v.empty()) return;
	glBindVertexArray(vao_flat);
	glBindBuffer(GL_ARRAY_BUF, vb_flat);
	glBufferData(GL_ARRAY_BUF, b.v.size() * sizeof(Vertex), b.v.data(), GL_STREAM);
	glUseProgram(programs[ps]);
	for (auto& r : b.runs) {
		if (own) see(0, r.tex->id);
		glDrawArrays(GL_TRIANGLES, r.from, r.count);
	}
}

static void full(const char* ps, GLuint from, Sampler s = SOFT) {
	see(0, from, s);
	glBindVertexArray(vao_none);
	glUseProgram(programs[ps]);
	glDrawArrays(GL_TRIANGLES, 0, 3);
}

static Batch light_quads, ground_quad;

static void lights() {
	light_quads.clear();
	static std::vector<float> rays;
	rays.assign(RAYS * ROWS, 1e6f);
	int row = 0;
	for (auto& l : scene.lights) {
		float at = -1;
		if (l.walls && row < ROWS) {
			memcpy(rays.data() + size_t(row) * RAYS, l.walls->data(), RAYS * 4);
			at = (float)row++;
		}
		Vertex q[4];
		for (int i = 0; i < 4; i++) {
			q[i].uv = {i % 2 ? 1.0f : -1.0f, i / 2 ? 1.0f : -1.0f};
			q[i].pos = l.pos + q[i].uv * l.reach;
			q[i].color = l.color;
			q[i].fx[0] = at;
			q[i].fx[1] = l.reach;
		}
		light_quads.quad(white(), q);
	}
	glActiveTexture(GL_TEXTURE_0);
	glBindTexture(GL_TEXTURE_2D, ray_tex);
	if (row) glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, RAYS, row, GL_RED, GL_FLOAT, rays.data());
}

/// O claro da imagem espalhado em cinco tamanhos; o resultado fica em t_bloom[0].
static void glow(GLuint from) {
	aim(t_bloom[0], {}, 1, NONE);
	full("ps_claro", from);
	for (int i = 1; i < 5; i++) {
		aim(t_bloom[i], {}, 1, NONE);
		full("ps_desce", t_bloom[i - 1].tex[0]);
	}
	for (int i = 3; i >= 0; i--) {
		aim(t_bloom[i], {}, 1, ADD);
		full("ps_sobe", t_bloom[i + 1].tex[0]);
	}
}

static void film() {
	fill(2, cine.b);
	const V2 none;
	if (cine.space) {
		aim(t_space, none, 1, NONE);
		full("ps_espaco", white()->id);
	}
	if (cine.world) {
		aim(t_snap, none, (float)k, NONE);
		Vertex q[4];
		for (int i = 0; i < 4; i++) {            // sobra em volta, para o tremor não mostrar a beirada
			q[i].uv = {i % 2 ? 1.6f : -0.6f, i / 2 ? 1.6f : -0.6f};
			q[i].pos = cine.at(scene.cam + V2(q[i].uv.x * W, q[i].uv.y * H));
		}
		static Batch b;
		b.clear();
		static Tex shot;
		shot.id = t_final.tex[0];
		b.quad(&shot, q);
		draw(b, "ps_mundo");
	}
	aim(t_cine, none, (float)k, NONE);
	wipe(0, 0, 0, 0, 1);
	if (cine.space) full("ps_copia", t_space.tex[0], POINT);
	mixing(ALPHA);
	draw(cine.far_art, "ps_cena");
	mixing(ADD);
	draw(cine.far_light, "ps_traco");
	if (cine.world && cine.glass.empty()) {
		mixing(NONE);
		full("ps_copia", t_snap.tex[0], POINT);
	} else if (!cine.glass.empty()) {
		mixing(ALPHA);
		const float far_away = 1;
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glClearBufferfv(GL_DEPTH, 0, &far_away);
		see(0, t_snap.tex[0]);
		see(2, t_space.tex[0], SOFT_WRAP);
		glBindVertexArray(vao_glass);
		glBindBuffer(GL_ARRAY_BUF, vb_glass);
		glBufferData(GL_ARRAY_BUF, cine.glass.size() * sizeof(Glass), cine.glass.data(), GL_STREAM);
		glUseProgram(programs["ps_caco"]);
		glDrawArrays(GL_TRIANGLES, 0, (GLsizei)cine.glass.size());
		glDisable(GL_DEPTH_TEST);
	}
	mixing(ALPHA);
	draw(cine.art, "ps_cena");
	mixing(ADD);
	draw(cine.light, "ps_traco");
	mixing(ALPHA);
	draw(cine.top_art, "ps_cena");
	mixing(ADD);
	draw(cine.top_light, "ps_traco");
	glow(t_cine.tex[0]);
	aim(t_final, none, (float)k, NONE);
	see(1, t_bloom[0].tex[0], SOFT);
	full("ps_cine", t_cine.tex[0], POINT);
}

void render(float dt, bool vsync) {
	clock += dt;
	if (!rc) return;
	V2 lf{std::floor(scene.cam.x), std::floor(scene.cam.y)};
	Frame f{{scene.cam.x, scene.cam.y}, (float)k, clock, {(float)scene.cells.x, (float)scene.cells.y}, {lf.x, lf.y}, {(float)t_light.w, (float)t_light.h}, scene.hurt, scene.danger};
	f.ambient = scene.ambient; f.fog = scene.fog; f.tone_low = scene.tone_low; f.tone_high = scene.tone_high;
	f.wave = {scene.wave_at.x, scene.wave_at.y, scene.wave_r, scene.wave_k};
	f.rift = {scene.rift_at.x, scene.rift_at.y, scene.rift_r, scene.rift_k};
	f.extra = {scene.rays, 0, 0, 0};
	std::copy(scene.liquid, scene.liquid + 4, f.liquid);
	f.liquid_more = {scene.liquid_kind, 0, 0, 0};
	const bool s[] = {on.luz, on.sombra, on.agua, on.reflexo, on.vento, on.nevoa, on.brilho, on.cor, on.tubo, on.relevo, on.raios};
	for (int i = 0; i < 11; i++) f.sw[i] = s[i] ? 1.0f : 0.0f;
	f.sw[11] = 0;
	fill(0, f);
	Tex* noise = tex("water_noise");
	const Col day = on.luz ? scene.ambient : WHITE;

	// 1. luz
	aim(t_light, lf, 2.0f, ADD);
	wipe(0, day.r, day.g, day.b, 1);
	wipe(1, day.r, day.g, day.b, 1);
	wipe(2, 0, 0, 0, 1);
	if (on.luz) {
		lights();
		see(0, ray_tex);
		draw(light_quads, "ps_luz", false);
	}
	// 2. sombras deitadas e reflexos
	aim(t_shadow, scene.cam, (float)k, MAX);
	wipe(0, 0, 0, 0, 0);
	if (on.sombra) draw(shadows, "ps_sombra");
	aim(t_mirror, scene.cam, (float)k, PRE);
	wipe(0, 0, 0, 0, 0);
	if (on.reflexo) draw(mirror, "ps_puro");
	// 3. cena
	aim(t_scene, scene.cam, (float)k, ALPHA);
	wipe(0, 0.043f, 0.027f, 0.07f, 1);
	if (scene.ready) {
		see(1, scene.base->id, POINT_WRAP);
		see(2, scene.path->id, POINT_WRAP);
		see(3, scene.arena->id, POINT_WRAP);
		see(4, noise->id, POINT_WRAP);
		see(5, t_light.tex[0]);
		see(6, t_light.tex[1]);
		see(7, t_shadow.tex[0]);
		see(8, t_mirror.tex[0]);
		see(9, t_light.tex[2]);
		see(0, scene.mask->id, SOFT);
		ground_quad.clear();
		ground_quad.image(scene.mask, {0, 0, 1, 1}, {0, 0, scene.cells.x * 16.0f, scene.cells.y * 16.0f});
		draw(ground_quad, "ps_chao", false);
		draw(walls, "ps_sprite");
		draw(world, "ps_sprite");
	}
	// 4. efeitos
	if (on.brilho) glow(t_scene.tex[0]);
	aim(t_final, {}, (float)k, NONE);
	see(1, t_bloom[0].tex[0], SOFT);
	see(4, noise->id, SOFT_WRAP);
	see(6, t_light.tex[1], SOFT);
	full("ps_final", t_scene.tex[0], POINT);
	// 5. cutscene, que usa a imagem do jogo como se fosse uma vidraça
	if (cine.on) film();
	// 6. interface, por cima de tudo e sem luz
	mixing(ALPHA);
	draw(ui, "ps_ui");
	// 7. janela
	glBindFramebuffer(GL_FBO, 0);
	glViewport(0, 0, win_w, win_h);
	mixing(NONE);
	wipe(0, 0, 0, 0, 1);
	Rect r = picture();
	glViewport((int)r.x, win_h - (int)(r.y + r.h), (int)r.w, (int)r.h);
	fill(1, Pass{{r.w, r.h}, {0, 0}, 1, -1, {}});
	full("ps_janela", t_final.tex[0]);
	if (swap_interval) swap_interval(vsync ? 1 : 0);
	SwapBuffers(dc);
}

bool photo(const std::wstring& path) {
	static Target seen;                               // a imagem como aparece na janela
	target(seen, t_final.w, t_final.h, GL_RGBA8);
	aim(seen, {}, 1, NONE);
	full("ps_janela", t_final.tex[0]);
	std::vector<uint8_t> px(size_t(seen.w) * seen.h * 3);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, seen.w, seen.h, GL_BGR_EXT, GL_UNSIGNED_BYTE, px.data());
	ComPtr<IWICStream> st;
	ComPtr<IWICBitmapEncoder> en;
	ComPtr<IWICBitmapFrameEncode> fr;
	WICPixelFormatGUID pf = GUID_WICPixelFormat24bppBGR;
	wic->CreateStream(&st);
	if (FAILED(st->InitializeFromFilename(path.c_str(), GENERIC_WRITE))) return false;
	wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &en);
	en->Initialize(st.Get(), WICBitmapEncoderNoCache);
	en->CreateNewFrame(&fr, nullptr);
	fr->Initialize(nullptr);
	fr->SetSize(seen.w, seen.h);
	fr->SetPixelFormat(&pf);
	fr->WritePixels(seen.h, seen.w * 3, (UINT)px.size(), px.data());
	return SUCCEEDED(fr->Commit()) && SUCCEEDED(en->Commit());
}

void close() {
	loaded.clear();                                   // as imagens somem junto com o contexto
	wglMakeCurrent(nullptr, nullptr);
	if (rc) wglDeleteContext(rc);
	rc = nullptr;
}
}  // namespace video

// ---------- texto ----------

namespace font {
struct Glyph { Rect src; float adv; };
static std::map<unsigned, Glyph> glyphs;

static void load() {
	if (!glyphs.empty()) return;
	std::istringstream in(read_asset("art/pixel_font.fnt"));
	std::string line;
	while (std::getline(in, line)) {
		unsigned id;
		float x, y, w, h, ox, oy, adv;
		if (sscanf_s(line.c_str(), "char id=%u x=%f y=%f width=%f height=%f xoffset=%f yoffset=%f xadvance=%f", &id, &x, &y, &w, &h, &ox, &oy, &adv) == 8)
			glyphs[id] = {{x, y, w, h}, adv};
	}
}

static unsigned next(const std::string& s, size_t& i) {
	unsigned char c = s[i++];
	if (c < 0x80) return c;
	int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
	unsigned u = c & (0x3F >> more);
	while (more-- && i < s.size()) u = u << 6 | (s[i++] & 0x3F);
	return u;
}

static const Glyph& glyph(unsigned u) {
	load();
	auto it = glyphs.find(u);
	return it != glyphs.end() ? it->second : glyphs['?'];
}

float width(const std::string& s) {
	float w = 0;
	for (size_t i = 0; i < s.size();) w += glyph(next(s, i)).adv;
	return w;
}

int length(const std::string& s) {
	int n = 0;
	for (size_t i = 0; i < s.size(); n++) next(s, i);
	return n;
}

std::string head(const std::string& s, int letters) {
	size_t i = 0;
	while (i < s.size() && letters-- > 0) next(s, i);
	return s.substr(0, i);
}

std::vector<std::string> wrap(const std::string& s, float w) {
	std::vector<std::string> out;
	std::istringstream lines(s);
	std::string line;
	while (std::getline(lines, line)) {
		std::istringstream words(line);
		std::string word, now;
		while (words >> word) {
			std::string t = now.empty() ? word : now + " " + word;
			if (!now.empty() && width(t) > w) {
				out.push_back(now);
				now = word;
			} else now = t;
		}
		out.push_back(now);
	}
	return out;
}

void draw(Batch& b, float x, float y, const std::string& s, Col c, float w, Align a, int size, bool shadow) {
	if (a != ESQ) {
		float free = w - width(s) * size;
		x += a == CENTRO ? std::floor(free / 2) : free;
	}
	Tex* t = video::tex("pixel_font");
	for (int pass = shadow ? 0 : 1; pass < 2; pass++) {
		float at = x + (pass ? 0 : 1);
		for (size_t i = 0; i < s.size();) {
			const Glyph& g = glyph(next(s, i));
			if (g.src.w > 0) b.image(t, g.src, {at, y + (pass ? 0 : 1), g.src.w * size, g.src.h * size}, pass ? c : INK.fade(c.a));
			at += g.adv * size;
		}
	}
}
}  // namespace font
