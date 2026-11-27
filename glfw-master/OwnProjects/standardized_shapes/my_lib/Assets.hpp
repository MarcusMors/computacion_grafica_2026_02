#ifndef __ASSETS_HPP__
#define __ASSETS_HPP__

// ============================================================================
// Assets.hpp — find the files a program reads while it runs (shaders, pictures) and read them.
//
//     program.attach({ .vertex = load_shader("vertex.glsl"), .fragment = load_shader("fragment.glsl") });
//     std::string path = find_asset("textura_U.png");        // "" if it is nowhere
//
// Why at run time and not inside the program: the shader files stay plain files you can read and edit (and the program
// does not need #embed, which only the newest compilers have).
//
// Where a file is looked for, in this order (the first one that exists wins). "cwd" is the working directory of the
// program, which is glfw-master/bin when you start the .exe from there:
//     cwd/<ASSET_FOLDER>/<file>      CMake copies the shaders and the textures/ folder of a project to bin/<project name>/
//     cwd/<ASSET_FOLDER>/textures/<file>, cwd/<ASSET_FOLDER>/shaders/<file>
//     cwd/<file>, cwd/textures/<file>, cwd/shaders/<file>
//     PROJECT_DIR/<file>, PROJECT_DIR/textures/<file>, PROJECT_DIR/shaders/<file>      the project's own folder
// PROJECT_DIR and ASSET_FOLDER are text macros that the CMakeLists.txt of the project defines; without them they are ".".
// ============================================================================

#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "Shader_Source.hpp"

#ifndef PROJECT_DIR
#define PROJECT_DIR "."
#endif
#ifndef ASSET_FOLDER
#define ASSET_FOLDER "."
#endif

// All the places where `file` is looked for, in order.
inline std::vector<std::string> asset_places(const std::string &file)
{
  const std::string folder = ASSET_FOLDER;
  const std::string project = PROJECT_DIR;
  std::vector<std::string> places;
  for (const std::string &base : { folder + "/", std::string{}, project + "/" }) {
    for (const std::string &sub : { std::string{}, std::string{ "textures/" }, std::string{ "shaders/" } }) {
      places.push_back(base + sub + file);
    }
  }
  return places;
}

// The path of the file, or "" if it is nowhere.
inline std::string find_asset(const std::string &file)
{
  for (const std::string &place : asset_places(file)) {
    if (std::filesystem::is_regular_file(place)) { return place; }
  }
  return {};
}

// The whole file as text. Throws std::runtime_error, saying where it looked, if the file is nowhere.
inline std::string read_text_file(const std::string &file)
{
  const std::string path = find_asset(file);
  if (path.empty()) {
    std::string message = "file \"" + file + "\" not found. Looked in:";
    for (const std::string &place : asset_places(file)) { message += "\n  " + place; }
    message += "\n(start the program from glfw-master/bin: CMake copies the files of the project there)";
    throw std::runtime_error(message);
  }
  std::ifstream in{ path, std::ios::binary };
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

// A shader read from a file: program.attach({ .vertex = load_shader("vertex.glsl"), ... })
inline Shader_Source load_shader(const std::string &file)
{
  return Shader_Source(std::string_view{ read_text_file(file) });// Shader_Source copies the text
}

#endif// __ASSETS_HPP__
