#include "gl.h"

#define X(ret, name, args) ret(APIENTRY* name) args = nullptr;
GL_FUNCTIONS(X)
#undef X

// Em notebooks com duas placas de vídeo, pede a mais forte.
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

namespace gl {
bool load() {
	bool ok = true;
#define X(ret, name, args) name = reinterpret_cast<ret(APIENTRY*) args>(wglGetProcAddress(#name)); ok = ok && name;
	GL_FUNCTIONS(X)
#undef X
	return ok;
}
}  // namespace gl
