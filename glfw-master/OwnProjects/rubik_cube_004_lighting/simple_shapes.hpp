#ifndef __SIMPLE_SHAPES_HPP__
#define __SIMPLE_SHAPES_HPP__

// ============================================================================
// simple_shapes.hpp — a few ready-made shapes, each one a single function call.
//
//     std::vector<Color> p_colors = { colors::red, colors::blue, colors::green, { 255, 255, 255, 0.5f }, colors::green };
//     Shape p = pyramid({ .base = 5, .base_color = colors::black, .colors = p_colors,
//                         .border_colors = colors::black, .border_width = 10 });
//     Shape b = cube({ .x_length = 20, .y_length = 50, .z_length = 100, .colors = p_colors });
//     Shape s = sphere({ .radius = 2, .colors = p_colors });
//     Shape t = triangle_2d({ .base = 2, .height = 3, .color = colors::red });
//     Shape q = square_2d({ .side = 1, .color = { 255, 255, 255, 0.5f } });
//     Shape c = circle_2d({ .radius = 1, .color = colors::lime });
//
//     p.draw(program, projection * view, model);        // every frame
//
// LIGHTING (rubik_cube_004_lighting): every vertex also carries the NORMAL of its face (the direction the face looks
// at, length 1), and draw() sends the model matrix on its own (u_model) next to u_mvp, so the shaders can compute the
// light in world coordinates. The faces are flat, so all the vertices of a face share one normal; the border of a
// face gets the same normal as the face (the black edges of a real cube shine too).
//
// Create a Shape in init() (it owns GPU objects, so the OpenGL context must exist) and destroy it before
// glfwDestroyWindow, like everything in my_lib that owns a VAO / VBO.
//
// COLORS
//   A color is a Color: r, g, b, a. It can be written in any of these ways:
//     colors::red                       a my_lib color (Colors.hpp), alpha = 1
//     Vec3{ 1, 0, 0 }  or  Vec4{ 1, 0, 0, 0.5f }   any Vec3 / Vec4 of my_lib, taken exactly as it is (0..1)
//     { 0.2f, 0.4f, 1.0f }              r, g, b in 0..1, alpha 1
//     { 255, 255, 255, 0.5f }           r, g, b in 0..255 (if ANY of them is bigger than 1 they are all 0..255)
//   The ALPHA is always 0 .. 1: 0 = invisible, 1 = opaque, 0.5 = half transparent. (An alpha bigger than 1 is taken as
//   0..255 too, so { 255, 255, 255, 128 } is also half transparent.)   The one ambiguity: { 1, 1, 1 } is white
//   (0..1), never "almost black" (0..255).
//   Where a shape takes "colors" you may give ONE color or a whole list (std::vector<Color>, std::vector<Vec4>,
//   { red, blue }...). The list is used face by face and starts again when it runs out, so { red, blue } paints the
//   faces red, blue, red, blue...
//
// FACE ORDER (the order of the list)
//   pyramid : the base first, then the sides one by one      (border_colors follows the same order)
//   cube    : +X, -X, +Y, -Y, +Z, -Z  (right, left, up, down, front, back)
//   sphere  : row by row from the top, every cell of the grid is a face
//
// TRANSPARENCY
//   Alpha blending is switched on with  glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);  (init()).
//   OpenGL blends in drawing order, so draw the opaque shapes first and the transparent ones last, the farthest first.
//   Inside ONE shape the faces are not sorted.
//
// BORDER WIDTH
//   glLineWidth(border_width) is used as it is. Core-profile drivers are allowed to cap it (macOS gives 1).
// ============================================================================

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <numbers>
#include <type_traits>
#include <vector>

#include "_cpp.hpp"   // Program, GL_Draw
#include "Buffers.hpp"// Vec2, Vec3, Vec4, Vertex_Array, Buffer, Index_Buffer
#include "Mat4.hpp"   // Mat4, dot()


// ----------------------------------------------------------------------------------------------------------------
// Color
// ----------------------------------------------------------------------------------------------------------------
class Color
{
public:
  float r{ 0.0f }, g{ 0.0f }, b{ 0.0f }, a{ 1.0f };

  constexpr Color() = default;

  // Four numbers: see COLORS at the top. The channels are 0..1, or r, g, b are 0..255 when any is bigger than 1.
  constexpr Color(float red, float green, float blue, float alpha = 1.0f)
  {
    const bool bytes = red > 1.0f || green > 1.0f || blue > 1.0f;
    r = bytes ? red / 255.0f : red;
    g = bytes ? green / 255.0f : green;
    b = bytes ? blue / 255.0f : blue;
    a = alpha > 1.0f ? alpha / 255.0f : alpha;
  }

  // From the types my_lib already has. They are taken exactly as they are (0..1), nothing is guessed.
  constexpr Color(const Vec3 &c) : r{ c.x }, g{ c.y }, b{ c.z }, a{ 1.0f } {}
  constexpr Color(const Vec4 &c) : r{ c.x }, g{ c.y }, b{ c.z }, a{ c.w } {}

  Vec4 to_vec4() const { return { r, g, b, a }; }
};


// A color or a list of colors (see COLORS at the top). at(i) starts again from the first one when i is past the end.
class Color_List
{
public:
  Color_List() = default;

  Color_List(std::initializer_list<Color> list) : colors_{ list } {}

  // One color: a Color, a Vec3, a Vec4, colors::red...
  template<typename T>
    requires std::is_convertible_v<const T &, Color>
  Color_List(const T &one) : colors_{ Color{ one } }
  {}

  // A std::vector of any of those.
  template<typename T>
    requires std::is_convertible_v<const T &, Color>
  Color_List(const std::vector<T> &many)
  {
    for (const T &one : many) { colors_.push_back(Color{ one }); }
  }

  Color at(std::size_t i) const
  {
    if (colors_.empty()) { return Color{ 0.8f, 0.8f, 0.8f }; }
    return colors_[i % colors_.size()];
  }

private:
  std::vector<Color> colors_;
};


// ----------------------------------------------------------------------------------------------------------------
// The parameters of every function. Write them with designated initializers, in THIS order (C++ requires the order),
// and leave out what you do not need:  pyramid({ .base = 5, .border_width = 10 })
// ----------------------------------------------------------------------------------------------------------------
class Pyramid_Params
{
public:
  int base = 4;                                      // sides of the base polygon (3 or more)
  Color base_color = Color{ 0.5f, 0.5f, 0.5f };
  Color_List colors = Color{ 0.8f, 0.8f, 0.8f };      // the side faces, one color each
  Color_List border_colors = Color{ 0.0f, 0.0f, 0.0f };
  float border_width = 2.0f;
  float radius = 1.0f;                                // of the circle that passes through the corners of the base
  float height = 1.0f;                                // the shape is centered: the base is at -height/2, the tip at +height/2
};

class Cube_Params
{
public:
  float x_length = 1.0f;
  float y_length = 1.0f;
  float z_length = 1.0f;
  Color_List colors = Color{ 0.8f, 0.8f, 0.8f };      // +X, -X, +Y, -Y, +Z, -Z
  Color_List border_colors = Color{ 0.0f, 0.0f, 0.0f };
  float border_width = 2.0f;
};

class Sphere_Params
{
public:
  float radius = 1.0f;
  int sectors = 24;                                   // cells around (like meridians)
  int stacks = 12;                                    // cells from the top to the bottom (like parallels)
  Color_List colors = Color{ 0.8f, 0.8f, 0.8f };
  Color_List border_colors = Color{ 0.0f, 0.0f, 0.0f };
  float border_width = 1.0f;
};

// The three 2D shapes lie in the plane z = 0, centered at the origin. They have ONE color (there is only one face).
class Triangle_2D_Params
{
public:
  float base = 1.0f;
  float height = 1.0f;
  Color color = Color{ 0.8f, 0.8f, 0.8f };
  Color border_color = Color{ 0.0f, 0.0f, 0.0f };
  float border_width = 2.0f;
};

class Square_2D_Params
{
public:
  float side = 1.0f;
  Color color = Color{ 0.8f, 0.8f, 0.8f };
  Color border_color = Color{ 0.0f, 0.0f, 0.0f };
  float border_width = 2.0f;
};

class Circle_2D_Params
{
public:
  float radius = 0.5f;
  int sides = 48;                                     // a circle is a polygon with many sides
  Color color = Color{ 0.8f, 0.8f, 0.8f };
  Color border_color = Color{ 0.0f, 0.0f, 0.0f };
  float border_width = 2.0f;
};


// ----------------------------------------------------------------------------------------------------------------
// The mesh: what a Shape is made of. Every vertex holds ONE color, so a corner shared by several faces exists once per
// face, and the border has vertices of its own (same places, the border color).
// ----------------------------------------------------------------------------------------------------------------
class Vertex
{
public:
  Vec3 pos;
  Vec4 color;
  Vec2 uv;    // where this corner is in a picture, 0..1 (the texture projects use it; this project's shader ignores it)
  Vec3 normal;// the direction the face looks at, length 1, pointing OUT of the shape (the lighting uses it)
};

// Where the data of one face lives.
class Face_Range
{
public:
  uint32_t first_vertex;// its filled vertices: first_vertex .. first_vertex + vertex_count - 1
  uint32_t vertex_count;
  uint32_t first_index; // its triangle indices inside the triangle list
  uint32_t index_count;
};

class Mesh_Data
{
public:
  std::vector<Vertex> vertices;
  std::vector<uint32_t> triangles;// 3 indices per triangle
  std::vector<uint32_t> lines;    // 2 indices per segment, they point at the border vertices
  std::vector<Face_Range> faces;

  // One flat face. `corners` go counter-clockwise seen from OUTSIDE; a face with more than 3 corners is cut into a fan
  // of triangles (so it must be convex). `uvs` has one entry per corner.
  void add_face(const std::vector<Vec3> &corners, const std::vector<Vec2> &uvs, const Color &fill, const Color &border)
  {
    const uint32_t count = static_cast<uint32_t>(corners.size());
    const uint32_t first = static_cast<uint32_t>(vertices.size());
    faces.push_back({ first, count, static_cast<uint32_t>(triangles.size()), 3 * (count - 2) });

    // The normal of a flat face: the cross product of two of its edges is perpendicular to both, so to the face.
    // Because the corners go counter-clockwise seen from outside, it points OUT of the shape (right-hand rule).
    const Vec3 normal = normalize(cross(corners[1] - corners[0], corners[2] - corners[0]));

    for (uint32_t i = 0; i < count; ++i) { vertices.push_back({ corners[i], fill.to_vec4(), uvs[i], normal }); }
    for (uint32_t i = 1; i + 1 < count; ++i) { triangles.insert(triangles.end(), { first, first + i, first + i + 1 }); }

    const uint32_t first_border = static_cast<uint32_t>(vertices.size());
    for (uint32_t i = 0; i < count; ++i) {
      vertices.push_back({ corners[i], border.to_vec4(), Vec2{ 0.0f, 0.0f }, normal });
    }
    for (uint32_t i = 0; i < count; ++i) { lines.insert(lines.end(), { first_border + i, first_border + (i + 1) % count }); }
  }
};


// ----------------------------------------------------------------------------------------------------------------
// Shape: the mesh on the GPU, ready to draw. Movable, not copyable (it owns GPU objects).
// ----------------------------------------------------------------------------------------------------------------
class Shape
{
public:
  Shape(const Mesh_Data &mesh, float border_width)
    : vao_{ std::make_unique<Vertex_Array>() },
      vbo_{ std::make_unique<Buffer>() },
      ebo_{ std::make_unique<Index_Buffer<uint32_t>>() },
      vertices_{ mesh.vertices },
      faces_{ mesh.faces },
      triangle_index_count_{ static_cast<GLsizei>(mesh.triangles.size()) },
      line_index_count_{ static_cast<GLsizei>(mesh.lines.size()) },
      border_width_{ border_width }
  {
    // ONE index buffer holds both lists back to back: [ triangles | lines ], each drawn with its own primitive mode.
    std::vector<uint32_t> indices = mesh.triangles;
    indices.insert(indices.end(), mesh.lines.begin(), mesh.lines.end());

    vao_->attach_vertices(*vbo_, vertices_, GL_DYNAMIC_DRAW);// DYNAMIC: set_face_color() rewrites it
    vao_->attribute(0, &Vertex::pos);
    vao_->attribute(1, &Vertex::color);
    vao_->attribute(2, &Vertex::uv);
    vao_->attribute(3, &Vertex::normal);// layout(location = 3) in vertex.glsl
    vao_->attach_indices(*ebo_, indices);

    update_transparency();
  }

  int face_count() const { return static_cast<int>(faces_.size()); }

  // True if some face has an alpha below 1: draw such shapes after the opaque ones (see TRANSPARENCY at the top).
  bool is_transparent() const { return transparent_; }

  // Paint one face (0 .. face_count() - 1, in the order written at the top of this file) with another color.
  void set_face_color(int face, const Color &color)
  {
    const Face_Range &range = faces_[face];
    for (uint32_t i = 0; i < range.vertex_count; ++i) { vertices_[range.first_vertex + i].color = color.to_vec4(); }
    vbo_->upload(vertices_, GL_DYNAMIC_DRAW);
    update_transparency();
  }

  // Everything in one call: sets the matrices and draws the faces and then the border.
  //   u_mvp    projection * view * model: where each corner lands on the screen (as in the template)
  //   u_model  model alone: where each corner and normal are in the WORLD, which is where the light is
  void draw(const Program &program, const Mat4 &view_projection, const Mat4 &model) const
  {
    program.set_uniform("u_mvp", view_projection * model);
    program.set_uniform("u_model", model);
    draw_fill();
    draw_border();
  }

  // The pieces of draw(), for when something has to happen in between (for example binding a texture per face).
  void draw_fill() const { draw_triangles(0, triangle_index_count_); }
  void draw_face(int face) const { draw_triangles(faces_[face].first_index, faces_[face].index_count); }

  void draw_border() const
  {
    glLineWidth(border_width_);
    vao_->draw_elements(GL_Draw::LINES, line_index_count_, triangle_index_count_);
  }

private:
  void draw_triangles(GLintptr first_index, GLsizei count) const
  {
    // The border lies EXACTLY on the faces: without this the lines and the faces fight for the same depth (z-fighting).
    // Polygon offset pushes only the filled faces slightly back, so the lines win (see Project_10_pyramid).
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.0f, 1.0f);
    // A see-through face must not hide what is behind it: it is drawn without writing depth.
    if (transparent_) { glDepthMask(GL_FALSE); }
    vao_->draw_elements(GL_Draw::TRIANGLES, count, first_index);
    if (transparent_) { glDepthMask(GL_TRUE); }
    glDisable(GL_POLYGON_OFFSET_FILL);
  }

  void update_transparency()
  {
    transparent_ = false;
    for (const Face_Range &range : faces_) {
      if (vertices_[range.first_vertex].color.w < 1.0f) { transparent_ = true; }
    }
  }

  // Pointers so that a Shape can be returned from a function and moved (a Buffer itself cannot be moved).
  std::unique_ptr<Vertex_Array> vao_;
  std::unique_ptr<Buffer> vbo_;
  std::unique_ptr<Index_Buffer<uint32_t>> ebo_;
  std::vector<Vertex> vertices_;// a copy on the CPU, to be able to recolor
  std::vector<Face_Range> faces_;
  GLsizei triangle_index_count_;
  GLsizei line_index_count_;
  float border_width_;
  bool transparent_{ false };
};


// ----------------------------------------------------------------------------------------------------------------
// The shapes
// ----------------------------------------------------------------------------------------------------------------

// A pyramid whose base is a regular polygon with `base` sides. Face 0 is the base, faces 1.. are the sides.
inline Shape pyramid(const Pyramid_Params &p)
{
  const int sides = std::max(p.base, 3);
  const float y_base = -p.height * 0.5f;
  const Vec3 tip{ 0.0f, p.height * 0.5f, 0.0f };

  // The corners of the base, counter-clockwise seen from above (+Y looking down).
  std::vector<Vec3> ring;
  for (int k = 0; k < sides; ++k) {
    const float angle = 2.0f * std::numbers::pi_v<float> * static_cast<float>(k) / static_cast<float>(sides);
    ring.push_back({ p.radius * std::cos(angle), y_base, -p.radius * std::sin(angle) });
  }

  Mesh_Data mesh;

  // The base looks DOWN, so seen from outside (from below) the corners run the other way round: reverse the ring.
  std::vector<Vec3> base_corners(ring.rbegin(), ring.rend());
  std::vector<Vec2> base_uvs;
  for (const Vec3 &corner : base_corners) {
    base_uvs.push_back({ 0.5f + 0.5f * corner.x / p.radius, 0.5f - 0.5f * corner.z / p.radius });
  }
  mesh.add_face(base_corners, base_uvs, p.base_color, p.border_colors.at(0));

  // One triangle per side: two corners of the base and the tip, counter-clockwise seen from outside.
  const std::vector<Vec2> side_uvs = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 0.5f, 1.0f } };
  for (int k = 0; k < sides; ++k) {
    mesh.add_face({ ring[k], ring[(k + 1) % sides], tip }, side_uvs, p.colors.at(k), p.border_colors.at(k + 1));
  }

  return Shape{ mesh, p.border_width };
}


// A box centered at the origin. Faces in the order +X, -X, +Y, -Y, +Z, -Z.
inline Shape cube(const Cube_Params &p)
{
  // The 4 corners of each face in units of "half a length", counter-clockwise seen from outside.
  static const Vec3 corners[6][4] = {
    { {  1, -1, -1 }, {  1,  1, -1 }, {  1,  1,  1 }, {  1, -1,  1 } },// +X
    { { -1, -1,  1 }, { -1,  1,  1 }, { -1,  1, -1 }, { -1, -1, -1 } },// -X
    { { -1,  1,  1 }, {  1,  1,  1 }, {  1,  1, -1 }, { -1,  1, -1 } },// +Y
    { { -1, -1, -1 }, {  1, -1, -1 }, {  1, -1,  1 }, { -1, -1,  1 } },// -Y
    { { -1, -1,  1 }, {  1, -1,  1 }, {  1,  1,  1 }, { -1,  1,  1 } },// +Z
    { {  1, -1, -1 }, { -1, -1, -1 }, { -1,  1, -1 }, {  1,  1, -1 } },// -Z
  };
  // How a picture sits on each face when you look at the face from outside: which way is its right and which its up.
  // (right x up points out of the face, towards you). On the top face the picture's up is the back, like a cube net.
  static const Vec3 right[6] = { { 0, 0, -1 }, { 0, 0, 1 }, { 1, 0, 0 }, { 1, 0, 0 }, { 1, 0, 0 }, { -1, 0, 0 } };
  static const Vec3 up[6] = { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 0, -1 }, { 0, 0, 1 }, { 0, 1, 0 }, { 0, 1, 0 } };

  const Vec3 half{ p.x_length * 0.5f, p.y_length * 0.5f, p.z_length * 0.5f };

  Mesh_Data mesh;
  for (int f = 0; f < 6; ++f) {
    std::vector<Vec3> face_corners;
    std::vector<Vec2> uvs;
    for (const Vec3 &corner : corners[f]) {
      face_corners.push_back(corner * half);
      uvs.push_back({ (dot(corner, right[f]) + 1.0f) * 0.5f, (dot(corner, up[f]) + 1.0f) * 0.5f });
    }
    mesh.add_face(face_corners, uvs, p.colors.at(f), p.border_colors.at(f));
  }
  return Shape{ mesh, p.border_width };
}


// A sphere centered at the origin, made of a grid of `sectors` x `stacks` cells (the two caps are triangles).
inline Shape sphere(const Sphere_Params &p)
{
  const int sectors = std::max(p.sectors, 3);
  const int stacks = std::max(p.stacks, 2);
  const float pi = std::numbers::pi_v<float>;

  // The point of row i (0 = north pole, stacks = south pole) and column j, plus its place in a picture.
  auto point = [&](int i, int j) {
    const float latitude = pi * 0.5f - pi * static_cast<float>(i) / static_cast<float>(stacks);
    const float longitude = 2.0f * pi * static_cast<float>(j) / static_cast<float>(sectors);
    return Vec3{ p.radius * std::cos(latitude) * std::cos(longitude),
                 p.radius * std::sin(latitude),
                 -p.radius * std::cos(latitude) * std::sin(longitude) };
  };
  auto uv = [&](int i, int j) {
    return Vec2{ static_cast<float>(j) / static_cast<float>(sectors), 1.0f - static_cast<float>(i) / static_cast<float>(stacks) };
  };

  Mesh_Data mesh;
  std::size_t face = 0;
  for (int i = 0; i < stacks; ++i) {
    for (int j = 0; j < sectors; ++j) {
      // Seen from outside: A top-left, B bottom-left, C bottom-right, D top-right (counter-clockwise).
      const Vec3 a = point(i, j), b = point(i + 1, j), c = point(i + 1, j + 1), d = point(i, j + 1);
      if (i == 0) {// the north cap: A and D are the same point
        mesh.add_face({ a, b, c }, { uv(i, j), uv(i + 1, j), uv(i + 1, j + 1) }, p.colors.at(face), p.border_colors.at(face));
      } else if (i == stacks - 1) {// the south cap: B and C are the same point
        mesh.add_face({ a, b, d }, { uv(i, j), uv(i + 1, j), uv(i, j + 1) }, p.colors.at(face), p.border_colors.at(face));
      } else {
        mesh.add_face({ a, b, c, d }, { uv(i, j), uv(i + 1, j), uv(i + 1, j + 1), uv(i, j + 1) },
                      p.colors.at(face), p.border_colors.at(face));
      }
      ++face;
    }
  }
  return Shape{ mesh, p.border_width };
}


// ---- 2D: in the plane z = 0, centered at the origin ------------------------------------------------------------

inline Shape triangle_2d(const Triangle_2D_Params &p)
{
  Mesh_Data mesh;
  mesh.add_face({ { -p.base * 0.5f, -p.height * 0.5f, 0.0f }, { p.base * 0.5f, -p.height * 0.5f, 0.0f }, { 0.0f, p.height * 0.5f, 0.0f } },
                { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 0.5f, 1.0f } }, p.color, p.border_color);
  return Shape{ mesh, p.border_width };
}

inline Shape square_2d(const Square_2D_Params &p)
{
  const float h = p.side * 0.5f;
  Mesh_Data mesh;
  mesh.add_face({ { -h, -h, 0.0f }, { h, -h, 0.0f }, { h, h, 0.0f }, { -h, h, 0.0f } },
                { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } }, p.color, p.border_color);
  return Shape{ mesh, p.border_width };
}

inline Shape circle_2d(const Circle_2D_Params &p)
{
  const int sides = std::max(p.sides, 3);
  std::vector<Vec3> corners;
  std::vector<Vec2> uvs;
  for (int k = 0; k < sides; ++k) {
    const float angle = 2.0f * std::numbers::pi_v<float> * static_cast<float>(k) / static_cast<float>(sides);
    corners.push_back({ p.radius * std::cos(angle), p.radius * std::sin(angle), 0.0f });
    uvs.push_back({ 0.5f + 0.5f * std::cos(angle), 0.5f + 0.5f * std::sin(angle) });
  }
  Mesh_Data mesh;
  mesh.add_face(corners, uvs, p.color, p.border_color);
  return Shape{ mesh, p.border_width };
}

#endif// __SIMPLE_SHAPES_HPP__
