// A Lenda de Aurora em C++: janela, relógio e ordem do quadro.
#include "cena.h"
#include "console.h"
#include "entrada.h"
#include "historia.h"
#include "hud.h"
#include "jogo.h"
#include "roteiro.h"
#include "som.h"
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <filesystem>
#include <fstream>

static bool sized = false, minimized = false;

static void fullscreen(HWND w) {
	static WINDOWPLACEMENT before{sizeof before};
	DWORD style = GetWindowLongW(w, GWL_STYLE);
	if (style & WS_OVERLAPPEDWINDOW) {
		MONITORINFO m{sizeof m};
		GetWindowPlacement(w, &before);
		GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &m);
		SetWindowLongW(w, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
		SetWindowPos(w, HWND_TOP, m.rcMonitor.left, m.rcMonitor.top, m.rcMonitor.right - m.rcMonitor.left, m.rcMonitor.bottom - m.rcMonitor.top, SWP_FRAMECHANGED);
	} else {
		SetWindowLongW(w, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
		SetWindowPlacement(w, &before);
		SetWindowPos(w, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
	}
}

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
	switch (m) {
	case WM_CLOSE: story::quit = true; return 0;
	case WM_DESTROY: PostQuitMessage(0); return 0;
	case WM_SIZE: minimized = a == SIZE_MINIMIZED; sized = true; return 0;
	case WM_ERASEBKGND: return 1;
	case WM_SETFOCUS: input::focus(true); return 0;
	case WM_KILLFOCUS: input::focus(false); return 0;
	case WM_SYSKEYDOWN:
		if (a == VK_RETURN) { fullscreen(w); return 0; }
		break;
	case WM_KEYDOWN:
		if (a == VK_F11) { if (!(b & (1 << 30))) fullscreen(w); return 0; }
		input::key((int)a, true);
		return 0;
	case WM_KEYUP: input::key((int)a, false); return 0;
	case WM_CHAR: input::character((wchar_t)a); return 0;
	case WM_MOUSEMOVE: input::mouse_move(video::to_game(GET_X_LPARAM(b), GET_Y_LPARAM(b))); return 0;
	case WM_LBUTTONDOWN: SetCapture(w); input::mouse_button(0, true); return 0;
	case WM_LBUTTONUP: ReleaseCapture(); input::mouse_button(0, false); return 0;
	case WM_RBUTTONDOWN: input::mouse_button(1, true); return 0;
	case WM_RBUTTONUP: input::mouse_button(1, false); return 0;
	case WM_MOUSEWHEEL: input::wheel(GET_WHEEL_DELTA_WPARAM(a) > 0 ? 1 : -1); return 0;
	case WM_GETMINMAXINFO: ((MINMAXINFO*)b)->ptMinTrackSize = {500, 340}; return 0;
	}
	return DefWindowProcW(w, m, a, b);
}

/// Ao lado do programa. O jogo de um arquivo só pode estar onde não dá para gravar: aí vai para a pasta do usuário.
static std::wstring save_folder() {
	std::wstring here = root() + L"save\\";
	if (!packed()) return here;
	std::error_code e;
	std::filesystem::create_directories(here, e);
	std::filesystem::path probe = here + L"teste.tmp";
	bool ok = (bool)(std::ofstream(probe) << "ok");
	std::filesystem::remove(probe, e);
	wchar_t p[MAX_PATH];
	DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", p, MAX_PATH);
	return ok || !n || n >= MAX_PATH ? here : std::wstring(p) + L"\\A Lenda de Aurora\\";
}

int WINAPI wWinMain(HINSTANCE me, HINSTANCE, LPWSTR, int) {
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	int n = 0;
	std::wstring file, out;
	LPWSTR* arg = CommandLineToArgvW(GetCommandLineW(), &n);
	for (int i = 1; i + 1 < n; i++) {
		if (!wcscmp(arg[i], L"--roteiro")) file = arg[i + 1];
		if (!wcscmp(arg[i], L"--saida")) out = arg[i + 1];
	}
	bool test = !file.empty(), live = !test;        // "--real": teste no relógio de verdade, com o som ligado e mudo
	for (int i = 1; i < n; i++) if (!wcscmp(arg[i], L"--real")) live = true;
	LocalFree(arg);
	auto fail = [&](const std::wstring& why) {
		if (test) std::ofstream(std::filesystem::path(out + L"\\resultado.txt")) << "FALHA  " << narrow(why) << "\n";
		else MessageBoxW(nullptr, why.c_str(), L"A Lenda de Aurora", MB_ICONERROR);
		return 1;
	};
	if (root().empty()) return fail(L"Não achei as pastas art e shaders perto do programa.");

	WNDCLASSW c{};
	c.lpfnWndProc = proc;
	c.style = CS_OWNDC;
	c.hInstance = me;
	c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	c.hIcon = LoadIconW(me, MAKEINTRESOURCEW(1));
	c.lpszClassName = L"Aurora";
	RegisterClassW(&c);
	RECT r{0, 0, 1280, 720}, area{};
	SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
	AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
	int ww = r.right - r.left, wh = r.bottom - r.top;
	int x = std::max((int)area.left, (int)(area.left + area.right - ww) / 2), y = std::max((int)area.top, (int)(area.top + area.bottom - wh) / 2);
	HWND w = CreateWindowW(c.lpszClassName, L"A Lenda de Aurora", WS_OVERLAPPEDWINDOW, x, y, ww, wh, nullptr, nullptr, me, nullptr);
	std::string error;
	if (!video::init(w, test, error)) return fail(wide(error));
	sfx::init(!live);
	if (test) sfx::volume(0);
	game.save_path = (test ? out + L"\\" : save_folder()) + L"aurora_save.json";
	game.toast = [](const std::string& t) { hud.toast(t); };
	game.look_in_godot = !test && !packed();
	if (test) {
		dice().seed(7);
		if (!script::load(file, out)) return fail(L"Roteiro não encontrado");
	} else ShowWindow(w, SW_SHOW);
	story::begin();

	LARGE_INTEGER freq, last, now;
	QueryPerformanceFrequency(&freq);
	QueryPerformanceCounter(&last);
	float spent = 0;
	int frames = 0, fps = 0;
	while (!story::quit) {
		MSG m;
		while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
			TranslateMessage(&m);
			DispatchMessageW(&m);
		}
		if (sized && !minimized) {
			RECT rc;
			GetClientRect(w, &rc);
			video::resize(rc.right, rc.bottom);
			sized = false;
		}
		QueryPerformanceCounter(&now);
		float real = float(now.QuadPart - last.QuadPart) / freq.QuadPart;
		last = now;
		spent += real;
		frames++;
		if (spent > 0.5f) { fps = (int)std::lround(frames / spent); spent = 0; frames = 0; }
		if (minimized && !test) { Sleep(30); continue; }
		float dt = !live ? 1 / 60.0f : std::clamp(real, 0.0f, 1 / 30.0f);     // travadas viram câmera lenta, não saltos

		script::step();
		input::begin_frame();
		story::real_dt = dt;
		console::update(dt);
		co::tick(dt);
		story::update();
		float speed = admin.time * (story::stop > 0 ? 0.05f : 1.0f);
		if (story::world) {
			if (!story::paused && !console::open) {
				int parts = (int)std::ceil(speed);                       // tempo acelerado em passos curtos
				for (int i = 0; i < parts && !story::paused; i++) {
					input::hold(i > 0);
					story::world->update(dt * speed / parts);
				}
				input::hold(false);
			}
			story::world->ambient(dt * std::min(1.0f, speed));
		}
		hud.update(dt);
		sfx::update(dt);
		video::ui.clear();
		if (story::world) story::world->draw();
		hud.draw();
		cena::draw();
		console::draw();
		if (admin.fps && fps > 0) {                              // no meio durante o jogo; no canto livre de cada tela
			bool play = story::playing && (hud.mode == Hud::NONE || hud.mode == Hud::PAGE);
			ui::text(play ? 155.0f : hud.mode == Hud::BAG ? 258.0f : 276.0f, console::open ? 126.0f : 3.0f, format("%d FPS", fps), hex("8df0d8"), 40, CENTRO);
		}
		video::render(dt, live);
		script::after();
		input::end_frame();
	}
	if (!test && story::playing && (!story::busy || cena::on) && !story::world->player->dead) game.save();     // fechar a janela não perde nada
	story::world.reset();
	sfx::close();
	video::close();
	return test ? script::failures() : 0;
}
