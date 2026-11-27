#ifndef __TEXTURE_HPP__
#define __TEXTURE_HPP__

// ============================================================================
// Texture.hpp — pictures on faces, without the OpenGL ceremony.
//
//     Texture letter_u{ "textura_U.png" };               // after the OpenGL context exists; freed when it dies
//     letter_u.bind(0);                                  // before drawing the face that shows it
//     program.set_uniform("u_texture", 0);               // the sampler2D of the fragment shader reads unit 0
//
// Where a file is looked for: see Assets.hpp (next to the .exe in bin/<project>/textures, in the working directory, in the project folder).
// If the file is not found, or is not a picture, a warning is printed and a magenta square is used instead, so the
// program still runs and the missing picture is easy to spot.
//
// The picture is stored so that uv = (0, 0) is its BOTTOM-left corner and (1, 1) its top-right one.
//
//
// Texture_Transform — move, turn or resize the PICTURE on a face. The face (the cubelet) does not move.
//
//     Texture_Transform t;
//     t.rotate(90.0f * time);          // the picture spins on the face, about its own center
//     t.move(0.2f, 0.0f);              // the picture slides 0.2 of the face to the right
//     t.zoom(0.5f);                    // the picture is half the size of the face (outside it the face shows its color)
//     program.set_uniform("u_texture_matrix", t.matrix());
//
// matrix() is a Mat4 like any other of my_lib (mvp = projection * view * model...): the transform of the picture is
// built the same way and is combined by multiplication. It is meant for the vertex uv: uv_in_the_picture = matrix * uv.
// (It is the INVERSE of "where the picture is drawn", because for every point of the face we must find which point of
// the picture lies there. The fragment shader of the texture projects does exactly that.)
// ============================================================================

#include <glad/gl.h>

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "Assets.hpp"
#include "Mat4.hpp"

// STB_IMAGE_STATIC keeps every stb function private to the file that includes this header, so two files may include it.
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstringop-overflow"// a warning inside stb_image.h, not in our code
#endif
#include <stb_image.h>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif


class Texture
{
public:
  GLuint id{};
  int width{};
  int height{};

  explicit Texture(const std::string &file)
  {
    stbi_set_flip_vertically_on_load(1);// stb gives the top row first, OpenGL wants the bottom row first

    const std::string path = find_asset(file);
    int channels = 0;
    unsigned char *pixels = path.empty() ? nullptr : stbi_load(path.c_str(), &width, &height, &channels, 4);

    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    if (pixels != nullptr) {
      glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
      stbi_image_free(pixels);
    } else {
      std::cerr << "warning: texture \"" << file << "\" not found or not readable (looked in the working directory, "
                << "textures/ and " << PROJECT_DIR << "): using a magenta square" << std::endl;
      width = height = 1;
      const unsigned char magenta[4] = { 255, 0, 255, 255 };
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, magenta);
    }
    glGenerateMipmap(GL_TEXTURE_2D);// smaller copies of the picture, so it still looks good when it is drawn small
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  }

  ~Texture()
  {
    if (id != 0) { glDeleteTextures(1, &id); }
  }

  Texture(const Texture &) = delete;
  Texture &operator=(const Texture &) = delete;

  // Use this picture in texture unit `unit` (the sampler2D uniform must hold the same number).
  void bind(GLuint unit = 0) const
  {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, id);
  }
};


class Texture_Transform
{
public:
  Vec2 position{ 0.0f, 0.0f };// where the center of the picture is, relative to the center of the face (1 = a whole face)
  float rotation_deg{ 0.0f }; // counter-clockwise, seen from outside the face, about the center of the picture
  Vec2 scale{ 1.0f, 1.0f };   // size of the picture relative to the face (1 = fills it, 0.5 = half of it)

  // The same things as steps, so they can be added up every frame:  texture.transform.rotate(dt * 90.0f);
  Texture_Transform &move(float dx, float dy) { position.x += dx; position.y += dy; return *this; }
  Texture_Transform &rotate(float degrees_) { rotation_deg += degrees_; return *this; }
  Texture_Transform &zoom(float factor) { scale.x *= factor; scale.y *= factor; return *this; }

  // uv of the face -> uv of the picture. Read right to left: first the face is shifted so the picture center is the
  // origin, then undone the turn and the size of the picture, then the origin goes back to the middle of the picture.
  Mat4 matrix() const
  {
    return mat4_translate({ 0.5f, 0.5f, 0.0f })
           * mat4_scale(1.0f / scale.x, 1.0f / scale.y, 1.0f)
           * mat4_rotate_z(-radians(rotation_deg))
           * mat4_translate({ -0.5f - position.x, -0.5f - position.y, 0.0f });
  }
};

#endif// __TEXTURE_HPP__
