#include "comum.h"
#include "corrotina.h"
#include <windows.h>
#include <compressapi.h>
#include <cstdarg>
#include <filesystem>
#include <fstream>
#include <sstream>
#pragma comment(lib, "cabinet.lib")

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
struct Entry { uint8_t kind; uint64_t at; uint32_t len, size; };      // kind: 0 como está, 1 comprimido, 2 som comprimido
struct Pack {
	const uint8_t* base = nullptr;
	std::map<std::string, Entry> files;
	Pack() {
		wchar_t me[MAX_PATH * 2];
		GetModuleFileNameW(nullptr, me, MAX_PATH * 2);
		HANDLE f = CreateFileW(me, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
		if (f == INVALID_HANDLE_VALUE) return;
		LARGE_INTEGER n{};
		GetFileSizeEx(f, &n);
		const uint64_t size = n.QuadPart;
		char foot[20]{};
		DWORD got = 0;
		LARGE_INTEGER tail;
		tail.QuadPart = -20;
		bool ok = size > 20 && SetFilePointerEx(f, tail, nullptr, FILE_END) && ReadFile(f, foot, 20, &got, nullptr) && got == 20 && !memcmp(foot + 12, "AURORA01", 8);
		HANDLE m = ok ? CreateFileMappingW(f, nullptr, PAGE_READONLY, 0, 0, nullptr) : nullptr;
		CloseHandle(f);
		if (!m) return;
		base = (const uint8_t*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0);
		CloseHandle(m);
		if (!base) return;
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
	DECOMPRESSOR_HANDLE h = nullptr;
	SIZE_T n = 0;
	bool ok = CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &h) && Decompress(h, from, e.len, s.data(), s.size(), &n) && n == s.size();
	if (h) CloseDecompressor(h);
	if (!ok) return "";
	if (e.kind == 2 && s.size() > 44) {                  // desfaz a diferença entre amostras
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
		wchar_t me[MAX_PATH * 2];
		GetModuleFileNameW(nullptr, me, MAX_PATH * 2);
		std::filesystem::path p = std::filesystem::path(me).parent_path();
		if (packed()) return p.wstring() + L"\\";
		for (int i = 0; i < 6; i++) {        // sobe até achar as pastas do jogo
			if (std::filesystem::exists(p / "art") && std::filesystem::exists(p / "shaders")) return p.wstring() + L"\\";
			if (!p.has_parent_path() || p == p.parent_path()) break;
			p = p.parent_path();
		}
		return std::wstring();
	}();
	return r;
}

std::wstring wide(const std::string& s) {
	int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
	std::wstring w(n, 0);
	MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
	return w;
}

std::string narrow(const std::wstring& w) {
	int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
	std::string s(n, 0);
	WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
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
