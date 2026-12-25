#include "gl.h"
#include "sistema.h"

#define X(ret, name, args) ret(APIENTRY* name) args = nullptr;
GL_FUNCTIONS(X)
#undef X

namespace gl {
bool load() {
	bool ok = true;
#define X(ret, name, args) name = reinterpret_cast<ret(APIENTRY*) args>(sistema::gl_find(#name)); ok = ok && name;
	GL_FUNCTIONS(X)
#undef X
	return ok;
}
}
