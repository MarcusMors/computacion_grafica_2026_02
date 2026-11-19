#ifndef __LIGHTING_HPP__
#define __LIGHTING_HPP__

// ============================================================================
// Lighting.hpp — the light of a scene in a few readable lines: the ambient light, one light (a lamp), and how shiny
// the surfaces are. One call sends all of it to the shaders.
//
//     Lighting lighting{
//       .ambient  = { .color = colors::white, .intensity = 0.2f },
//       .light    = { .position = { 3, 3, 5 }, .color = colors::white, .intensity = 1.0f },
//       .material = { .specular = colors::white, .specular_intensity = 0.5f, .shininess = 32.0f },
//     };
//
//     lighting.send_to(program, camera.position);   // every frame, before drawing (the camera moves)
//     lighting.light.position = { 0, 5, 0 };        // change anything at any time; it is used from the next send_to()
//
// Leave out what you do not need: every field has a default (C++ wants the fields in the order written below).
// A Lighting owns no GPU objects, so it can be a global or a constant, created before the OpenGL context exists.
//
// THE MODEL: the one of the course (the function ComputeLight), computed for every pixel by the fragment shader:
//
//     color = ambient + lambert + phong
//
//     ambient = ambient light                     * surface color
//     lambert = light color * surface color       * max(dot(N, L), 0)
//     phong   = light color * specular            * max(dot(N, H), 0) ^ shininess
//
//   N  the normal: the direction the surface looks at (length 1)
//   L  the direction from the surface towards the light
//   V  the direction from the surface towards the eye (the camera)
//   H  = normalize(L + V), halfway between L and V. When H lines up with N, the light bounces straight into the eye:
//      that is the highlight. (Using H instead of the mirror direction is the Blinn-Phong variant of Phong.)
//   "surface color" is the color of the vertices (the sticker); the specular color and the shininess are here.
//
// THE SHADER declares these uniforms, with these names (send_to() sets all of them; one the shader does not use is
// skipped with a warning, it is not an error):
//     uniform vec3  u_ambient_light;    ambient.color * ambient.intensity
//     uniform vec3  u_light_position;   light.position          (world coordinates)
//     uniform vec3  u_light_color;      light.color * light.intensity
//     uniform vec3  u_specular;         material.specular * material.specular_intensity
//     uniform float u_shininess;        material.shininess
//     uniform vec3  u_eye_position;     the position of the camera (world coordinates)
// "World coordinates" means the shader must compute the lighting with world positions and normals, i.e. with the
// model matrix alone (not with projection * view * model).
// ============================================================================

#include "_cpp.hpp"  // Program
#include "Colors.hpp"// colors::white (and Vec3)
#include "Mat4.hpp"  // Vec3 * float


// The light that is everywhere and comes from no direction: it keeps the faces the light does not reach from being
// black. It stands in for the light that bounces around a room.
class Ambient_Light
{
public:
  Vec3 color = colors::white;
  float intensity = 0.2f;// 0 = no ambient light: what the light does not reach is black
};


// A light at a point that shines in every direction, like a bulb (a "point light").
class Light
{
public:
  Vec3 position{ 3.0f, 3.0f, 5.0f };// world coordinates
  Vec3 color = colors::white;
  float intensity = 1.0f;// 0 = off, 1 = its color as it is, 2 = twice as bright
};


// How a surface shines. Its own color (the diffuse color, used by ambient and lambert) is the color of its vertices,
// so it is not here: one Material serves surfaces of every color.
class Material
{
public:
  Vec3 specular = colors::white;// the color of the highlight: white for plastic and paint
  float specular_intensity = 0.5f;// 0 = matte (no highlight at all), 1 = the full light
  float shininess = 32.0f;// the size of the highlight: 4..8 a wide soft glow, 32..64 plastic, 256 a tiny sharp dot
};


// Everything together, and the one call that sends it to a program.
class Lighting
{
public:
  Ambient_Light ambient;
  Light light;
  Material material;

  // Sets the six uniforms listed at the top of this file. `eye_position` is where the camera is (camera.position).
  void send_to(const Program &program, const Vec3 &eye_position) const
  {
    program.set_uniform("u_ambient_light", ambient.color * ambient.intensity);
    program.set_uniform("u_light_position", light.position);
    program.set_uniform("u_light_color", light.color * light.intensity);
    program.set_uniform("u_specular", material.specular * material.specular_intensity);
    program.set_uniform("u_shininess", material.shininess);
    program.set_uniform("u_eye_position", eye_position);
  }
};

#endif// __LIGHTING_HPP__
