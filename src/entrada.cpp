#include "entrada.h"
#include <windows.h>
#include <xinput.h>

namespace input {
struct Bind { int vk; Act act; };
// Para trocar uma tecla, mude aqui.
static const Bind KEYS[] = {
	{'W', UP}, {VK_UP, UP}, {'S', DOWN}, {VK_DOWN, DOWN}, {'A', LEFT}, {VK_LEFT, LEFT}, {'D', RIGHT}, {VK_RIGHT, RIGHT},
	{'J', ATTACK}, {VK_SPACE, ATTACK}, {'K', MAGIC}, {'L', DASH}, {VK_SHIFT, DASH}, {'E', INTERACT}, {VK_RETURN, INTERACT},
	{'Q', POTION}, {'I', BAG_KEY}, {VK_TAB, BAG_KEY}, {VK_ESCAPE, PAUSE}, {'P', PAUSE},
};
struct Pad { int button; Act act; };
static const Pad PADS[] = {
	{XINPUT_GAMEPAD_DPAD_UP, UP}, {XINPUT_GAMEPAD_DPAD_DOWN, DOWN}, {XINPUT_GAMEPAD_DPAD_LEFT, LEFT}, {XINPUT_GAMEPAD_DPAD_RIGHT, RIGHT},
	{XINPUT_GAMEPAD_A, ATTACK}, {XINPUT_GAMEPAD_X, MAGIC}, {XINPUT_GAMEPAD_B, DASH}, {XINPUT_GAMEPAD_Y, INTERACT},
	{XINPUT_GAMEPAD_LEFT_SHOULDER, POTION}, {XINPUT_GAMEPAD_BACK, BAG_KEY}, {XINPUT_GAMEPAD_START, PAUSE},
};

static bool keys[256], keys_hit[256];
static bool pad[ACT_COUNT], pad_hit[ACT_COUNT], forced[ACT_COUNT], forced_hit[ACT_COUNT];
static bool buttons[2], buttons_hit[2];
static V2 cursor, stick;
static int steps = 0;
static std::wstring text;
static bool blocked = false, held = false, focused = false;
static DWORD next_probe = 0;

void key(int vk, bool on) {
	if (vk < 0 || vk > 255) return;
	if (on && !keys[vk]) keys_hit[vk] = true;
	keys[vk] = on;
}
void mouse_button(int b, bool on) {
	if (on) buttons_hit[b] = true;
	buttons[b] = on;
}
void mouse_move(V2 p) { cursor = p; }
void wheel(int s) { steps += s; }
void character(wchar_t c) { text += c; }
void focus(bool on) {
	focused = on;
	if (on) return;
	for (auto& k : keys) k = false;
	for (auto& b : buttons) b = false;
	for (auto& p : pad) p = false;
	stick = {};
}

void begin_frame() {
	DWORD now = GetTickCount();
	if (!focused || now < next_probe) return;
	XINPUT_STATE s{};
	bool on = XInputGetState(0, &s) == ERROR_SUCCESS;
	if (!on) next_probe = now + 2000;        // procurar controle ausente é lento
	V2 v{s.Gamepad.sThumbLX / 32767.0f, -s.Gamepad.sThumbLY / 32767.0f};
	stick = v.len() > 0.35f ? v : V2{};
	bool was[ACT_COUNT];
	std::copy(pad, pad + ACT_COUNT, was);
	for (auto& p : pad) p = false;
	for (auto& p : PADS) if (s.Gamepad.wButtons & p.button) pad[p.act] = true;
	if (stick.y < -0.5f) pad[UP] = true;
	if (stick.y > 0.5f) pad[DOWN] = true;
	if (stick.x < -0.5f) pad[LEFT] = true;
	if (stick.x > 0.5f) pad[RIGHT] = true;
	for (int i = 0; i < ACT_COUNT; i++) if (pad[i] && !was[i]) pad_hit[i] = true;
}

void end_frame() {
	for (auto& k : keys_hit) k = false;
	for (auto& k : pad_hit) k = false;
	for (auto& k : forced_hit) k = false;
	for (auto& b : buttons_hit) b = false;
	steps = 0;
	text.clear();
}

bool pressed(Act a) {
	if (blocked || held) return false;
	for (auto& k : KEYS) if (k.act == a && keys_hit[k.vk]) return true;
	if (a == ATTACK && buttons_hit[0]) return true;
	if (a == MAGIC && buttons_hit[1]) return true;
	return pad_hit[a] || forced_hit[a];
}
bool down(Act a) {
	if (blocked) return false;
	for (auto& k : KEYS) if (k.act == a && keys[k.vk]) return true;
	return pad[a] || forced[a];
}
bool by_mouse() { return buttons[0] || buttons[1] || buttons_hit[0] || buttons_hit[1]; }
V2 move() {
	if (blocked) return {};
	if (!stick.zero()) return stick.len() > 1 ? stick.norm() : stick;
	V2 v{(float)down(RIGHT) - (float)down(LEFT), (float)down(DOWN) - (float)down(UP)};
	return v.len() > 1 ? v.norm() : v;
}
V2 mouse() { return cursor; }
bool clicked() { return buttons_hit[0] && !blocked; }
int wheel_steps() { return steps; }
bool key_hit(int vk) { return keys_hit[vk]; }
const std::wstring& typed() { return text; }
void block(bool on) { blocked = on; }
void hold(bool on) { held = on; }
void force(Act a, bool on) {
	if (on && !forced[a]) forced_hit[a] = true;
	forced[a] = on;
}
void tap(Act a) { forced_hit[a] = true; }
void click_at(V2 p) { cursor = p; buttons_hit[0] = true; }
}  // namespace input
