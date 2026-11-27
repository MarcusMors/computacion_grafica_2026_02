#ifndef __LIGHTING_HPP__
#define __LIGHTING_HPP__

// ============================================================================
// Lighting.hpp — the lights of a scene, and how each object answers to them. The model is the one of the course
// (lecture 7, "OpenGL Shading": the function ComputeLight), with everything the lecture lists:
//
//   the four terms        ambient, diffuse (Lambert), specular (the highlight), emission
//   three kinds of light  POINT (a bulb), DIRECTIONAL (the sun: w = 0, infinitely far), SPOT (a flashlight)
//   attenuation           the light of a bulb divided by  constant + linear * d + quadratic * d * d
//   two highlights        BLINN_PHONG  max(N.H, 0)^shininess  (the course's form)    PHONG  max(R.E, 0)^shininess
//   metal or plastic      the highlight takes the color of the surface (metal) or of the light (plastic)
//   three shading models  FLAT, GOURAUD, PHONG: WHERE the formula runs. They are three shader programs (Shading.hpp).
//
// THE SCENE: one Lighting (it owns no GPU objects, so it can be a global created before the window).
//
//     Lighting lighting{
//       .ambient = { .color = colors::white, .intensity = 0.2f },
//       .lights = {
//         Light{ .type = Light_Type::DIRECTIONAL, .position = { 1, 2, 1 } },                         // the sun
//         Light{ .position = { 0, 3, 0 }, .color = colors::gold, .quadratic_attenuation = 0.05f },   // a bulb
//         Light{ .type = Light_Type::SPOT, .position = { 0, 4, 0 }, .spot_direction = { 0, -1, 0 } },// a flashlight
//       },
//     };
//     lighting.send_to(program, camera.position);   // every frame, before drawing (the camera and the lights move)
//     lighting.lights[1].position = { 2, 3, 0 };    // change anything at any time: it is used from the next send_to()
//     lighting.terms.specular = false;               // the WHOLE scene without highlights ("only ambient and diffuse")
//
// EACH OBJECT: a Material (how it shines) and a Receives (which lights reach it, with which terms). A Shape of
// Basic_Shapes.hpp has both as public members and Shape::draw() sends them, so you only set them:
//
//     shape.material = { .specular_intensity = 1.0f, .shininess = 100.0f };
//     shape.receives = Receives::only(SUN);                     // "this object is lit ONLY by the sun"
//     shape.receives = Receives::all_but(LAMP);                 // "everything except that lamp"
//     shape.receives = Receives::nothing();                     // "ambient from the scene, the diffuse from the
//     shape.receives.scene_ambient = 1.0f;                      //  red lamp and the specular from the blue one"
//     shape.receives.from[RED_LAMP].diffuse = 1.0f;
//     shape.receives.from[BLUE_LAMP].specular = 1.0f;
//
// Leave out any field you do not need: they all have defaults (C++ wants the fields in the order written below).
//
// THE FORMULA (lighting.glsl computes it; every term is a color, multiplied channel by channel):
//
//   color = emission                                                            (the material's own light)
//         + scene ambient  * material.ambient  * surface                        * receives.scene_ambient
//         + for every light i that is on:
//             attenuation * spot * ( light color * light.ambient * material.ambient * surface   * receives.from[i].ambient
//                                  + light color * material.diffuse * surface * max(N.L, 0)      * receives.from[i].diffuse
//                                  + light color * specular * max(N.H, 0) ^ shininess            * receives.from[i].specular )
//
//   surface    the color of the surface: the color of the vertices (the sticker), times the picture if it has one
//   N          the normal: the direction the surface looks at (length 1)
//   L          from the surface TOWARDS the light;  E (or V) from the surface towards the eye (the camera)
//   H          normalize(L + E), halfway between L and E. When H lines up with N the light bounces into the eye.
//   specular   material.specular * material.specular_intensity (plastic), or that times the surface color (metal)
//   attenuation, spot   1 for the sun; see Light below for bulbs and flashlights.
// Each lighting.terms switch (ambient, diffuse, specular, emission) turns that term off in the whole scene.
//
// THE CONTRACT WITH THE SHADER: the uniform names below must be the ones of lighting.glsl, and MAX_LIGHTS the same.
// "World coordinates": the shaders compute the light with world positions and normals (the model matrix alone).
// ============================================================================

#include <array>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "_cpp.hpp"  // Program
#include "Colors.hpp"// colors::white (and Vec3)
#include "Mat4.hpp"  // Vec3 * float, radians()

// The size of the arrays in lighting.glsl (const int MAX_LIGHTS there). More lights cost more for every pixel.
inline constexpr int MAX_LIGHTS = 8;


// The light that is everywhere and comes from no direction (the lecture's "global constant"): it stands in for the
// light that bounces around a room, so the faces no light reaches are not black.
class Ambient_Light
{
public:
  Vec3 color = colors::white;
  float intensity = 0.2f;// 0 = no ambient light: what no light reaches is black
};


// The three kinds of light of the lecture. The numbers are the ones lighting.glsl uses (POINT = 0 ...).
enum class Light_Type
{
  POINT,      // a bulb: it is at `position` and shines in every direction
  DIRECTIONAL,// the sun: so far away that its rays are parallel. `position` is the direction TOWARDS it
  SPOT,       // a flashlight: a bulb that only shines inside a cone around `spot_direction`
};


class Light
{
public:
  Light_Type type = Light_Type::POINT;

  // POINT, SPOT: where the light is (world coordinates).
  // DIRECTIONAL: the direction TOWARDS the light, seen from anywhere: { 0, 1, 0 } = straight above, { 1, 1, 0 } = up and
  // to the right. Its length does not matter. (The lecture writes it as a position with w = 0: a point infinitely far.)
  Vec3 position{ 3.0f, 3.0f, 5.0f };

  Vec3 color = colors::white;
  float intensity = 1.0f;// 0 = dark, 1 = its color as it is, 2 = twice as bright
  bool on = true;        // false = switched off (it keeps its place in `lights`, so the numbers of the others stay)

  // The part of this light that bounces everywhere: it lights every face, even the ones that look away (the
  // per-light ambient of old OpenGL). 0 = none: the ambient light of the scene is the Ambient_Light, not this.
  float ambient = 0.0f;

  // POINT, SPOT: the light is divided by  constant + linear * d + quadratic * d * d,  d = the distance to the light.
  // 1, 0, 0 = it never fades (the usual choice, the lecture says). Real bulbs fade with d * d (quadratic); tubes with d.
  float constant_attenuation = 1.0f;
  float linear_attenuation = 0.0f;
  float quadratic_attenuation = 0.0f;

  // SPOT only: where the cone points, how wide it is, and how its light gathers to the center.
  Vec3 spot_direction{ 0.0f, -1.0f, 0.0f };// FROM the light outwards (its length does not matter)
  float spot_cutoff_degrees = 30.0f;        // half the opening of the cone: outside it there is no light
  float spot_exponent = 0.0f;               // 0 = the whole cone equally bright; 10, 50... = brighter at the center
                                            // (inside the cone the light is multiplied by cos(angle) ^ spot_exponent)

  // Sets u_lights[index] (the struct Light of lighting.glsl).
  void send_to(const Program &program, int index) const
  {
    const std::string name = "u_lights[" + std::to_string(index) + "].";// an element is named as in the shader
    program.set_uniform(name + "on", on);
    program.set_uniform(name + "type", static_cast<int>(type));
    program.set_uniform(name + "position", position);
    program.set_uniform(name + "color", color * intensity);
    program.set_uniform(name + "ambient", ambient);
    program.set_uniform(name + "constant_attenuation", constant_attenuation);
    program.set_uniform(name + "linear_attenuation", linear_attenuation);
    program.set_uniform(name + "quadratic_attenuation", quadratic_attenuation);
    program.set_uniform(name + "spot_direction", spot_direction);
    // The shader compares cosines (dot products), so it gets the cosine of the cutoff, not the angle.
    program.set_uniform(name + "spot_cos_cutoff", std::cos(radians(spot_cutoff_degrees)));
    program.set_uniform(name + "spot_exponent", spot_exponent);
  }
};


// Which terms the WHOLE scene computes. "Only ambient", "only diffuse", "ambient and specular"... : switch the others off.
class Terms
{
public:
  bool ambient = true;
  bool diffuse = true;
  bool specular = true;
  bool emission = true;
};


// The two formulas of the highlight in the lecture.
enum class Highlight
{
  BLINN_PHONG,// max(N.H, 0) ^ shininess, H halfway between L and E: the form the course uses (ComputeLight)
  PHONG,      // max(R.E, 0) ^ shininess, R the mirror of L about N: the original Phong formula (smaller highlight)
};


// How a surface answers to light. Its own color (the "diffuse color" of the lecture) is the color of its vertices, so
// it is not here: one Material serves surfaces of every color.
class Material
{
public:
  float ambient = 1.0f;// how much of the ambient light it sends back (times its color). 0 = black where no light reaches
  float diffuse = 1.0f;// how much of the diffuse light it sends back (times its color)

  Vec3 specular = colors::white;  // the color of the highlight (plastic: white, the color of the light)
  float specular_intensity = 0.5f;// 0 = matte (no highlight at all), 1 = the full light
  float shininess = 32.0f;        // the size of the highlight: 4..8 a wide soft glow, 32..64 plastic, 256 a tiny dot
  bool metal = false;             // true: the highlight is ALSO multiplied by the surface color (a gold ball shines gold)

  Vec3 emission = colors::black;// light of its own, added as it is: it ignores every light (a lamp, a screen). It does
                                // NOT light anything else (the lecture: "emission does not affect other lighting")

  // Sets u_material (the struct Material of lighting.glsl).
  void send_to(const Program &program) const
  {
    program.set_uniform("u_material.ambient", ambient);
    program.set_uniform("u_material.diffuse", diffuse);
    program.set_uniform("u_material.specular", specular * specular_intensity);
    program.set_uniform("u_material.shininess", shininess);
    program.set_uniform("u_material.metal", metal);
    program.set_uniform("u_material.emission", emission);
  }
};


// What an object takes from ONE light: 1 = all of that term, 0 = none of it (0.5 = half).
class From_Light
{
public:
  float ambient = 1.0f;// matters only if the light has an `ambient` of its own
  float diffuse = 1.0f;
  float specular = 1.0f;
};


// Which lights reach an object, and with which terms. By default: everything from every light.
// The lights are named by their place in lighting.lights (give the places names: constexpr int SUN = 0;).
class Receives
{
public:
  float scene_ambient = 1.0f;              // the Ambient_Light of the scene: 1 = yes, 0 = no
  std::array<From_Light, MAX_LIGHTS> from{};// from[i]: what it takes from lighting.lights[i]

  // Everything from every light, and the ambient light of the scene (the default).
  static Receives everything() { return Receives{}; }

  // Nothing at all: black, unless the material has emission. Start from here and switch on what you want.
  static Receives nothing()
  {
    Receives r;
    r.scene_ambient = 0.0f;
    for (From_Light &f : r.from) { f = { .ambient = 0.0f, .diffuse = 0.0f, .specular = 0.0f }; }
    return r;
  }

  // Only light number `light` (all its terms). Not even the ambient light of the scene: add it with
  // `.scene_ambient = 1` if the faces that look away from that light must not be black.
  static Receives only(int light)
  {
    Receives r = nothing();
    r.from.at(light) = From_Light{};
    return r;
  }

  // Everything except light number `light`.
  static Receives all_but(int light)
  {
    Receives r;
    r.from.at(light) = { .ambient = 0.0f, .diffuse = 0.0f, .specular = 0.0f };
    return r;
  }

  // Sets u_receives_scene_ambient and u_receives[] of lighting.glsl.
  void send_to(const Program &program) const
  {
    program.set_uniform("u_receives_scene_ambient", scene_ambient);
    for (int i = 0; i < MAX_LIGHTS; ++i) {
      const std::string name = "u_receives[" + std::to_string(i) + "].";
      program.set_uniform(name + "ambient", from[i].ambient);
      program.set_uniform(name + "diffuse", from[i].diffuse);
      program.set_uniform(name + "specular", from[i].specular);
    }
  }
};


// Everything of the scene together, and the one call that sends it to a program.
class Lighting
{
public:
  Ambient_Light ambient;
  std::vector<Light> lights;// at most MAX_LIGHTS
  Terms terms;
  Highlight highlight = Highlight::BLINN_PHONG;

  // Sets the scene's uniforms of lighting.glsl. `eye_position` is where the camera is (camera.position): the
  // highlight depends on it. Call it every frame, before drawing, for the program you draw with.
  void send_to(const Program &program, const Vec3 &eye_position) const
  {
    if (static_cast<int>(lights.size()) > MAX_LIGHTS) {
      throw std::length_error("Lighting: " + std::to_string(lights.size()) + " lights, but the shaders have room for "
                              + std::to_string(MAX_LIGHTS) + " (MAX_LIGHTS in Lighting.hpp and in lighting.glsl)");
    }
    program.set_uniform("u_eye_position", eye_position);
    program.set_uniform("u_ambient_light", ambient.color * ambient.intensity);
    program.set_uniform("u_terms.ambient", terms.ambient);
    program.set_uniform("u_terms.diffuse", terms.diffuse);
    program.set_uniform("u_terms.specular", terms.specular);
    program.set_uniform("u_terms.emission", terms.emission);
    program.set_uniform("u_mirror_highlight", highlight == Highlight::PHONG);
    program.set_uniform("u_light_count", static_cast<int>(lights.size()));
    for (int i = 0; i < static_cast<int>(lights.size()); ++i) { lights[i].send_to(program, i); }
  }
};

#endif// __LIGHTING_HPP__
