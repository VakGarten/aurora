#include "sistema.h"
#include "historia.h"
#include "video.h"
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <compressapi.h>
#include <xinput.h>
#include <GL/gl.h>
#include <vulkan/vulkan_core.h>
#include <vulkan/vulkan_win32.h>
#pragma comment(lib, "cabinet.lib")

extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

namespace sistema {
static HWND win = nullptr;
static bool changed = false, small_ = false;
static HDC dc = nullptr;
static HGLRC gl = nullptr;
static BOOL(WINAPI* swap_interval)(int) = nullptr;
static HMODULE lib_vk = nullptr;

std::wstring program() {
	wchar_t me[MAX_PATH * 2];
	GetModuleFileNameW(nullptr, me, MAX_PATH * 2);
	return me;
}
const uint8_t* map(const std::wstring& path, uint64_t& size) {
	HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
	if (f == INVALID_HANDLE_VALUE) return nullptr;
	LARGE_INTEGER n{};
	GetFileSizeEx(f, &n);
	size = n.QuadPart;
	HANDLE m = CreateFileMappingW(f, nullptr, PAGE_READONLY, 0, 0, nullptr);
	CloseHandle(f);
	if (!m) return nullptr;
	auto p = (const uint8_t*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0);
	CloseHandle(m);
	return p;
}
bool unpack(const uint8_t* from, size_t n, std::string& to) {
	DECOMPRESSOR_HANDLE h = nullptr;
	SIZE_T got = 0;
	bool ok = CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &h) && Decompress(h, from, n, to.data(), to.size(), &got) && got == to.size();
	if (h) CloseDecompressor(h);
	return ok;
}

static std::wstring place(const wchar_t* name) {
	wchar_t p[MAX_PATH];
	DWORD n = GetEnvironmentVariableW(name, p, MAX_PATH);
	return n && n < MAX_PATH ? std::wstring(p) : L"";
}
std::wstring data_folder() { auto p = place(L"LOCALAPPDATA"); return p.empty() ? p : p + L"\\A Lenda de Aurora\\"; }
std::wstring godot_folder() { auto p = place(L"APPDATA"); return p.empty() ? p : p + L"\\Godot\\app_userdata\\A Lenda de Aurora\\"; }
void alert(const std::string& text) { MessageBoxW(nullptr, wide(text).c_str(), L"A Lenda de Aurora", MB_ICONERROR); }
void trace(const std::string& text) { OutputDebugStringW(wide(text + "\n").c_str()); }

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
	case WM_SIZE: small_ = a == SIZE_MINIMIZED; changed = true; return 0;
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

bool open(std::string& error) {
	HINSTANCE me = GetModuleHandleW(nullptr);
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
	win = CreateWindowW(c.lpszClassName, L"A Lenda de Aurora", WS_OVERLAPPEDWINDOW, x, y, ww, wh, nullptr, nullptr, me, nullptr);
	if (!win) error = "Não consegui criar a janela.";
	return win != nullptr;
}
void show() { ShowWindow(win, SW_SHOW); }
void pump() {
	MSG m;
	while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
		TranslateMessage(&m);
		DispatchMessageW(&m);
	}
}
bool resized() { return !small_ && std::exchange(changed, false); }
bool minimized() { return small_; }
V2i size() {
	RECT r{};
	GetClientRect(win, &r);
	return {(int)r.right, (int)r.bottom};
}
void close() {}

Stick gamepad() {
	static const struct { int button; Act act; } PADS[] = {
		{XINPUT_GAMEPAD_DPAD_UP, UP}, {XINPUT_GAMEPAD_DPAD_DOWN, DOWN}, {XINPUT_GAMEPAD_DPAD_LEFT, LEFT}, {XINPUT_GAMEPAD_DPAD_RIGHT, RIGHT},
		{XINPUT_GAMEPAD_A, ATTACK}, {XINPUT_GAMEPAD_X, MAGIC}, {XINPUT_GAMEPAD_B, DASH}, {XINPUT_GAMEPAD_Y, INTERACT},
		{XINPUT_GAMEPAD_LEFT_SHOULDER, POTION}, {XINPUT_GAMEPAD_BACK, BAG_KEY}, {XINPUT_GAMEPAD_START, PAUSE},
	};
	XINPUT_STATE x{};
	Stick s;
	s.here = XInputGetState(0, &x) == ERROR_SUCCESS;
	s.lean = {x.Gamepad.sThumbLX / 32767.0f, -x.Gamepad.sThumbLY / 32767.0f};
	for (auto& p : PADS) if (x.Gamepad.wButtons & p.button) s.held[p.act] = true;
	return s;
}

bool gl_start(bool debug, std::string& error) {
	dc = GetDC(win);
	PIXELFORMATDESCRIPTOR pf{sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
	int n = ChoosePixelFormat(dc, &pf);
	if (!n || !SetPixelFormat(dc, n, &pf)) { error = "Não foi possível criar a tela"; return false; }
	HGLRC first = wglCreateContext(dc);
	if (!first || !wglMakeCurrent(dc, first)) { error = "O OpenGL não iniciou nesta placa de vídeo"; return false; }
	auto create = (HGLRC(WINAPI*)(HDC, HGLRC, const int*))wglGetProcAddress("wglCreateContextAttribsARB");
	const int want[] = {0x2091, 4, 0x2092, 3, 0x9126, 1, 0x2094, debug ? 1 : 0, 0};
	gl = create ? create(dc, nullptr, want) : nullptr;
	wglMakeCurrent(nullptr, nullptr);
	wglDeleteContext(first);
	if (!gl || !wglMakeCurrent(dc, gl)) { error = "O jogo precisa de Vulkan 1.3 ou de OpenGL 4.3. Atualize o driver da placa de vídeo."; return false; }
	swap_interval = (BOOL(WINAPI*)(int))wglGetProcAddress("wglSwapIntervalEXT");
	return true;
}
void* gl_find(const char* name) { return (void*)wglGetProcAddress(name); }
void gl_swap(bool vsync) {
	if (swap_interval) swap_interval(vsync ? 1 : 0);
	SwapBuffers(dc);
}
void gl_stop() {
	wglMakeCurrent(nullptr, nullptr);
	if (gl) wglDeleteContext(gl);
	gl = nullptr;
}

void* vk_start() {
	lib_vk = LoadLibraryExW(L"vulkan-1.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	return lib_vk ? (void*)GetProcAddress(lib_vk, "vkGetInstanceProcAddr") : nullptr;
}
const char* vk_extension() { return VK_KHR_WIN32_SURFACE_EXTENSION_NAME; }
void* vk_surface(void* find, void* instance) {
	auto make = (PFN_vkCreateWin32SurfaceKHR)((PFN_vkGetInstanceProcAddr)find)((VkInstance)instance, "vkCreateWin32SurfaceKHR");
	VkWin32SurfaceCreateInfoKHR i{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR, nullptr, 0, GetModuleHandleW(nullptr), win};
	VkSurfaceKHR s = VK_NULL_HANDLE;
	return make && make((VkInstance)instance, &i, nullptr, &s) >= 0 ? (void*)s : nullptr;
}
void vk_stop() {
	if (lib_vk) FreeLibrary(lib_vk);
	lib_vk = nullptr;
}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	int n = 0;
	LPWSTR* arg = CommandLineToArgvW(GetCommandLineW(), &n);
	std::vector<std::wstring> all(arg + 1, arg + n);
	LocalFree(arg);
	return run(all);
}
