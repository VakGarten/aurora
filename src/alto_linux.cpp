#include "alto.h"
#include <atomic>
#include <chrono>
#include <cstring>
#include <dlfcn.h>
#include <mutex>
#include <thread>

namespace alto {
struct Voice {
	Wave w;
	bool loop = false, done = false;
	double at = 0, step = 1, played = 0, sent = 0;
	float now = 0, to = 0;
};

namespace {
constexpr int RATE = 48000, BLOCK = 480;

struct PulseSpec { int format; uint32_t rate; uint8_t channels; };
struct PulseRoom { uint32_t maxlength, tlength, prebuf, minreq, fragsize; };

void *pulse_lib = nullptr, *alsa_lib = nullptr, *pulse = nullptr, *alsa = nullptr;
int (*pulse_write)(void*, const void*, size_t, int*) = nullptr;
uint64_t (*pulse_delay)(void*, int*) = nullptr;
void (*pulse_free)(void*) = nullptr;
long (*alsa_write)(void*, const void*, unsigned long) = nullptr;
int (*alsa_recover)(void*, int, int) = nullptr;
int (*alsa_delay)(void*, long*) = nullptr;
int (*alsa_close)(void*) = nullptr;

std::mutex lock;
std::thread worker;
std::atomic<bool> alive{false};
std::atomic<float> general{1.0f};
double lag = 0, mark = 0;
std::vector<Voice*> voices;

double clock_now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

template <class F> bool find(void* lib, const char* name, F& f) { return (f = reinterpret_cast<F>(dlsym(lib, name))) != nullptr; }

bool open_pulse() {
	pulse_lib = dlopen("libpulse-simple.so.0", RTLD_NOW);
	void* (*make)(const char*, const char*, int, const char*, const char*, const PulseSpec*, const void*, const PulseRoom*, int*) = nullptr;
	if (!pulse_lib || !find(pulse_lib, "pa_simple_new", make) || !find(pulse_lib, "pa_simple_write", pulse_write) || !find(pulse_lib, "pa_simple_get_latency", pulse_delay) || !find(pulse_lib, "pa_simple_free", pulse_free)) return false;
	PulseSpec spec{3, RATE, 2};
	PulseRoom room{~0u, BLOCK * 4 * 4, ~0u, BLOCK * 4, ~0u};
	int why = 0;
	pulse = make(nullptr, "A Lenda de Aurora", 1, nullptr, "Jogo", &spec, nullptr, &room, &why);
	return pulse != nullptr;
}
void quiet(const char*, int, const char*, int, const char*, ...) {}
bool open_alsa() {
	alsa_lib = dlopen("libasound.so.2", RTLD_NOW);
	int (*make)(void**, const char*, int, int) = nullptr;
	int (*set)(void*, int, int, unsigned, unsigned, int, unsigned) = nullptr;
	int (*hush)(void (*)(const char*, int, const char*, int, const char*, ...)) = nullptr;
	if (!alsa_lib || !find(alsa_lib, "snd_pcm_open", make) || !find(alsa_lib, "snd_pcm_set_params", set) || !find(alsa_lib, "snd_pcm_writei", alsa_write) ||
		!find(alsa_lib, "snd_pcm_recover", alsa_recover) || !find(alsa_lib, "snd_pcm_delay", alsa_delay) || !find(alsa_lib, "snd_pcm_close", alsa_close)) return false;
	if (find(alsa_lib, "snd_lib_error_set_handler", hush)) hush(quiet);
	if (make(&alsa, "default", 0, 0) < 0) { alsa = nullptr; return false; }
	if (set(alsa, 2, 3, 2, RATE, 1, 40000) >= 0) return true;
	alsa_close(alsa);
	alsa = nullptr;
	return false;
}

float sample(const Voice& v, long i, int c) {
	const long n = (long)v.w.frames;
	if (v.loop) i = (i % n + n) % n;
	else if (i < 0 || i >= n) return 0;
	return v.w.at[i * v.w.channels + (v.w.channels > 1 ? c : 0)] / 32768.0f;
}
void mix(Voice& v, float* out) {
	const float from = v.now, slope = (v.to - v.now) / BLOCK;
	const double end = (double)v.w.frames;
	for (int i = 0; i < BLOCK && !v.done; i++) {
		const long k = (long)v.at;
		const float t = (float)(v.at - k), vol = from + slope * i;
		for (int c = 0; c < 2; c++) {
			float a = sample(v, k - 1, c), b = sample(v, k, c), d = sample(v, k + 1, c), e = sample(v, k + 2, c);
			out[i * 2 + c] += vol * (b + 0.5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a))));
		}
		v.at += v.step;
		v.played += v.step;
		if (v.at < end) continue;
		if (v.loop) v.at = std::fmod(v.at, end);
		else v.done = true;
	}
	v.now = v.to;
}
void work() {
	std::vector<float> sum(BLOCK * 2);
	std::vector<int16_t> out(BLOCK * 2);
	float vol = general;
	while (alive) {
		std::fill(sum.begin(), sum.end(), 0.0f);
		{
			std::lock_guard<std::mutex> hold(lock);
			for (Voice* v : voices) if (!v->done) mix(*v, sum.data());
		}
		const float to = general;
		for (int i = 0; i < BLOCK * 2; i++) out[i] = (int16_t)std::lround(std::clamp(sum[i] * (vol + (to - vol) * (i / 2) / BLOCK), -1.0f, 1.0f) * 32767);
		vol = to;
		double wait = 0;
		if (pulse) {
			int why = 0;
			if (pulse_write(pulse, out.data(), out.size() * 2, &why) < 0) return;
			why = 0;
			const uint64_t late = pulse_delay(pulse, &why);
			if (why == 0) wait = late / 1e6;
		} else {
			const int16_t* p = out.data();
			for (long left = BLOCK; left > 0 && alive;) {
				long n = alsa_write(alsa, p, (unsigned long)left);
				if (n < 0 && alsa_recover(alsa, (int)n, 1) < 0) return;
				if (n > 0) { left -= n; p += n * 2; }
			}
			long late = 0;
			if (alsa_delay(alsa, &late) >= 0) wait = std::max(0L, late) / (double)RATE;
		}
		std::lock_guard<std::mutex> hold(lock);
		lag = wait;
		mark = clock_now();
		for (Voice* v : voices) v->sent = v->played;
	}
}
}

bool open() {
	if (!open_pulse() && !open_alsa()) return false;
	alive = true;
	worker = std::thread(work);
	return true;
}
void close() {
	alive = false;
	if (worker.joinable()) worker.join();
	for (Voice* v : voices) delete v;
	voices.clear();
	if (pulse) pulse_free(pulse);
	if (alsa) alsa_close(alsa);
	pulse = alsa = nullptr;
}
void master(float v) { general = v; }

Voice* start(const Wave& w, bool loop, float vol, float pitch) {
	if (!w.frames || !w.rate) return nullptr;
	Voice* v = new Voice;
	v->w = w;
	v->loop = loop;
	v->step = w.rate * (double)pitch / RATE;
	v->now = v->to = vol;
	std::lock_guard<std::mutex> hold(lock);
	voices.push_back(v);
	return v;
}
void loud(Voice* v, float vol) {
	std::lock_guard<std::mutex> hold(lock);
	v->to = vol;
}
bool over(Voice* v) {
	std::lock_guard<std::mutex> hold(lock);
	return v->done;
}
double heard(Voice* v) {
	std::lock_guard<std::mutex> hold(lock);
	return std::max(0.0, v->sent - std::max(0.0, lag - (clock_now() - mark)) * RATE * v->step);
}
void stop(Voice* v) {
	std::lock_guard<std::mutex> hold(lock);
	voices.erase(std::remove(voices.begin(), voices.end(), v), voices.end());
	delete v;
}
}
