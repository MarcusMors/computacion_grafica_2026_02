#ifndef __SHADING_HPP__
#define __SHADING_HPP__

// ============================================================================
// Shading.hpp — the three shading models of the course (lecture 7), one shader program each, and the keys that switch
// the lighting while the program runs.
//
//   FLAT     one plain color per triangle, lit at one of its corners       flat_vertex.glsl    + flat_fragment.glsl
//   GOURAUD  lit at the corners, the colors blended across the triangle    gouraud_vertex.glsl + gouraud_fragment.glsl
//   PHONG    lit at every pixel, with the normal blended across (default)  phong_vertex.glsl   + phong_fragment.glsl
//
// The formula itself is written once, in lighting.glsl: load_lit_shader() pastes it into the shader that computes the
// light (the vertex shader for FLAT and GOURAUD, the fragment shader for PHONG). That is the whole difference between
// the three: WHERE the same formula runs.
//
//     Lit_Programs programs;                          // in init() (needs the OpenGL context): reads and compiles all 3
//     programs.shading = Shading::GOURAUD;            // any time
//     const Program &program = programs.current();    // every frame: the one to draw with
//     lighting.send_to(program, camera.position);
//     shape.draw(program, view_projection, model);
//
// THE LIGHTING KEYS (handle_lighting_key, call it from the key callback):
//     F1 F2 F3 F4    ambient, diffuse, specular, emission on / off in the whole scene   (lighting.terms)
//     F5             the next shading model: FLAT -> GOURAUD -> PHONG -> FLAT
//     F6             the highlight: BLINN_PHONG (N.H, the course) <-> PHONG (R.E)
//     1 .. 8         light number 0 .. 7 on / off
// lighting_summary() writes the current state in one line (for the console or the window title).
// ============================================================================

#include <GLFW/glfw3.h>

#include <string>

#include "_cpp.hpp"    // Program
#include "Assets.hpp"  // read_text_file, load_shader
#include "Lighting.hpp"// Lighting


enum class Shading { FLAT, GOURAUD, PHONG };

inline const char *shading_name(Shading shading)
{
  switch (shading) {
    case Shading::FLAT: return "FLAT";
    case Shading::GOURAUD: return "GOURAUD";
    default: return "PHONG";
  }
}


// A shader file with lighting.glsl pasted right after its first line (its #version line).
// The two #line lines keep the line numbers of compile errors right: "1:<line>" is a line of lighting.glsl and
// "0:<line>" a line of `file`.
inline Shader_Source load_lit_shader(const std::string &file)
{
  const std::string text = read_text_file(file);
  const std::size_t after_version = text.find('\n') + 1;
  const std::string source = text.substr(0, after_version) + "#line 1 1\n" + read_text_file("lighting.glsl")
                             + "\n#line 2 0\n" + text.substr(after_version);
  return Shader_Source(std::string_view{ source });// Shader_Source keeps its own copy of the text
}


// The three programs. Not copyable (Program owns a GPU object): create it with new in init(), like a Shape.
class Lit_Programs
{
public:
  Shading shading = Shading::PHONG;// the one current() gives

  Lit_Programs()
  {
    flat_.attach({ .vertex = load_lit_shader("flat_vertex.glsl"), .fragment = load_shader("flat_fragment.glsl") });
    gouraud_.attach({ .vertex = load_lit_shader("gouraud_vertex.glsl"), .fragment = load_shader("gouraud_fragment.glsl") });
    phong_.attach({ .vertex = load_shader("phong_vertex.glsl"), .fragment = load_lit_shader("phong_fragment.glsl") });
  }

  const Program &get(Shading which) const
  {
    switch (which) {
      case Shading::FLAT: return flat_;
      case Shading::GOURAUD: return gouraud_;
      default: return phong_;
    }
  }
  const Program &current() const { return get(shading); }

  // FLAT -> GOURAUD -> PHONG -> FLAT
  void next()
  {
    shading = (shading == Shading::FLAT) ? Shading::GOURAUD : (shading == Shading::GOURAUD) ? Shading::PHONG : Shading::FLAT;
  }

private:
  Program flat_;
  Program gouraud_;
  Program phong_;
};


// The state of the lighting in one line, e.g.  "PHONG | Blinn-Phong | ambient diffuse specular emission | lights 0 1 -2"
// (a light with a minus sign is off).
inline std::string lighting_summary(const Lighting &lighting, const Lit_Programs &programs)
{
  std::string text = std::string{ shading_name(programs.shading) } + " | "
                     + (lighting.highlight == Highlight::BLINN_PHONG ? "Blinn-Phong" : "Phong") + " |";
  if (lighting.terms.ambient) { text += " ambient"; }
  if (lighting.terms.diffuse) { text += " diffuse"; }
  if (lighting.terms.specular) { text += " specular"; }
  if (lighting.terms.emission) { text += " emission"; }
  text += " | lights";
  for (std::size_t i = 0; i < lighting.lights.size(); ++i) {
    text += (lighting.lights[i].on ? " " : " -") + std::to_string(i);
  }
  return text;
}


// The lighting keys (see the top of this file). Returns true if `key` was one of them, so the caller can print
// lighting_summary() or ignore the key. Call it only for presses (action == GLFW_PRESS).
inline bool handle_lighting_key(int key, Lighting &lighting, Lit_Programs &programs)
{
  switch (key) {
    case GLFW_KEY_F1: lighting.terms.ambient = !lighting.terms.ambient; return true;
    case GLFW_KEY_F2: lighting.terms.diffuse = !lighting.terms.diffuse; return true;
    case GLFW_KEY_F3: lighting.terms.specular = !lighting.terms.specular; return true;
    case GLFW_KEY_F4: lighting.terms.emission = !lighting.terms.emission; return true;
    case GLFW_KEY_F5: programs.next(); return true;
    case GLFW_KEY_F6:
      lighting.highlight = (lighting.highlight == Highlight::BLINN_PHONG) ? Highlight::PHONG : Highlight::BLINN_PHONG;
      return true;
    default: break;
  }
  // The keys 1 .. 8 of the top row are GLFW_KEY_1 .. GLFW_KEY_8, one after the other.
  if (key >= GLFW_KEY_1 && key <= GLFW_KEY_8) {
    const std::size_t light = static_cast<std::size_t>(key - GLFW_KEY_1);
    if (light < lighting.lights.size()) {
      lighting.lights[light].on = !lighting.lights[light].on;
      return true;
    }
  }
  return false;
}

#endif// __SHADING_HPP__
