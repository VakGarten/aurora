#include "som.h"
#include "alto.h"

namespace sfx {
struct Clip { std::string data; Wave wave; };
struct Deck { alto::Voice* v = nullptr; float now = 0, to = 0, speed = 0; };

static bool engine = false;
static std::map<std::string, Clip> clips;
static std::vector<alto::Voice*> playing;
static std::vector<Deck> decks;
static std::string song;
static float general = 1.0f, loud = 1.0f, loud_to = 1.0f;
static alto::Voice* scene = nullptr;     // som da cutscene
static float scene_rate = 1;

static float gain(float db) { return std::pow(10.0f, db / 20.0f); }

static Clip* load(const std::string& name) {
	auto it = clips.find(name);
	if (it != clips.end()) return it->second.wave.frames ? &it->second : nullptr;
	Clip& c = clips[name];
	c.data = read_asset("audio/" + name + ".wav");
	auto u32 = [&](size_t p) { return *(const uint32_t*)(c.data.data() + p); };
	size_t from = 0, size = 0;
	uint16_t channels = 1;
	for (size_t p = 12; p + 8 <= c.data.size();) {
		uint32_t n = u32(p + 4);
		if (c.data.compare(p, 4, "fmt ") == 0) { memcpy(&channels, c.data.data() + p + 10, 2); c.wave.rate = (int)u32(p + 12); }
		if (c.data.compare(p, 4, "data") == 0) { from = p + 8; size = std::min<size_t>(n, c.data.size() - from); }
		p += 8 + n + (n & 1);
	}
	c.wave.channels = channels;
	c.wave.at = (const int16_t*)(c.data.data() + from);
	c.wave.frames = size / (2 * channels);
	return c.wave.frames ? &c : nullptr;
}

void init(bool silent) {
	engine = !silent && alto::open();        // sem placa de som o jogo segue mudo
}

void play(const std::string& name, float vary, float db) {
	if (!engine || playing.size() > 24) return;
	if (Clip* c = load(name))
		if (auto v = alto::start(c->wave, false, gain(db), 1.0f + rnd(-vary, vary))) playing.push_back(v);
}

void music(const std::string& track) {
	if (track == song) return;
	song = track;
	if (!engine) return;
	for (auto& d : decks) { d.to = 0; d.speed = gain(-9) / 1.6f; }
	if (Clip* c = load(track))
		if (auto v = alto::start(c->wave, true, 0.0f, 1.0f)) decks.push_back({v, 0, gain(-9), gain(-9) / 1.4f});
}

void cue(const std::string& name, float db) {
	cue_stop();
	if (!engine) return;
	if (Clip* c = load(name)) {
		scene = alto::start(c->wave, false, gain(db), 1.0f);
		scene_rate = (float)c->wave.rate;
	}
}
void cue_stop() {
	if (scene) alto::stop(scene);
	scene = nullptr;
}
float cue_time() {
	if (!scene) return -1;
	return alto::over(scene) ? -1 : (float)(alto::heard(scene) / scene_rate);
}
void hush(bool on) { loud_to = on ? 0.0f : 1.0f; }

void update(float dt) {
	if (!engine) return;
	loud = toward(loud, loud_to, dt / (loud_to > loud ? 2.2f : 0.35f));
	for (size_t i = 0; i < playing.size();) {
		if (alto::over(playing[i])) { alto::stop(playing[i]); playing.erase(playing.begin() + i); }
		else i++;
	}
	for (size_t i = 0; i < decks.size();) {
		Deck& d = decks[i];
		d.now = toward(d.now, d.to, d.speed * dt);
		alto::loud(d.v, d.now * loud);
		if (d.now <= 0 && d.to <= 0) { alto::stop(d.v); decks.erase(decks.begin() + i); }
		else i++;
	}
}

void volume(float v) { general = std::clamp(v, 0.0f, 1.0f); if (engine) alto::master(general); }
float volume() { return general; }

void close() {
	cue_stop();
	for (auto v : playing) alto::stop(v);
	for (auto& d : decks) alto::stop(d.v);
	playing.clear();
	decks.clear();
	if (engine) alto::close();
	engine = false;
}
}  // namespace sfx
