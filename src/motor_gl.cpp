#include "motor.h"
#include "gl.h"
#include "sistema.h"
#include "video.h"

namespace motor {
namespace {
struct OpenGL : Motor {
	GLuint vao[3] = {}, vb[2] = {}, ub[3] = {}, samplers[4] = {};
	std::map<std::string, GLuint> programs;

	static void APIENTRY warn(GLenum, GLenum type, GLuint, GLenum, GLsizei, const GLchar* text, const void*) {
		if (type == GL_DEBUG_ERROR) complain(std::string("OpenGL: ") + text);
	}

	void layout(int i, int first, size_t stride, std::initializer_list<size_t> offsets) {
		glBindVertexArray(vao[i]);
		glBindBuffer(GL_ARRAY_BUF, vb[i]);
		const int sizes[4] = {first, 2, 4, 4};
		int n = 0;
		for (size_t o : offsets) {
			glEnableVertexAttribArray(n);
			glVertexAttribPointer(n, sizes[n], GL_FLOAT, GL_FALSE, (GLsizei)stride, (const void*)o);
			n++;
		}
	}

	bool init(bool debug, std::string& error) override {
		if (!sistema::gl_start(debug, error)) return false;
		if (!gl::load()) { error = "O jogo precisa de Vulkan 1.3 ou de OpenGL 4.3. Atualize o driver da placa de vídeo."; return false; }
		if (debug) {
			glEnable(GL_DEBUG_OUT);
			glEnable(GL_DEBUG_SYNC);
			glDebugMessageCallback(warn, nullptr);
		}
		if (!shaders(error)) return false;
		glGenVertexArrays(3, vao);
		glGenBuffers(2, vb);
		layout(0, 2, sizeof(Vertex), {offsetof(Vertex, pos), offsetof(Vertex, uv), offsetof(Vertex, color), offsetof(Vertex, fx)});
		layout(1, 4, sizeof(Glass), {offsetof(Glass, pos), offsetof(Glass, uv), offsetof(Glass, color), offsetof(Glass, fx)});
		glGenBuffers(3, ub);
		for (int i = 0; i < 3; i++) glBindBufferBase(GL_UNIFORM_BUF, i, ub[i]);
		glGenSamplers(4, samplers);
		for (int i = 0; i < 4; i++) {
			GLint wrap = i % 2 ? (GLint)GL_REPEAT : (GLint)GL_CLAMP_EDGE, filter = i < 2 ? GL_NEAREST : GL_LINEAR;
			glSamplerParameteri(samplers[i], GL_TEXTURE_MIN_FILTER, filter);
			glSamplerParameteri(samplers[i], GL_TEXTURE_MAG_FILTER, filter);
			glSamplerParameteri(samplers[i], GL_TEXTURE_WRAP_S, wrap);
			glSamplerParameteri(samplers[i], GL_TEXTURE_WRAP_T, wrap);
		}
		return true;
	}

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

	bool shaders(std::string& error) override {
		std::map<std::string, GLuint> fresh, vertex;
		for (const char* v : {"vs_main", "vs_full", "vs_caco"}) vertex[v] = compile(GL_VERTEX, "vertice.glsl", v, error);
		bool good = error.empty();
		for (auto& e : PROGRAMS) {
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
		if (good) std::swap(programs, fresh);
		for (auto& [n, p] : fresh) glDeleteProgram(p);
		return good;
	}

	std::string card() const override { return std::string((const char*)glGetString(GL_RENDERER)) + ", OpenGL " + (const char*)glGetString(GL_VERSION); }

	unsigned texture(int w, int h, Format f, const void* px) override {
		static const GLenum INNER[] = {GL_RGBA8, GL_TEX_RGBA16F, GL_TEX_R8, GL_TEX_R32F};
		GLuint id;
		glGenTextures(1, &id);
		glActiveTexture(GL_TEXTURE_0);
		glBindTexture(GL_TEXTURE_2D, id);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, INNER[f], w, h, 0, f == R8 || f == R32F ? GL_RED : GL_RGBA, f == RGBA8 || f == R8 ? GL_UNSIGNED_BYTE : GL_FLOAT, px);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		return id;
	}
	void refresh(unsigned id, int w, int h, const void* px) override {
		glActiveTexture(GL_TEXTURE_0);
		glBindTexture(GL_TEXTURE_2D, id);
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RED, GL_FLOAT, px);
	}
	void forget(unsigned id) override { glDeleteTextures(1, &id); }

	void target(Target& t, int w, int h, Format f, int count, bool depth) override {
		if (t.w == w && t.h == h) return;
		if (t.own) {
			glDeleteFramebuffers(1, &t.own);
			glDeleteTextures(3, t.tex);
			if (t.depth) glDeleteRenderbuffers(1, &t.depth);
		}
		t = {};
		t.w = w;
		t.h = h;
		t.count = count;
		t.format = f;
		glGenFramebuffers(1, &t.own);
		glBindFramebuffer(GL_FBO, t.own);
		GLenum list[3] = {GL_COLOR_0, GL_COLOR_0 + 1, GL_COLOR_0 + 2};
		for (int i = 0; i < count; i++) {
			t.tex[i] = texture(w, h, f, nullptr);
			glFramebufferTexture2D(GL_FBO, list[i], GL_TEXTURE_2D, t.tex[i], 0);
		}
		if (depth) {
			glGenRenderbuffers(1, &t.depth);
			glBindRenderbuffer(GL_RBO, t.depth);
			glRenderbufferStorage(GL_RBO, GL_DEPTH24, w, h);
			glFramebufferRenderbuffer(GL_FBO, GL_DEPTH_AT, GL_RBO, t.depth);
		}
		glDrawBuffers(count, list);
		if (glCheckFramebufferStatus(GL_FBO) != GL_FBO_OK) complain("alvo de desenho incompleto");
	}

	void begin() override {}
	void uniform(int slot, const void* p, size_t n) override {
		glBindBuffer(GL_UNIFORM_BUF, ub[slot]);
		glBufferData(GL_UNIFORM_BUF, n, p, GL_STREAM);
	}
	void aim(const Target& t) override {
		glBindFramebuffer(GL_FBO, t.own);
		glViewport(0, 0, t.w, t.h);
	}
	void wipe(int i, Col c) override {
		const float v[4] = {c.r, c.g, c.b, c.a};
		glClearBufferfv(GL_COLOR, i, v);
	}
	void mix(Mix m) override {
		if (m == NONE) return glDisable(GL_BLEND);
		glEnable(GL_BLEND);
		glBlendEquation(m == MAX ? GL_EQ_MAX : GL_EQ_ADD);
		if (m == ALPHA) glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		else if (m == PRE) glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		else glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
	}
	void depth(bool on) override {
		if (!on) return glDisable(GL_DEPTH_TEST);
		const float far_away = 1;
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glClearBufferfv(GL_DEPTH, 0, &far_away);
	}
	void see(int slot, unsigned id, Sampler s) override {
		glActiveTexture(GL_TEXTURE_0 + slot);
		glBindTexture(GL_TEXTURE_2D, id);
		glBindSampler(slot, samplers[s]);
	}
	void load(Shape s, const void* p, size_t n) override {
		glBindBuffer(GL_ARRAY_BUF, vb[s]);
		glBufferData(GL_ARRAY_BUF, n, p, GL_STREAM);
	}
	void draw(Shape s, const char* program, int from, int count) override {
		glBindVertexArray(vao[s]);
		glUseProgram(programs[program]);
		glDrawArrays(GL_TRIANGLES, from, count);
	}
	float window(int w, int h, Rect r) override {
		glBindFramebuffer(GL_FBO, 0);
		glViewport(0, 0, w, h);
		wipe(0, {0, 0, 0, 1});
		glViewport((int)r.x, h - (int)(r.y + r.h), (int)r.w, (int)r.h);
		return -1;
	}
	void present(bool vsync) override {
		sistema::gl_swap(vsync);
	}
	std::vector<uint8_t> read(const Target& t) override {
		std::vector<uint8_t> px(size_t(t.w) * t.h * 4);
		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		glReadPixels(0, 0, t.w, t.h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
		return px;
	}
	void close() override {
		sistema::gl_stop();
	}
};
}
std::unique_ptr<Motor> opengl() { return std::make_unique<OpenGL>(); }
}
