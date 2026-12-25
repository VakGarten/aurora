#include "comum.h"
#include "corrotina.h"
#include "imagem.h"
#include "sistema.h"
#include <cstdarg>
#include <filesystem>
#include <fstream>
#include <sstream>

std::mt19937& dice() {
	static std::mt19937 d{std::random_device{}()};
	return d;
}

std::string format(const char* f, ...) {
	char b[2048];
	va_list a;
	va_start(a, f);
	vsnprintf(b, sizeof b, f, a);
	va_end(a);
	return b;
}

// ---------- jogo num arquivo só ----------

namespace {
struct Entry { uint8_t kind; uint64_t at; uint32_t len, size; };      // kind: 0 como está, 1 comprimido, 2 som comprimido, 3 e 4 o mesmo em deflate
struct Pack {
	const uint8_t* base = nullptr;
	std::map<std::string, Entry> files;
	Pack() {
		uint64_t size = 0;
		const uint8_t* all = sistema::map(sistema::program(), size);
		if (!all || size <= 20 || memcmp(all + size - 8, "AURORA01", 8)) return;
		base = all;
		const uint8_t* foot = all + size - 20;
		uint64_t at = 0;
		uint32_t count = 0;
		memcpy(&at, foot, 8);
		memcpy(&count, foot + 8, 4);
		const uint64_t end = size - 20;
		for (uint32_t i = 0; i < count && at + 2 <= end; i++) {
			uint16_t len;
			memcpy(&len, base + at, 2);
			if (at + 2 + len + 17 > end) break;
			std::string name((const char*)base + at + 2, len);
			at += 2 + len;
			Entry e{base[at]};
			memcpy(&e.at, base + at + 1, 8);
			memcpy(&e.len, base + at + 9, 4);
			memcpy(&e.size, base + at + 13, 4);
			at += 17;
			if (e.at <= end && e.len <= end - e.at) files[name] = e;
		}
	}
};
const Pack& pack() { static const Pack p; return p; }
}  // namespace

bool packed() { return !pack().files.empty(); }

std::string read_asset(const std::string& name) {
	if (!packed()) return read_file(root() + wide(name));
	auto it = pack().files.find(name);
	if (it == pack().files.end()) return "";
	const Entry& e = it->second;
	const uint8_t* from = pack().base + e.at;
	if (e.kind == 0) return std::string((const char*)from, e.len);
	std::string s(e.size, 0);
	bool ok = e.kind > 2 ? imagem::inflate(from, e.len, (uint8_t*)s.data(), s.size()) : sistema::unpack(from, e.len, s);
	if (!ok) return "";
	if ((e.kind == 2 || e.kind == 4) && s.size() > 44) {                  // desfaz a diferença entre amostras
		int16_t ch;
		memcpy(&ch, s.data() + 22, 2);
		for (int c = 0; c < ch; c++) {
			int a = 0, b = 0;
			for (size_t i = 44 + c * 2; i + 1 < s.size(); i += size_t(ch) * 2) {
				int16_t d;
				memcpy(&d, s.data() + i, 2);
				int16_t v = (int16_t)(d + 2 * a - b);
				memcpy(s.data() + i, &v, 2);
				b = a;
				a = v;
			}
		}
	}
	return s;
}

const std::wstring& root() {
	static std::wstring r = [] {
		std::filesystem::path p = std::filesystem::path(sistema::program()).parent_path();
		if (packed()) return p.wstring() + BARRA;
		for (int i = 0; i < 6; i++) {        // sobe até achar as pastas do jogo
			if (std::filesystem::exists(p / "art") && std::filesystem::exists(p / "shaders")) return p.wstring() + BARRA;
			if (!p.has_parent_path() || p == p.parent_path()) break;
			p = p.parent_path();
		}
		return std::wstring();
	}();
	return r;
}

std::wstring wide(const std::string& s) {
	std::wstring w;
	for (size_t i = 0; i < s.size();) {
		unsigned c = (unsigned char)s[i++];
		int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
		if (more) c &= 0x3F >> more;
		while (more-- && i < s.size()) c = c << 6 | (s[i++] & 0x3F);
		if (sizeof(wchar_t) == 2 && c > 0xFFFF) {
			w += (wchar_t)(0xD800 + ((c - 0x10000) >> 10));
			w += (wchar_t)(0xDC00 + ((c - 0x10000) & 0x3FF));
		} else w += (wchar_t)c;
	}
	return w;
}

std::string narrow(const std::wstring& w) {
	std::string s;
	for (size_t i = 0; i < w.size(); i++) {
		unsigned c = (unsigned)w[i];
		if (sizeof(wchar_t) == 2 && c >= 0xD800 && c < 0xDC00 && i + 1 < w.size()) c = 0x10000 + ((c - 0xD800) << 10) + ((unsigned)w[++i] - 0xDC00);
		if (c < 0x80) { s += (char)c; continue; }
		int more = c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
		s += (char)((0xF00 >> more & 0xFF) | c >> (6 * more));
		while (more--) s += (char)(0x80 | (c >> (6 * more) & 0x3F));
	}
	return s;
}

std::string read_file(const std::wstring& path) {
	std::ifstream f(std::filesystem::path(path), std::ios::binary);
	std::stringstream s;
	s << f.rdbuf();
	return s.str();
}

namespace co {
static std::vector<Task<void>> running;
struct Timer { float left; std::coroutine_handle<> h; };
static std::vector<Timer> timers;

void spawn(Task<void> t) {
	auto h = t.h;
	running.push_back(std::move(t));
	h.resume();
}

void add_timer(float seconds, std::coroutine_handle<> h) { timers.push_back({seconds, h}); }

void tick(float dt) {
	std::vector<std::coroutine_handle<>> ready;
	for (size_t i = 0; i < timers.size();) {
		timers[i].left -= dt;
		if (timers[i].left <= 0) {
			ready.push_back(timers[i].h);
			timers.erase(timers.begin() + i);
		} else i++;
	}
	for (auto h : ready) h.resume();
	for (size_t i = 0; i < running.size();) {
		if (running[i].h.done()) running.erase(running.begin() + i);
		else i++;
	}
}
}  // namespace co
