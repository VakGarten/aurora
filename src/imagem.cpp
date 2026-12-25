#include "imagem.h"
#include <cstring>

namespace imagem {
namespace {
constexpr int QUICK = 10;

struct Bits {
	const uint8_t *p, *end;
	uint64_t hold = 0;
	int n = 0;
	bool dry = false;
	void fill() {
		if (end - p >= 8) {
			uint64_t w;
			memcpy(&w, p, 8);
			hold |= w << n;
			p += (63 - n) >> 3;
			n |= 56;
		} else while (n <= 56 && p < end) {
			hold |= (uint64_t)*p++ << n;
			n += 8;
		}
	}
	void skip(int k) {
		if (k > n) { dry = true; n = 0; hold = 0; return; }
		hold >>= k;
		n -= k;
	}
	unsigned take(int k) {
		if (n < k) fill();
		unsigned v = (unsigned)(hold & ((1ull << k) - 1));
		skip(k);
		return v;
	}
};

struct Tree {
	uint16_t quick[1 << QUICK], count[16], symbol[320];
	bool build(const uint8_t* len, int n) {
		uint16_t from[16] = {}, code[16] = {};
		memset(quick, 0, sizeof quick);
		memset(count, 0, sizeof count);
		for (int i = 0; i < n; i++) count[len[i]]++;
		count[0] = 0;
		int left = 1, next = 0;
		for (int i = 1; i < 16; i++) {
			left = left * 2 - count[i];
			if (left < 0) return false;
			from[i] = i > 1 ? (uint16_t)(from[i - 1] + count[i - 1]) : 0;
			next = (next + (i > 1 ? count[i - 1] : 0)) << 1;
			code[i] = (uint16_t)next;
		}
		for (int s = 0; s < n; s++) {
			int l = len[s];
			if (!l) continue;
			symbol[from[l]++] = (uint16_t)s;
			unsigned c = code[l]++, back = 0;
			if (l > QUICK) continue;
			for (int b = 0; b < l; b++) back |= (c >> b & 1) << (l - 1 - b);
			for (unsigned k = back; k < 1u << QUICK; k += 1u << l) quick[k] = (uint16_t)(s << 4 | l);
		}
		return true;
	}
	int next(Bits& in) const {
		if (in.n < 15) in.fill();
		if (unsigned q = quick[in.hold & ((1 << QUICK) - 1)]) {
			in.skip(q & 15);
			return (int)(q >> 4);
		}
		int code = 0, first = 0, at = 0;
		for (int l = 1; l < 16; l++) {
			code |= (int)(in.hold >> (l - 1) & 1);
			int c = count[l];
			if (code - c < first) {
				in.skip(l);
				return symbol[at + code - first];
			}
			at += c;
			first = (first + c) << 1;
			code <<= 1;
		}
		in.dry = true;
		return -1;
	}
};

const uint16_t LEN[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const uint8_t LEN_MORE[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const uint16_t FAR_[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const uint8_t FAR_MORE[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

uint32_t big(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
void push(std::string& s, uint32_t v) { for (int i = 24; i >= 0; i -= 8) s += (char)(v >> i & 255); }
uint32_t crc(const char* p, size_t n) {
	static const std::vector<uint32_t> table = [] {
		std::vector<uint32_t> t(256);
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t c = i;
			for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1;
			t[i] = c;
		}
		return t;
	}();
	uint32_t c = ~0u;
	for (size_t i = 0; i < n; i++) c = table[(c ^ (uint8_t)p[i]) & 255] ^ c >> 8;
	return ~c;
}
void chunk(std::string& out, const char* name, const std::string& data) {
	push(out, (uint32_t)data.size());
	size_t at = out.size();
	out += name;
	out += data;
	push(out, crc(out.data() + at, data.size() + 4));
}
}

bool inflate(const uint8_t* from, size_t n, uint8_t* to, size_t size) {
	Bits in{from, from + n};
	size_t at = 0;
	Tree lit, far_;
	for (bool last = false; !last;) {
		last = in.take(1);
		int kind = (int)in.take(2);
		if (in.dry || kind == 3) return false;
		if (kind == 0) {
			in.skip(in.n & 7);
			unsigned len = in.take(16), inverse = in.take(16);
			if (in.dry || (len ^ inverse) != 0xFFFF || len > size - at) return false;
			while (len && in.n >= 8) { to[at++] = (uint8_t)in.take(8); len--; }
			in.hold = 0;
			in.n = 0;
			if ((size_t)(in.end - in.p) < len) return false;
			memcpy(to + at, in.p, len);
			in.p += len;
			at += len;
			continue;
		}
		uint8_t len[320];
		int a = 288, b = 30;
		if (kind == 1) {
			for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
			memset(len + 288, 5, 30);
		} else {
			static const uint8_t ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
			uint8_t small_[19] = {};
			a = (int)in.take(5) + 257;
			b = (int)in.take(5) + 1;
			int c = (int)in.take(4) + 4;
			for (int i = 0; i < c; i++) small_[ORDER[i]] = (uint8_t)in.take(3);
			Tree t;
			if (a > 286 || b > 30 || !t.build(small_, 19)) return false;
			for (int i = 0; i < a + b;) {
				int s = t.next(in);
				if (s < 0 || in.dry) return false;
				if (s < 16) { len[i++] = (uint8_t)s; continue; }
				if (s == 16 && !i) return false;
				uint8_t v = s == 16 ? len[i - 1] : 0;
				int times = s == 16 ? 3 + (int)in.take(2) : s == 17 ? 3 + (int)in.take(3) : 11 + (int)in.take(7);
				if (i + times > a + b) return false;
				while (times--) len[i++] = v;
			}
		}
		if (!lit.build(len, a) || !far_.build(len + a, b)) return false;
		for (;;) {
			int s = lit.next(in);
			if (s < 0 || in.dry) return false;
			if (s < 256) {
				if (at >= size) return false;
				to[at++] = (uint8_t)s;
				continue;
			}
			if (s == 256) break;
			s -= 257;
			if (s >= 29) return false;
			size_t many = LEN[s] + in.take(LEN_MORE[s]);
			int d = far_.next(in);
			if (d < 0 || d >= 30) return false;
			size_t back = FAR_[d] + in.take(FAR_MORE[d]);
			if (in.dry || back > at || many > size - at) return false;
			if (back >= many) memcpy(to + at, to + at - back, many);
			else for (size_t i = 0; i < many; i++) to[at + i] = to[at + i - back];
			at += many;
		}
	}
	return at == size;
}

bool read(const std::string& file, int& w, int& h, std::vector<uint8_t>& rgba) {
	auto p = (const uint8_t*)file.data();
	if (file.size() < 33 || memcmp(p, "\x89PNG\r\n\x1a\n", 8) || memcmp(p + 12, "IHDR", 4)) return false;
	const uint32_t W = big(p + 16), H = big(p + 20);
	const int bytes = p[25] == 6 ? 4 : p[25] == 2 ? 3 : 0;
	if (!W || !H || W > 16384 || H > 16384 || p[24] != 8 || !bytes || p[28]) return false;
	std::string packed_;
	for (size_t at = 8; at + 12 <= file.size();) {
		size_t len = big(p + at);
		if (len > file.size() - at - 12) return false;
		if (!memcmp(p + at + 4, "IDAT", 4)) packed_.append(file, at + 8, len);
		at += 12 + len;
	}
	const size_t line = size_t(W) * bytes;
	std::vector<uint8_t> raw((line + 1) * H);
	if (packed_.size() < 6 || !inflate((const uint8_t*)packed_.data() + 2, packed_.size() - 2, raw.data(), raw.size())) return false;
	const std::vector<uint8_t> none(line, 0);
	const uint8_t* above = none.data();
	rgba.resize(size_t(W) * H * 4);
	for (uint32_t y = 0; y < H; y++) {
		uint8_t* now = raw.data() + (line + 1) * y;
		const int kind = *now++;
		if (kind == 1) for (size_t i = bytes; i < line; i++) now[i] = (uint8_t)(now[i] + now[i - bytes]);
		else if (kind == 2) for (size_t i = 0; i < line; i++) now[i] = (uint8_t)(now[i] + above[i]);
		else if (kind == 3) for (size_t i = 0; i < line; i++) now[i] = (uint8_t)(now[i] + (((i < (size_t)bytes ? 0 : now[i - bytes]) + above[i]) >> 1));
		else if (kind == 4) for (size_t i = 0; i < line; i++) {
			int a = i < (size_t)bytes ? 0 : now[i - bytes], b = above[i], c = i < (size_t)bytes ? 0 : above[i - bytes];
			int pa = std::abs(b - c), pb = std::abs(a - c), pc = std::abs(a + b - c - c);
			now[i] = (uint8_t)(now[i] + (pa <= pb && pa <= pc ? a : pb <= pc ? b : c));
		}
		else if (kind) return false;
		uint8_t* to = rgba.data() + size_t(y) * W * 4;
		if (bytes == 4) memcpy(to, now, line);
		else for (uint32_t x = 0; x < W; x++) { memcpy(to + x * 4, now + x * 3, 3); to[x * 4 + 3] = 255; }
		above = now;
	}
	w = (int)W;
	h = (int)H;
	return true;
}

std::string write(int w, int h, const std::vector<uint8_t>& rgba) {
	std::string raw;
	raw.reserve(size_t(w * 3 + 1) * h);
	for (int y = 0; y < h; y++) {
		raw += '\0';
		for (int x = 0; x < w; x++) raw.append((const char*)rgba.data() + (size_t(y) * w + x) * 4, 3);
	}
	std::string body = "\x78\x01";
	for (size_t at = 0; at < raw.size();) {
		size_t n = std::min<size_t>(65535, raw.size() - at);
		body += at + n == raw.size() ? '\1' : '\0';
		body += (char)(n & 255);
		body += (char)(n >> 8);
		body += (char)(~n & 255);
		body += (char)(~n >> 8 & 255);
		body.append(raw, at, n);
		at += n;
	}
	uint32_t a = 1, b = 0;
	for (unsigned char c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
	push(body, b << 16 | a);
	std::string head, out = "\x89PNG\r\n\x1a\n";
	push(head, (uint32_t)w);
	push(head, (uint32_t)h);
	head += std::string("\x08\x02\0\0\0", 5);
	chunk(out, "IHDR", head);
	chunk(out, "IDAT", body);
	chunk(out, "IEND", "");
	return out;
}
}
