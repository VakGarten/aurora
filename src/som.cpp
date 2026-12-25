#include "som.h"
#include <windows.h>
#include <xaudio2.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

namespace sfx {
struct Clip { WAVEFORMATEX fmt{}; std::string data; size_t at = 0, size = 0; };
struct Deck { IXAudio2SourceVoice* v = nullptr; float now = 0, to = 0, speed = 0; };

static ComPtr<IXAudio2> engine;
static IXAudio2MasteringVoice* master = nullptr;
static std::map<std::string, Clip> clips;
static std::vector<IXAudio2SourceVoice*> playing;
static std::vector<Deck> decks;
static std::string song;
static float general = 1.0f, loud = 1.0f, loud_to = 1.0f;
static IXAudio2SourceVoice* scene = nullptr;     // som da cutscene
static float scene_rate = 1;

static float gain(float db) { return std::pow(10.0f, db / 20.0f); }

static Clip* load(const std::string& name) {
	auto it = clips.find(name);
	if (it != clips.end()) return it->second.size ? &it->second : nullptr;
	Clip& c = clips[name];
	c.data = read_asset("audio/" + name + ".wav");
	auto u32 = [&](size_t p) { return *(const uint32_t*)(c.data.data() + p); };
	for (size_t p = 12; p + 8 <= c.data.size();) {
		uint32_t n = u32(p + 4);
		if (c.data.compare(p, 4, "fmt ") == 0) memcpy(&c.fmt, c.data.data() + p + 8, 16);
		if (c.data.compare(p, 4, "data") == 0) { c.at = p + 8; c.size = std::min<size_t>(n, c.data.size() - c.at); }
		p += 8 + n + (n & 1);
	}
	return c.size ? &c : nullptr;
}

void init(bool silent) {
	if (silent) return;
	if (FAILED(XAudio2Create(&engine)) || FAILED(engine->CreateMasteringVoice(&master))) {
		engine.Reset();        // sem placa de som o jogo segue mudo
		master = nullptr;
	}
}

static IXAudio2SourceVoice* start(Clip* c, bool loop, float vol, float pitch) {
	IXAudio2SourceVoice* v = nullptr;
	if (FAILED(engine->CreateSourceVoice(&v, &c->fmt))) return nullptr;
	XAUDIO2_BUFFER b{};
	b.Flags = XAUDIO2_END_OF_STREAM;
	b.AudioBytes = (UINT32)c->size;
	b.pAudioData = (const BYTE*)c->data.data() + c->at;
	b.LoopCount = loop ? XAUDIO2_LOOP_INFINITE : 0;
	v->SubmitSourceBuffer(&b);
	v->SetVolume(vol);
	v->SetFrequencyRatio(pitch);
	v->Start();
	return v;
}

void play(const std::string& name, float vary, float db) {
	if (!engine || playing.size() > 24) return;
	if (Clip* c = load(name))
		if (auto v = start(c, false, gain(db), 1.0f + rnd(-vary, vary))) playing.push_back(v);
}

void music(const std::string& track) {
	if (track == song) return;
	song = track;
	if (!engine) return;
	for (auto& d : decks) { d.to = 0; d.speed = gain(-9) / 1.6f; }
	if (Clip* c = load(track))
		if (auto v = start(c, true, 0.0f, 1.0f)) decks.push_back({v, 0, gain(-9), gain(-9) / 1.4f});
}

void cue(const std::string& name, float db) {
	cue_stop();
	if (!engine) return;
	if (Clip* c = load(name)) {
		scene = start(c, false, gain(db), 1.0f);
		scene_rate = (float)c->fmt.nSamplesPerSec;
	}
}
void cue_stop() {
	if (scene) scene->DestroyVoice();
	scene = nullptr;
}
float cue_time() {
	if (!scene) return -1;
	XAUDIO2_VOICE_STATE s;
	scene->GetState(&s);
	return s.BuffersQueued ? (float)(s.SamplesPlayed / (double)scene_rate) : -1;
}
void hush(bool on) { loud_to = on ? 0.0f : 1.0f; }

void update(float dt) {
	if (!engine) return;
	loud = toward(loud, loud_to, dt / (loud_to > loud ? 2.2f : 0.35f));
	for (size_t i = 0; i < playing.size();) {
		XAUDIO2_VOICE_STATE s;
		playing[i]->GetState(&s, XAUDIO2_VOICE_NOSAMPLESPLAYED);
		if (s.BuffersQueued == 0) { playing[i]->DestroyVoice(); playing.erase(playing.begin() + i); }
		else i++;
	}
	for (size_t i = 0; i < decks.size();) {
		Deck& d = decks[i];
		d.now = toward(d.now, d.to, d.speed * dt);
		d.v->SetVolume(d.now * loud);
		if (d.now <= 0 && d.to <= 0) { d.v->DestroyVoice(); decks.erase(decks.begin() + i); }
		else i++;
	}
}

void volume(float v) { general = std::clamp(v, 0.0f, 1.0f); if (master) master->SetVolume(general); }
float volume() { return general; }

void close() {
	cue_stop();
	for (auto v : playing) v->DestroyVoice();
	for (auto& d : decks) d.v->DestroyVoice();
	playing.clear();
	decks.clear();
	if (master) master->DestroyVoice();
	master = nullptr;
	engine.Reset();
}
}  // namespace sfx
