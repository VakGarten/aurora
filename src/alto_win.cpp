#include "alto.h"
#include <windows.h>
#include <xaudio2.h>
#include <wrl/client.h>

namespace alto {
static Microsoft::WRL::ComPtr<IXAudio2> engine;
static IXAudio2MasteringVoice* out = nullptr;

static IXAudio2SourceVoice* real(Voice* v) { return reinterpret_cast<IXAudio2SourceVoice*>(v); }

bool open() {
	(void)CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	if (SUCCEEDED(XAudio2Create(&engine)) && SUCCEEDED(engine->CreateMasteringVoice(&out))) return true;
	engine.Reset();
	out = nullptr;
	return false;
}
void close() {
	if (out) out->DestroyVoice();
	out = nullptr;
	engine.Reset();
}
void master(float v) { if (out) out->SetVolume(v); }

Voice* start(const Wave& w, bool loop, float vol, float pitch) {
	WAVEFORMATEX f{WAVE_FORMAT_PCM, (WORD)w.channels, (DWORD)w.rate, (DWORD)(w.rate * w.channels * 2), (WORD)(w.channels * 2), 16, 0};
	IXAudio2SourceVoice* v = nullptr;
	if (FAILED(engine->CreateSourceVoice(&v, &f))) return nullptr;
	XAUDIO2_BUFFER b{};
	b.Flags = XAUDIO2_END_OF_STREAM;
	b.AudioBytes = (UINT32)(w.frames * w.channels * 2);
	b.pAudioData = (const BYTE*)w.at;
	b.LoopCount = loop ? XAUDIO2_LOOP_INFINITE : 0;
	v->SubmitSourceBuffer(&b);
	v->SetVolume(vol);
	v->SetFrequencyRatio(pitch);
	v->Start();
	return reinterpret_cast<Voice*>(v);
}
void loud(Voice* v, float vol) { real(v)->SetVolume(vol); }
bool over(Voice* v) {
	XAUDIO2_VOICE_STATE s;
	real(v)->GetState(&s, XAUDIO2_VOICE_NOSAMPLESPLAYED);
	return s.BuffersQueued == 0;
}
double heard(Voice* v) {
	XAUDIO2_VOICE_STATE s;
	real(v)->GetState(&s);
	return (double)s.SamplesPlayed;
}
void stop(Voice* v) { real(v)->DestroyVoice(); }
}
