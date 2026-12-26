#include "video.h"
#include "motor.h"
#include "imagem.h"
#include "sistema.h"
#include <fstream>
#include <filesystem>
#include <sstream>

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

struct Frame {
	float cam[2], zoom, time;
	float cells[2], light_from[2];
	float light_size[2], hurt, danger;
	Col ambient, fog, tone_low, tone_high, wave, rift, extra;
	float sw[16];
	Col liquid[4], liquid_more;
};
struct Pass { float size[2], from[2], scale, flip, pad[2]; };
using motor::Target;
using motor::Sampler;
using motor::Mix;
using enum motor::Sampler;
using enum motor::Mix;

static std::unique_ptr<motor::Motor> gpu;
static int win_w = 1280, win_h = 720, k = 0;
static Target t_shadow, t_mirror, t_light, t_scene, t_final, t_bloom[5], t_space, t_snap, t_cine, t_seen;
static unsigned ray_tex = 0;
constexpr int ROWS = 48;
static std::map<std::string, Tex> loaded;
static int error_count = 0;
static std::string error_text, engine_name, engine_note;

Tex* make(int w, int h, const std::vector<uint8_t>& px) { return new Tex{gpu->texture(w, h, motor::RGBA8, px.data()), w, h}; }
void drop(Tex* t) {
	if (!t) return;
	if (t->id && gpu) gpu->forget(t->id);
	delete t;
}

Tex* tex(const std::string& name) {
	auto it = loaded.find(name);
	if (it != loaded.end()) return &it->second;
	Tex& t = loaded[name];
	const std::string path = "art/" + name + ".png";
	int w = 1, h = 1;
	std::vector<uint8_t> px;
	if (!imagem::read(read_asset(path), w, h, px)) {
		w = h = 1;
		px.assign(4, 255);
		motor::complain("Imagem não encontrada: " + path);
	}
	t.w = w;
	t.h = h;
	t.id = gpu->texture(t.w, t.h, motor::RGBA8, px.data());
	return &t;
}

void forget(const std::string& name) {
	auto it = loaded.find(name);
	if (it == loaded.end()) return;
	gpu->forget(it->second.id);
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

bool reload_shaders(std::string& error) { return gpu->shaders(error); }

bool init(bool test, const std::string& want, std::string& error) {
	bool debug = test;
#ifdef _DEBUG
	debug = true;
#endif
	std::string why;
	auto start_vulkan = [&] {
		gpu = motor::vulkan();
		engine_name = "vulkan";
		if (gpu->init(debug, why)) return true;
		gpu.reset();
		return false;
	};
	bool slow = false;
	if (want != "opengl") {
		if (!start_vulkan()) {
			engine_note = why;
			if (want == "vulkan!") { error = "Vulkan: " + why; return false; }
		} else if (want != "vulkan!" && gpu->slow()) {
			slow = true;
			engine_note = "o Vulkan daqui usa o processador, sem a placa de vídeo";
			gpu.reset();
		}
	}
	if (!gpu) {
		gpu = motor::opengl();
		engine_name = "opengl";
		if (!gpu->init(debug, error)) {
			gpu.reset();
			if (!slow || !start_vulkan()) return false;
		}
	}
	ray_tex = gpu->texture(RAYS, ROWS, motor::R32F, nullptr);
	const V2i now = sistema::size();
	resize(now.x, now.y);
	return true;
}

std::string card() { return gpu->card(); }
std::string engine(std::string* note) {
	if (note) *note = engine_note;
	return engine_name;
}
int errors(std::string& last) { last = error_text; return error_count; }

void resize(int w, int h) {
	if (!gpu || w < 1 || h < 1) return;
	win_w = w;
	win_h = h;
	float fit = std::min(w / W, h / H);
	k = std::clamp((int)std::ceil(fit / 2.0f - 0.01f) * 2, 2, 12);
	int sw = (int)W * k, sh = (int)H * k;
	gpu->target(t_shadow, sw, sh, motor::R8);
	gpu->target(t_mirror, sw, sh, motor::RGBA8);
	gpu->target(t_scene, sw, sh, motor::RGBA16F);
	gpu->target(t_final, sw, sh, motor::RGBA8);
	gpu->target(t_light, (int)W * 2 + 4, (int)H * 2 + 4, motor::RGBA16F, 3);
	for (int i = 0; i < 5; i++) gpu->target(t_bloom[i], 320 >> i, 180 >> i, motor::RGBA16F);
	gpu->target(t_space, 640, 360, motor::RGBA16F);
	gpu->target(t_snap, sw, sh, motor::RGBA8);
	gpu->target(t_cine, sw, sh, motor::RGBA16F, 1, true);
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

template <class X> static void fill(int slot, const X& v) { gpu->uniform(slot, &v, sizeof v); }

static void aim(const Target& t, V2 from, float scale, Mix m) {
	gpu->aim(t);
	gpu->mix(m);
	fill(1, Pass{{(float)t.w, (float)t.h}, {from.x, from.y}, scale, 1, {}});
}
static void wipe(int i, float r, float g, float b, float a) { gpu->wipe(i, {r, g, b, a}); }
static void see(int slot, unsigned id, Sampler s = POINT) { gpu->see(slot, id, s); }

static void draw(const Batch& b, const char* ps, bool own = true) {
	if (b.v.empty()) return;
	gpu->load(motor::FLAT, b.v.data(), b.v.size() * sizeof(Vertex));
	for (auto& r : b.runs) {
		if (own) see(0, r.tex->id);
		gpu->draw(motor::FLAT, ps, r.from, r.count);
	}
}

static void full(const char* ps, unsigned from, Sampler s = SOFT) {
	see(0, from, s);
	gpu->draw(motor::WHOLE, ps, 0, 3);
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
	if (row) gpu->refresh(ray_tex, RAYS, row, rays.data());
}

static void glow(unsigned from) {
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
		for (int i = 0; i < 4; i++) {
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
	gpu->mix(ALPHA);
	draw(cine.far_art, "ps_cena");
	gpu->mix(ADD);
	draw(cine.far_light, "ps_traco");
	if (cine.world && cine.glass.empty()) {
		gpu->mix(NONE);
		full("ps_copia", t_snap.tex[0], POINT);
	} else if (!cine.glass.empty()) {
		gpu->mix(ALPHA);
		gpu->depth(true);
		see(0, t_snap.tex[0]);
		see(2, t_space.tex[0], SOFT_WRAP);
		gpu->load(motor::GLASS, cine.glass.data(), cine.glass.size() * sizeof(Glass));
		gpu->draw(motor::GLASS, "ps_caco", 0, (int)cine.glass.size());
		gpu->depth(false);
	}
	gpu->mix(ALPHA);
	draw(cine.art, "ps_cena");
	gpu->mix(ADD);
	draw(cine.light, "ps_traco");
	gpu->mix(ALPHA);
	draw(cine.top_art, "ps_cena");
	gpu->mix(ADD);
	draw(cine.top_light, "ps_traco");
	glow(t_cine.tex[0]);
	aim(t_final, none, (float)k, NONE);
	see(1, t_bloom[0].tex[0], SOFT);
	full("ps_cine", t_cine.tex[0], POINT);
}

void render(float dt, bool vsync) {
	clock += dt;
	if (!gpu) return;
	gpu->begin();
	V2 lf{std::floor(scene.cam.x), std::floor(scene.cam.y)};
	Frame f{{scene.cam.x, scene.cam.y}, (float)k, clock, {(float)scene.cells.x, (float)scene.cells.y}, {lf.x, lf.y}, {(float)t_light.w, (float)t_light.h}, scene.hurt, scene.danger};
	f.ambient = scene.ambient; f.fog = scene.fog; f.tone_low = scene.tone_low; f.tone_high = scene.tone_high;
	f.wave = {scene.wave_at.x, scene.wave_at.y, scene.wave_r, scene.wave_k};
	f.rift = {scene.rift_at.x, scene.rift_at.y, scene.rift_r, scene.rift_k};
	f.extra = {scene.rays, scene.wet, scene.polish, scene.heat};
	std::copy(scene.liquid, scene.liquid + 4, f.liquid);
	f.liquid_more = {scene.liquid_kind, 0, 0, 0};
	const bool s[] = {on.luz, on.sombra, on.agua, on.reflexo, on.vento, on.nevoa, on.brilho, on.cor, on.tubo, on.relevo, on.raios, on.molhado, on.feixes, on.calor, on.nuvens};
	for (int i = 0; i < 16; i++) f.sw[i] = i < (int)std::size(s) && s[i] ? 1.0f : 0.0f;
	fill(0, f);
	Tex* noise = tex("water_noise");
	const Col day = on.luz ? scene.ambient : WHITE;

	aim(t_light, lf, 2.0f, ADD);
	wipe(0, day.r, day.g, day.b, 1);
	wipe(1, day.r, day.g, day.b, 1);
	wipe(2, 0, 0, 0, 1);
	if (on.luz) {
		lights();
		see(0, ray_tex);
		draw(light_quads, "ps_luz", false);
	}
	aim(t_shadow, scene.cam, (float)k, MAX);
	wipe(0, 0, 0, 0, 0);
	if (on.sombra) draw(shadows, "ps_sombra");
	aim(t_mirror, scene.cam, (float)k, PRE);
	wipe(0, 0, 0, 0, 0);
	if (on.reflexo) draw(mirror, "ps_puro");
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
	if (on.brilho) glow(t_scene.tex[0]);
	aim(t_final, {}, (float)k, NONE);
	see(1, t_bloom[0].tex[0], SOFT);
	see(4, noise->id, SOFT_WRAP);
	see(5, t_light.tex[0], SOFT);
	see(6, t_light.tex[1], SOFT);
	see(9, t_light.tex[2], SOFT);
	full("ps_final", t_scene.tex[0], POINT);
	if (cine.on) film();
	gpu->mix(ALPHA);
	draw(ui, "ps_ui");
	Rect r = picture();
	float flip = gpu->window(win_w, win_h, r);
	gpu->mix(NONE);
	fill(1, Pass{{r.w, r.h}, {0, 0}, 1, flip, {}});
	full("ps_janela", t_final.tex[0]);
	gpu->present(vsync);
}

bool photo(const std::wstring& path) {
	gpu->begin();
	gpu->target(t_seen, t_final.w, t_final.h, motor::RGBA8);
	aim(t_seen, {}, 1, NONE);
	full("ps_janela", t_final.tex[0]);
	const std::string file = imagem::write(t_seen.w, t_seen.h, gpu->read(t_seen));
	std::ofstream out(std::filesystem::path(path), std::ios::binary);
	out << file;
	return out.good();
}

void close() {
	loaded.clear();
	if (gpu) gpu->close();
	gpu.reset();
}
}  // namespace video

namespace motor {
const std::vector<Program> PROGRAMS = {
	{"luz.glsl", "ps_luz", "vs_main"}, {"chao.glsl", "ps_chao", "vs_main"}, {"sprite.glsl", "ps_sprite", "vs_main"}, {"sprite.glsl", "ps_puro", "vs_main"},
	{"sprite.glsl", "ps_sombra", "vs_main"}, {"sprite.glsl", "ps_ui", "vs_main"}, {"pos.glsl", "ps_claro", "vs_full"}, {"pos.glsl", "ps_desce", "vs_full"},
	{"pos.glsl", "ps_sobe", "vs_full"}, {"pos.glsl", "ps_final", "vs_full"}, {"pos.glsl", "ps_janela", "vs_full"}, {"espaco.glsl", "ps_espaco", "vs_full"},
	{"cena.glsl", "ps_mundo", "vs_main"}, {"cena.glsl", "ps_copia", "vs_full"}, {"cena.glsl", "ps_cena", "vs_main"}, {"cena.glsl", "ps_traco", "vs_main"},
	{"cena.glsl", "ps_caco", "vs_caco"}, {"cena.glsl", "ps_cine", "vs_full"}};
void complain(const std::string& text) {
	video::error_count++;
	video::error_text = text;
	sistema::trace(text);
}
}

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
