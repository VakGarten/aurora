#pragma once

namespace x11 {
struct Display;
struct Visual;
struct Im;
struct Ic;
struct Config;
struct Context;
using Id = unsigned long;
using KeySym = unsigned long;

struct Head { int type; unsigned long serial; int sent; Display* display; Id window; };
struct Key : Head { Id root, sub; unsigned long time; int x, y, x_root, y_root; unsigned state, keycode; int same; };
struct Button : Head { Id root, sub; unsigned long time; int x, y, x_root, y_root; unsigned state, button; int same; };
struct Motion : Head { Id root, sub; unsigned long time; int x, y, x_root, y_root; unsigned state; char hint; int same; };
struct Focus : Head { int mode, detail; };
struct Configure : Head { Id window2; int x, y, width, height, border; Id above; int override_; };
struct Message : Head { Id kind; int format; long l[5]; };
union Event { int type; Head head; Key key; Button button; Motion motion; Focus focus; Configure configure; Message message; long pad[24]; };

struct Attributes {
	Id back_pixmap; unsigned long back; Id border_pixmap; unsigned long border;
	int bit_gravity, win_gravity, backing; unsigned long planes, pixel; int under; long events, never; int override_; Id colors, cursor;
};
struct Size { long flags; int x, y, w, h, min_w, min_h, max_w, max_h, inc_w, inc_h, a0, a1, a2, a3, base_w, base_h, gravity; };
struct Class { char *name, *kind; };

enum Kind { X_KEY_DOWN = 2, X_KEY_UP = 3, X_BUTTON_DOWN = 4, X_BUTTON_UP = 5, X_MOTION = 6, X_FOCUS_IN = 9, X_FOCUS_OUT = 10, X_UNMAP = 18, X_MAP = 19, X_CONFIGURE = 22, X_MESSAGE = 33 };

#define X11_FUNCTIONS(X) \
	X(int, XInitThreads, ()) \
	X(Display*, XOpenDisplay, (const char*)) \
	X(int, XCloseDisplay, (Display*)) \
	X(int, XDefaultScreen, (Display*)) \
	X(Id, XRootWindow, (Display*, int)) \
	X(Visual*, XDefaultVisual, (Display*, int)) \
	X(Id, XVisualIDFromVisual, (Visual*)) \
	X(int, XDefaultDepth, (Display*, int)) \
	X(int, XDisplayWidth, (Display*, int)) \
	X(int, XDisplayHeight, (Display*, int)) \
	X(Id, XCreateWindow, (Display*, Id, int, int, unsigned, unsigned, unsigned, int, unsigned, Visual*, unsigned long, Attributes*)) \
	X(int, XDestroyWindow, (Display*, Id)) \
	X(int, XMapRaised, (Display*, Id)) \
	X(int, XStoreName, (Display*, Id, const char*)) \
	X(int, XSetClassHint, (Display*, Id, Class*)) \
	X(void, XSetWMNormalHints, (Display*, Id, Size*)) \
	X(Id, XInternAtom, (Display*, const char*, int)) \
	X(int, XSetWMProtocols, (Display*, Id, Id*, int)) \
	X(int, XChangeProperty, (Display*, Id, Id, Id, int, int, const unsigned char*, int)) \
	X(int, XSendEvent, (Display*, Id, int, long, Event*)) \
	X(int, XPending, (Display*)) \
	X(int, XNextEvent, (Display*, Event*)) \
	X(int, XFilterEvent, (Event*, Id)) \
	X(int, XFlush, (Display*)) \
	X(int, XSync, (Display*, int)) \
	X(KeySym, XLookupKeysym, (Key*, int)) \
	X(int, XkbSetDetectableAutoRepeat, (Display*, int, int*)) \
	X(Id, XCreateFontCursor, (Display*, unsigned)) \
	X(int, XDefineCursor, (Display*, Id, Id)) \
	X(void*, XSetErrorHandler, (int (*)(Display*, void*))) \
	X(char*, XSetLocaleModifiers, (const char*)) \
	X(Im*, XOpenIM, (Display*, void*, char*, char*)) \
	X(int, XCloseIM, (Im*)) \
	X(Ic*, XCreateIC, (Im*, ...)) \
	X(void, XDestroyIC, (Ic*)) \
	X(void, XSetICFocus, (Ic*)) \
	X(void, XUnsetICFocus, (Ic*)) \
	X(int, Xutf8LookupString, (Ic*, Key*, char*, int, KeySym*, int*))

#define GLX_FUNCTIONS(X) \
	X(Config**, glXGetFBConfigs, (Display*, int, int*)) \
	X(int, glXGetFBConfigAttrib, (Display*, Config*, int, int*)) \
	X(void*, glXGetProcAddressARB, (const unsigned char*)) \
	X(int, glXMakeCurrent, (Display*, Id, Context*)) \
	X(void, glXDestroyContext, (Display*, Context*)) \
	X(void, glXSwapBuffers, (Display*, Id))
}
