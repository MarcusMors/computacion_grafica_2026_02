// ============================================================
// glad.cpp - the ONE file that compiles glad's OpenGL loader.
//
// <glad/gl.h> is "header-only": the declarations are always there, but the loader itself (the function pointers and
// gladLoadGL) is only compiled where GLAD_GL_IMPLEMENTATION is defined. That must happen in exactly one .cpp file.
//
// Why not define it at the top of main.cpp: main.cpp includes gl.h, and then shader_m.h includes it again. In the
// professor's LabCompiler gl.h has no "only once" guard around the loader, so the second include would compile the
// loader a second time and the build would stop with "redefinition" errors. A file of its own avoids that everywhere.
// ============================================================
#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
