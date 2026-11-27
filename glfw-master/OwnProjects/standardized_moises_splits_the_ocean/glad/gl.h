// glad/gl.h OF THIS PROJECT. It is not glad: it is the door to the glad of the LabCompiler (glfw-master/deps/glad/gl.h).
//
// Why it exists:
//  1. The glad of some LabCompilers (the course's) has no protection against being included twice in a file that defines
//     GLAD_GL_IMPLEMENTATION: the second #include repeats the definitions and the compiler says "redefinition of
//     GLAD_GL_VERSION_1_0 ...". my_lib's headers all include <glad/gl.h>, so here it is included ONCE.
//  2. That glad may be made for OpenGL 3.3 only. my_lib mentions a few newer names (tessellation shaders, patches) in
//     code this project does not run: they are given a value here when glad does not have them, so everything compiles.
//
// This folder comes first in the include path (see CMakeLists.txt), and #include_next goes on to the next glad/gl.h.
#ifndef PROJECT_GLAD_GL_ONCE_H
#define PROJECT_GLAD_GL_ONCE_H

#include_next <glad/gl.h>

#ifndef GL_PATCHES
#define GL_PATCHES 0x000E
#endif
#ifndef GL_TESS_CONTROL_SHADER
#define GL_TESS_CONTROL_SHADER 0x8E88
#endif
#ifndef GL_TESS_EVALUATION_SHADER
#define GL_TESS_EVALUATION_SHADER 0x8E87
#endif

#endif// PROJECT_GLAD_GL_ONCE_H
