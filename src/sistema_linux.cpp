#include "sistema.h"
#include "historia.h"
#include "imagem.h"
#include "teclas.h"
#include "video.h"
#include "x11.h"
#include <clocale>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vulkan/vulkan_core.h>

namespace x11 {
#define X(ret, name, args) static ret (*name) args = nullptr;
X11_FUNCTIONS(X)
GLX_FUNCTIONS(X)
#undef X
}

namespace sistema {
using namespace x11;

static Display* dpy = nullptr;
static Id win = 0, delete_atom = 0;
static Im* im = nullptr;
static Ic* ic = nullptr;
static V2i room{1280, 720};
static bool changed = false, hidden = false, shown = false, full = false, down[256];
static void *lib_x = nullptr, *lib_gl = nullptr, *lib_vk = nullptr;
static Context* gl = nullptr;
static int interval = -1;
static int pad = -1;
static bool pad_swap = false;

std::wstring program() {
	char me[4096];
	ssize_t n = readlink("/proc/self/exe", me, sizeof me);
	return n > 0 ? wide(std::string(me, (size_t)n)) : std::wstring();
}
const uint8_t* map(const std::wstring& path, uint64_t& size) {
	int f = ::open(narrow(path).c_str(), O_RDONLY | O_CLOEXEC);
	if (f < 0) return nullptr;
	struct stat s{};
	void* p = fstat(f, &s) == 0 && s.st_size > 0 ? mmap(nullptr, (size_t)s.st_size, PROT_READ, MAP_PRIVATE, f, 0) : MAP_FAILED;
	::close(f);
	if (p == MAP_FAILED) return nullptr;
	size = (uint64_t)s.st_size;
	return (const uint8_t*)p;
}
bool unpack(const uint8_t*, size_t, std::string&) { return false; }

static std::wstring share() {
	const char* x = getenv("XDG_DATA_HOME");
	if (x && *x == '/') return wide(x) + L"/";
	const char* h = getenv("HOME");
	return h && *h ? wide(h) + L"/.local/share/" : L"";
}
std::wstring data_folder() { return share().empty() ? L"" : share() + L"A Lenda de Aurora/"; }
std::wstring godot_folder() { return share().empty() ? L"" : share() + L"godot/app_userdata/A Lenda de Aurora/"; }

void trace(const std::string& text) { fprintf(stderr, "%s\n", text.c_str()); }
void alert(const std::string& text) {
	trace(text);
	const std::vector<std::vector<const char*>> ways = {
		{"zenity", "--error", "--no-markup", "--title=A Lenda de Aurora", "--text", text.c_str(), nullptr},
		{"kdialog", "--title", "A Lenda de Aurora", "--error", text.c_str(), nullptr},
		{"xmessage", "-center", text.c_str(), nullptr}};
	for (auto& w : ways) {
		pid_t p = fork();
		if (p < 0) return;
		if (p == 0) {
			execvp(w[0], const_cast<char* const*>(w.data()));
			_exit(127);
		}
		int s = 0;
		waitpid(p, &s, 0);
		if (WIFEXITED(s) && WEXITSTATUS(s) != 127) return;
	}
}

static int forgive(Display*, void*) { return 0; }

static void property(const char* name, const char* kind, int bits, const void* p, int n) {
	XChangeProperty(dpy, win, XInternAtom(dpy, name, 0), XInternAtom(dpy, kind, 0), bits, 0, (const unsigned char*)p, n);
}

bool open(std::string& error) {
	setlocale(LC_CTYPE, "");
	lib_x = dlopen("libX11.so.6", RTLD_NOW | RTLD_GLOBAL);
	bool ok = lib_x != nullptr;
#define X(ret, name, args) ok = ok && (name = reinterpret_cast<ret (*) args>(dlsym(lib_x, #name)));
	X11_FUNCTIONS(X)
#undef X
	if (!ok) { error = "Falta a biblioteca libX11 neste Linux."; return false; }
	XInitThreads();
	XSetErrorHandler(forgive);
	dpy = XOpenDisplay(nullptr);
	if (!dpy) { error = "Não consegui abrir a tela. O jogo precisa do X11 ou do XWayland."; return false; }
	const int screen = XDefaultScreen(dpy);
	const Id root_ = XRootWindow(dpy, screen);
	room.x = std::min(1280, XDisplayWidth(dpy, screen));
	room.y = std::min(720, XDisplayHeight(dpy, screen));
	Attributes a{};
	a.bit_gravity = 1;
	a.events = 1L << 0 | 1L << 1 | 1L << 2 | 1L << 3 | 1L << 6 | 1L << 17 | 1L << 21;
	win = XCreateWindow(dpy, root_, 0, 0, (unsigned)room.x, (unsigned)room.y, 0, XDefaultDepth(dpy, screen), 1, XDefaultVisual(dpy, screen), 1UL << 1 | 1UL << 4 | 1UL << 11, &a);
	if (!win) { error = "Não consegui criar a janela."; return false; }
	const char* title = "A Lenda de Aurora";
	XStoreName(dpy, win, title);
	property("_NET_WM_NAME", "UTF8_STRING", 8, title, (int)strlen(title));
	char name[] = "aurora", kind[] = "Aurora";
	Class c{name, kind};
	XSetClassHint(dpy, win, &c);
	Size s{};
	s.flags = 1 << 4;
	s.min_w = 500;
	s.min_h = 340;
	XSetWMNormalHints(dpy, win, &s);
	delete_atom = XInternAtom(dpy, "WM_DELETE_WINDOW", 0);
	XSetWMProtocols(dpy, win, &delete_atom, 1);
	XDefineCursor(dpy, win, XCreateFontCursor(dpy, 68));
	int w = 0, h = 0;
	std::vector<uint8_t> px;
	if (imagem::read(read_asset("art/icon.png"), w, h, px) && w <= 512 && h <= 512) {
		std::vector<unsigned long> icon{(unsigned long)w, (unsigned long)h};
		for (size_t i = 0; i < px.size(); i += 4) icon.push_back((unsigned long)px[i + 3] << 24 | (unsigned long)px[i] << 16 | (unsigned long)px[i + 1] << 8 | px[i + 2]);
		property("_NET_WM_ICON", "CARDINAL", 32, icon.data(), (int)icon.size());
	}
	XkbSetDetectableAutoRepeat(dpy, 1, nullptr);
	XSetLocaleModifiers("");
	im = XOpenIM(dpy, nullptr, nullptr, nullptr);
	if (!im) {
		XSetLocaleModifiers("@im=none");
		im = XOpenIM(dpy, nullptr, nullptr, nullptr);
	}
	if (im) ic = XCreateIC(im, "inputStyle", 0x0408L, "clientWindow", win, "focusWindow", win, (void*)nullptr);
	XSync(dpy, 0);
	return true;
}
void show() {
	shown = true;
	XMapRaised(dpy, win);
	XFlush(dpy);
}

static void fullscreen() {
	if (!shown) return;
	full = !full;
	Event e{};
	e.message.type = X_MESSAGE;
	e.message.window = win;
	e.message.kind = XInternAtom(dpy, "_NET_WM_STATE", 0);
	e.message.format = 32;
	e.message.l[0] = full;
	e.message.l[1] = (long)XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", 0);
	e.message.l[3] = 1;
	XSendEvent(dpy, XRootWindow(dpy, XDefaultScreen(dpy)), 0, 1L << 19 | 1L << 20, &e);
	XFlush(dpy);
}

static int code(Key& k) {
	if (k.keycode == 49) return VK_OEM_3;
	KeySym s = XLookupKeysym(&k, 0);
	if (s >= 'a' && s <= 'z') return (int)s - 32;
	if ((s >= 'A' && s <= 'Z') || (s >= '0' && s <= '9')) return (int)s;
	if (s >= 0xffbe && s <= 0xffc9) return VK_F1 + (int)(s - 0xffbe);
	static const std::map<KeySym, int> OTHERS = {
		{0x20, VK_SPACE}, {0xff08, VK_BACK}, {0xff09, VK_TAB}, {0xfe20, VK_TAB}, {0xff0d, VK_RETURN}, {0xff8d, VK_RETURN}, {0xff1b, VK_ESCAPE}, {0xffff, VK_DELETE},
		{0xff50, VK_HOME}, {0xff51, VK_LEFT}, {0xff52, VK_UP}, {0xff53, VK_RIGHT}, {0xff54, VK_DOWN}, {0xff55, VK_PRIOR}, {0xff56, VK_NEXT}, {0xff57, VK_END},
		{0xffe1, VK_SHIFT}, {0xffe2, VK_SHIFT}, {0xffe3, VK_CONTROL}, {0xffe4, VK_CONTROL}};
	auto it = OTHERS.find(s);
	if (it != OTHERS.end()) return it->second;
	if (s > 0xff) {
		if (k.keycode >= 24 && k.keycode <= 33) return "QWERTYUIOP"[k.keycode - 24];
		if (k.keycode >= 38 && k.keycode <= 46) return "ASDFGHJKL"[k.keycode - 38];
		if (k.keycode >= 52 && k.keycode <= 58) return "ZXCVBNM"[k.keycode - 52];
	}
	return -1;
}
static void press(Event& e, bool filtered) {
	int vk = code(e.key);
	bool again = vk >= 0 && down[vk];
	if (vk >= 0) down[vk] = true;
	if (vk == VK_F11 || (vk == VK_RETURN && e.key.state & 8)) { if (!again) fullscreen(); return; }
	if (vk >= 0) input::key(vk, true);
	if (filtered || !ic) return;
	char text[64];
	KeySym s = 0;
	int status = 0, n = Xutf8LookupString(ic, &e.key, text, sizeof text, &s, &status);
	if (n > 0 && (status == 2 || status == 4)) for (wchar_t c : wide(std::string(text, (size_t)n))) input::character(c);
}

void pump() {
	while (XPending(dpy)) {
		Event e;
		XNextEvent(dpy, &e);
		const bool filtered = XFilterEvent(&e, 0);
		switch (e.type) {
		case X_KEY_DOWN: press(e, filtered); break;
		case X_KEY_UP:
			if (int vk = code(e.key); vk >= 0) { down[vk] = false; input::key(vk, false); }
			break;
		case X_BUTTON_DOWN: case X_BUTTON_UP: {
			const unsigned b = e.button.button;
			input::mouse_move(video::to_game(e.button.x, e.button.y));
			if (b == 1 || b == 3) input::mouse_button(b == 3, e.type == X_BUTTON_DOWN);
			else if ((b == 4 || b == 5) && e.type == X_BUTTON_DOWN) input::wheel(b == 4 ? 1 : -1);
			break;
		}
		case X_MOTION: input::mouse_move(video::to_game(e.motion.x, e.motion.y)); break;
		case X_FOCUS_IN: case X_FOCUS_OUT:
			if (e.focus.mode == 1 || e.focus.mode == 2) break;
			input::focus(e.type == X_FOCUS_IN);
			memset(down, 0, sizeof down);
			if (ic) (e.type == X_FOCUS_IN ? XSetICFocus : XUnsetICFocus)(ic);
			break;
		case X_CONFIGURE:
			if (e.configure.width != room.x || e.configure.height != room.y) { room = {e.configure.width, e.configure.height}; changed = true; }
			break;
		case X_MAP: hidden = false; break;
		case X_UNMAP: hidden = true; break;
		case X_MESSAGE: if ((Id)e.message.l[0] == delete_atom) story::quit = true; break;
		}
	}
}
bool resized() { return std::exchange(changed, false); }
bool minimized() { return hidden; }
V2i size() { return room; }
void close() {
	if (pad >= 0) ::close(pad);
	pad = -1;
	if (!dpy) return;
	if (ic) XDestroyIC(ic);
	if (im) XCloseIM(im);
	if (win) XDestroyWindow(dpy, win);
	XCloseDisplay(dpy);
	dpy = nullptr;
	win = 0;
	ic = nullptr;
	im = nullptr;
}

static bool has(const unsigned char* bits, int b) { return bits[b / 8] >> (b % 8) & 1; }
static bool find_pad() {
	for (int i = 0; i < 64; i++) {
		int f = ::open(format("/dev/input/event%d", i).c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
		if (f < 0) continue;
		unsigned char keys[KEY_MAX / 8 + 1] = {}, axes[ABS_MAX / 8 + 1] = {};
		if (ioctl(f, EVIOCGBIT(EV_KEY, sizeof keys), keys) >= 0 && ioctl(f, EVIOCGBIT(EV_ABS, sizeof axes), axes) >= 0 && has(keys, BTN_GAMEPAD) && has(axes, ABS_X)) {
			input_id id{};
			ioctl(f, EVIOCGID, &id);
			pad_swap = id.vendor == 0x054c || id.vendor == 0x057e;
			pad = f;
			return true;
		}
		::close(f);
	}
	return false;
}
static float axis(int which) {
	input_absinfo a{};
	if (ioctl(pad, EVIOCGABS(which), &a) < 0 || a.maximum <= a.minimum) return 0;
	return std::clamp((a.value - a.minimum) * 2.0f / (a.maximum - a.minimum) - 1, -1.0f, 1.0f);
}
Stick gamepad() {
	Stick s;
	if (pad < 0 && !find_pad()) return s;
	unsigned char k[KEY_MAX / 8 + 1] = {};
	if (ioctl(pad, EVIOCGKEY(sizeof k), k) < 0) {
		::close(pad);
		pad = -1;
		return s;
	}
	s.here = true;
	s.lean = {axis(ABS_X), axis(ABS_Y)};
	const float hx = axis(ABS_HAT0X), hy = axis(ABS_HAT0Y);
	s.held[UP] = hy < -0.5f || has(k, BTN_DPAD_UP);
	s.held[DOWN] = hy > 0.5f || has(k, BTN_DPAD_DOWN);
	s.held[LEFT] = hx < -0.5f || has(k, BTN_DPAD_LEFT);
	s.held[RIGHT] = hx > 0.5f || has(k, BTN_DPAD_RIGHT);
	s.held[ATTACK] = has(k, BTN_SOUTH);
	s.held[DASH] = has(k, BTN_EAST);
	s.held[MAGIC] = has(k, pad_swap ? BTN_WEST : BTN_NORTH);
	s.held[INTERACT] = has(k, pad_swap ? BTN_NORTH : BTN_WEST);
	s.held[POTION] = has(k, BTN_TL);
	s.held[BAG_KEY] = has(k, BTN_SELECT);
	s.held[PAUSE] = has(k, BTN_START);
	return s;
}

bool gl_start(bool debug, std::string& error) {
	lib_gl = dlopen("libGL.so.1", RTLD_NOW | RTLD_GLOBAL);
	bool ok = lib_gl != nullptr;
#define X(ret, name, args) ok = ok && (name = reinterpret_cast<ret (*) args>(dlsym(lib_gl, #name)));
	GLX_FUNCTIONS(X)
#undef X
	if (!ok) { error = "Este Linux não tem OpenGL (libGL)."; return false; }
	const int screen = XDefaultScreen(dpy);
	const int mine = (int)XVisualIDFromVisual(XDefaultVisual(dpy, screen));
	int n = 0;
	Config **all = glXGetFBConfigs(dpy, screen, &n), *best = nullptr;
	for (int i = 0; i < n && !best; i++) {
		int id = 0, twice = 0, kind = 0;
		glXGetFBConfigAttrib(dpy, all[i], 0x800B, &id);
		glXGetFBConfigAttrib(dpy, all[i], 5, &twice);
		glXGetFBConfigAttrib(dpy, all[i], 0x8011, &kind);
		if (id == mine && twice && kind & 1) best = all[i];
	}
	auto create = (Context * (*)(Display*, Config*, Context*, int, const int*)) gl_find("glXCreateContextAttribsARB");
	const int want[] = {0x2091, 4, 0x2092, 3, 0x9126, 1, 0x2094, debug ? 1 : 0, 0};
	gl = best && create ? create(dpy, best, nullptr, 1, want) : nullptr;
	XSync(dpy, 0);
	if (gl && glXMakeCurrent(dpy, win, gl)) return true;
	error = "O jogo precisa de Vulkan 1.3 ou de OpenGL 4.3. Atualize o driver da placa de vídeo.";
	return false;
}
void* gl_find(const char* name) { return glXGetProcAddressARB((const unsigned char*)name); }
void gl_swap(bool vsync) {
	if (interval != vsync) {
		interval = vsync;
		if (auto ext = (void (*)(Display*, Id, int))gl_find("glXSwapIntervalEXT")) ext(dpy, win, interval);
		else if (auto mesa = (int (*)(unsigned))gl_find("glXSwapIntervalMESA")) mesa((unsigned)interval);
	}
	glXSwapBuffers(dpy, win);
}
void gl_stop() {
	if (!gl) return;
	glXMakeCurrent(dpy, 0, nullptr);
	glXDestroyContext(dpy, gl);
	gl = nullptr;
}

void* vk_start() {
	lib_vk = dlopen("libvulkan.so.1", RTLD_NOW);
	return lib_vk ? dlsym(lib_vk, "vkGetInstanceProcAddr") : nullptr;
}
const char* vk_extension() { return "VK_KHR_xlib_surface"; }
void* vk_surface(void* find, void* instance) {
	struct Info { VkStructureType type; const void* next; VkFlags flags; Display* display; Id window; };
	auto make = (VkResult(*)(VkInstance, const Info*, const VkAllocationCallbacks*, VkSurfaceKHR*))((PFN_vkGetInstanceProcAddr)find)((VkInstance)instance, "vkCreateXlibSurfaceKHR");
	Info i{VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR, nullptr, 0, dpy, win};
	VkSurfaceKHR s = VK_NULL_HANDLE;
	return make && make((VkInstance)instance, &i, nullptr, &s) >= 0 ? (void*)s : nullptr;
}
void vk_stop() {
	if (lib_vk) dlclose(lib_vk);
	lib_vk = nullptr;
}
}

int main(int n, char** arg) {
	std::vector<std::wstring> all;
	for (int i = 1; i < n; i++) all.push_back(wide(arg[i]));
	return run(all);
}
