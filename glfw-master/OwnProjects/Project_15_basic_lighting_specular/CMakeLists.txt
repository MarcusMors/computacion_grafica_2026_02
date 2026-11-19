# ============================================================
# Project_15_basic_lighting_specular  -  C++17, self-contained
#
# LearnOpenGL "Basic Lighting", section "Specular Lighting" (src/2.lighting/2.2.basic_lighting_specular).
# Everything the example needs is in this folder:
#   main.cpp                  the program: window, cube, lamp, render loop
#   glad.cpp                  compiles glad's OpenGL loader, once
#   learnopengl/shader_m.h    Shader: reads, compiles and links a vertex + fragment shader
#   learnopengl/camera.h      fly camera (W A S D, mouse, scroll wheel)
#   2.2.*.vs / 2.2.*.fs       the shaders; the lighting (ambient + diffuse + specular) is in 2.2.basic_lighting.fs
#   README.md                 the specular part of Phong explained with numbers
# From LabCompiler it uses only GLFW and two header-only libraries in glfw-master/deps: glad/gl.h and glm/.
# Both LabCompilers (ours and the professor's) have them. It does NOT use my_lib.
#
# Build: put this folder in glfw-master/OwnProjects/, add the line
#     add_subdirectory( Project_15_basic_lighting_specular )
# to glfw-master/OwnProjects/CMakeLists.txt and run _GENERATE_MINGW_x64.bat as usual. Result:
#     glfw-master/bin/Project_15_basic_lighting_specular.exe
#     glfw-master/bin/Project_15_basic_lighting_specular/      <- the shaders, read when the program starts
# ============================================================
get_filename_component(PROJECT_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

project( ${PROJECT_NAME} )

# Put the .exe in glfw-master/bin next to the other projects
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_SOURCE_DIR}/bin)

if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# glm comes with LabCompiler (glfw-master/deps/glm). If it is missing, say so before the compiler errors do.
if (NOT EXISTS "${GLFW_SOURCE_DIR}/deps/glm/glm.hpp")
    message(WARNING "${PROJECT_NAME}: glfw-master/deps/glm not found - this project will not compile without it")
endif()

set(SOURCES main.cpp glad.cpp)
set(HEADERS learnopengl/shader_m.h learnopengl/camera.h)
file(GLOB SHADERS "*.vs" "*.fs")

if (WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../glfw.rc")
    set(ICON ../glfw.rc)   # the same window icon as the other projects
endif()

# Listing the headers and shaders does not compile them; it only shows them in IDEs.
add_executable(${PROJECT_NAME} WIN32 ${SOURCES} ${HEADERS} ${SHADERS} ${ICON})

# C++17 for this project, whatever the rest of the tree uses (ours: C++26).
set_target_properties(${PROJECT_NAME} PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)

# <glad/gl.h> and <glm/...> are found in glfw-master/deps.
target_include_directories(${PROJECT_NAME} PRIVATE ${GLFW_SOURCE_DIR}/deps)

# GLFW only, not my_lib: this is the book's code.
target_link_libraries(${PROJECT_NAME} glfw)

# MinGW: console+window subsystems, and STATIC libstdc++/libgcc/winpthread
# so the exe runs on any PC without MinGW DLLs on PATH (USB portability)
if (WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(${PROJECT_NAME} PRIVATE "-mconsole" "-mwindows"
                        -static-libgcc -static-libstdc++ -static)
endif()

# The shaders are read when the program starts, from bin/<project name>/, next to the .exe.
# main.cpp gets that folder name from SHADER_FOLDER, so renaming this project folder keeps both in step.
# A custom target instead of a POST_BUILD step: it runs on EVERY build, so after editing only a shader, building again
# copies it again (a POST_BUILD step runs only when the .exe itself is linked again).
set(SHADER_OUTPUT_DIR ${CMAKE_SOURCE_DIR}/bin/${PROJECT_NAME})
add_custom_target(${PROJECT_NAME}_shaders ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory ${SHADER_OUTPUT_DIR}
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${SHADERS} ${SHADER_OUTPUT_DIR}
    COMMENT "Copying the shaders of ${PROJECT_NAME} to bin/${PROJECT_NAME}/"
    VERBATIM)
add_dependencies(${PROJECT_NAME} ${PROJECT_NAME}_shaders)
target_compile_definitions(${PROJECT_NAME} PRIVATE SHADER_FOLDER="${PROJECT_NAME}")
