#pragma once
#include "comum.h"
#include <memory>

namespace motor {
enum Mix { NONE, ALPHA, ADD, MAX, PRE };
enum Sampler { POINT, POINT_WRAP, SOFT, SOFT_WRAP };
enum Format { RGBA8, RGBA16F, R8, R32F };
enum Shape { FLAT, GLASS, WHOLE };

struct Program { const char *file, *name, *vertex; };
extern const std::vector<Program> PROGRAMS;

struct Target {
	unsigned tex[3] = {}, own = 0, depth = 0;
	int w = 0, h = 0, count = 0;
	Format format = RGBA8;
};

struct Motor {
	virtual ~Motor() = default;
	virtual bool init(bool debug, std::string& error) = 0;
	virtual bool slow() const { return false; }
	virtual bool shaders(std::string& error) = 0;
	virtual std::string card() const = 0;
	virtual unsigned texture(int w, int h, Format f, const void* px) = 0;
	virtual void refresh(unsigned id, int w, int h, const void* px) = 0;
	virtual void forget(unsigned id) = 0;
	virtual void target(Target& t, int w, int h, Format f, int count = 1, bool depth = false) = 0;
	virtual void begin() = 0;
	virtual void uniform(int slot, const void* p, size_t n) = 0;
	virtual void aim(const Target& t) = 0;
	virtual void wipe(int i, Col c) = 0;
	virtual void mix(Mix m) = 0;
	virtual void depth(bool on) = 0;
	virtual void see(int slot, unsigned id, Sampler s) = 0;
	virtual void load(Shape s, const void* p, size_t n) = 0;
	virtual void draw(Shape s, const char* program, int from, int count) = 0;
	virtual float window(int w, int h, Rect view) = 0;
	virtual void present(bool vsync) = 0;
	virtual std::vector<uint8_t> read(const Target& t) = 0;
	virtual void close() = 0;
};

std::unique_ptr<Motor> opengl();
std::unique_ptr<Motor> vulkan();
void complain(const std::string& text);
}
