# ============================================================
# LabCompiler project template (works in the LabCompiler of the course and in ours)
#
# To create a new project: copy this folder, rename it, add it to
# glfw-master/OwnProjects/CMakeLists.txt, and change nothing here:
# the project takes the name of its folder.
#
# What the project needs and where it takes it from:
#   my_lib     the folder my_lib/ NEXT TO main.cpp: a copy of the library files the project uses. It always travels with the
#              project, so the project does not need a my_lib anywhere else in the LabCompiler (the course's has none).
#   glad       glad/gl.h next to main.cpp: a small file that includes the glad of the LabCompiler only once.
#   stb_image  glfw-master/deps/stb_image.h (the texture projects).
#   shaders    *.glsl and the folder textures/ are copied to bin/<project name>/ and read when the program runs.
# ============================================================
get_filename_component(PROJECT_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

project( ${PROJECT_NAME} )

# The folder my_lib/ must be inside the project folder. If it is not (it was left out when the folder was copied) the project is
# skipped with a warning, so the rest of the LabCompiler still builds.
if (NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/my_lib/_cpp.hpp)
    message(WARNING "${PROJECT_NAME}: skipped. The folder my_lib is missing INSIDE the project folder (next to main.cpp): copy the whole project folder, not only some files.")
    return()
endif()

# The code uses C++20 (designated initializers, requires, std::span). The course's LabCompiler sets 17 for everything.
if (NOT CMAKE_CXX_STANDARD OR CMAKE_CXX_STANDARD LESS 20)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED TRUE)
endif()

# Put the .exe in glfw-master/bin next to the other projects
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_SOURCE_DIR}/bin)

if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

file(GLOB SOURCES "*.cpp" "*.c")
file(GLOB HEADERS "*.h" "*.hpp")
file(GLOB SHADERS "*.vert" "*.frag" "*.vs" "*.fs" "*.glsl")

if (WIN32)
    set(ICON ../glfw.rc)
elseif (APPLE)
    set(ICON ../glfw.icns)
endif()

add_executable(${PROJECT_NAME} WIN32 MACOSX_BUNDLE ${SOURCES} ${HEADERS} ${SHADERS} ${ICON})

# This folder first: glad/gl.h of the project goes before the one of deps/.
target_include_directories(${PROJECT_NAME} BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# glad2 and stb_image come from glfw-master/deps in every LabCompiler.
target_include_directories(${PROJECT_NAME} PRIVATE ${GLFW_SOURCE_DIR}/deps)

target_link_libraries(${PROJECT_NAME} glfw)

# The copy of my_lib that travels with the project: its .cpp files are compiled into the program.
file(GLOB LOCAL_MY_LIB_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/my_lib/*.cpp")
target_sources(${PROJECT_NAME} PRIVATE ${LOCAL_MY_LIB_SOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/my_lib)
find_package(OpenGL REQUIRED)
target_link_libraries(${PROJECT_NAME} OpenGL::GL)

if (MSVC OR CMAKE_C_SIMULATE_ID STREQUAL "MSVC")
    target_compile_definitions(${PROJECT_NAME} PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# Two texts the program uses to find its files (my_lib/Assets.hpp): the folder of the project, and the name of the
# folder of bin/ where CMake copies the shaders and the pictures.
target_compile_definitions(${PROJECT_NAME} PRIVATE PROJECT_DIR="${CMAKE_CURRENT_SOURCE_DIR}" ASSET_FOLDER="${PROJECT_NAME}")

# MinGW: console+window subsystems, and STATIC libstdc++/libgcc/winpthread
# so the exe runs on any PC without MinGW DLLs on PATH (USB portability)
if (WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(${PROJECT_NAME} PRIVATE "-mconsole" "-mwindows"
                        -static-libgcc -static-libstdc++ -static)
endif()

# Copy what the program reads to bin/<project name>/ (next to the .exe): the shaders and the asset folders.
# (One folder per project: two projects may have a different vertex.glsl.)
set(ASSET_OUTPUT_DIR "${CMAKE_SOURCE_DIR}/bin/${PROJECT_NAME}")
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD COMMAND ${CMAKE_COMMAND} -E make_directory "${ASSET_OUTPUT_DIR}")
file(GLOB GLSL_FILES "${CMAKE_CURRENT_SOURCE_DIR}/*.glsl")
foreach(glslFile ${GLSL_FILES})
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${glslFile}" "${ASSET_OUTPUT_DIR}")
endforeach()
foreach(assetDir textures models shaders images assets)
    if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${assetDir}")
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/${assetDir}"
                "${ASSET_OUTPUT_DIR}/${assetDir}")
    endif()
endforeach()
