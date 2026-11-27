#ifndef __BASIC_SHAPES_HPP__
#define __BASIC_SHAPES_HPP__

// ============================================================================
// Basic_Shapes.hpp — shapes ready to be lit: a cube, a pyramid, a sphere, a cylinder, three 2D shapes, a model read
// from an .obj file (the teapot), and any mesh of your own. ONE class, Shape, draws all of them, the same way.
// (It is simple_shapes.hpp of rubik_cube_004_lighting, unified with the meshes of moises_splitting_the_ocean.)
//
//     Shape box  = cube({ .x_length = 2, .colors = { colors::red, colors::blue } });   // in init(): needs the GL context
//     Shape ball = sphere({ .radius = 1, .colors = colors::gold, .smooth = true });
//     ball.material = { .specular_intensity = 1.0f, .shininess = 100.0f, .metal = true };  // how it shines
//     ball.receives = Receives::only(SUN);                                                // which lights reach it
//     ball.draw(program, projection * view, model);                                       // every frame
//
// Material and Receives are in Lighting.hpp; the programs to draw with (flat, Gouraud, Phong) in Shading.hpp.
// A Shape owns GPU objects: create it in init() (the OpenGL context must exist) and destroy it before
// glfwDestroyWindow. It can be moved (returned from a function, put in a std::vector), not copied.
//
// TWO KINDS OF MESH, ONE CLASS (Mesh_Data). Both end in the same three arrays, so one Shape draws both, in one scene:
//   FACE mesh       add_face(). Every flat face gets its OWN copies of its corners, all with the face's normal and the
//                   face's color, plus a border (lines). A corner of a cube exists 3 times, once per face, because a
//                   vertex holds ONE normal and ONE color. The cube, the pyramid, the stickers of the Rubik's cube.
//   TRIANGLE mesh   add_vertex() + add_triangle(). The corners are SHARED by the triangles around them, and each one
//                   has the normal of the curved surface at that point, so the light changes smoothly across it.
//                   No border. The sea of Moises, a model from an .obj file.
//   (A smooth sphere or cylinder is a face mesh whose corners got the curved normal instead of the face's one.)
//
// COLORS
//   A color is a Color: r, g, b, a. It can be written in any of these ways:
//     colors::red                       a my_lib color (Colors.hpp), alpha = 1
//     Vec3{ 1, 0, 0 }  or  Vec4{ 1, 0, 0, 0.5f }   any Vec3 / Vec4 of my_lib, taken exactly as it is (0..1)
//     { 0.2f, 0.4f, 1.0f }              r, g, b in 0..1, alpha 1
//     { 255, 255, 255, 0.5f }           r, g, b in 0..255 (if ANY of them is bigger than 1 they are all 0..255)
//   The ALPHA is 0 .. 1: 0 = invisible, 1 = opaque. (An alpha bigger than 1 is taken as 0..255 too.)
//   Where a shape takes "colors" you may give ONE color or a list ({ red, blue }, a std::vector...). The list is used
//   face by face and starts again when it runs out: { red, blue } paints the faces red, blue, red, blue...
//
// FACE ORDER (the order of the color lists, and the numbers of set_face_color)
//   pyramid  : the base first, then the sides one by one      (border_colors follows the same order)
//   cube     : +X, -X, +Y, -Y, +Z, -Z  (right, left, up, down, front, back)
//   sphere   : row by row from the top, every cell of the grid is a face
//   cylinder : the top, the bottom, then the sides one by one
//
// TRANSPARENCY: switch blending on once (init()):  glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
//   OpenGL blends in drawing order: draw the opaque shapes first and the see-through ones last, the farthest first.
//
// ADDING A FIGURE: write a function like cylinder() below: make a Mesh_Data, add its faces (or vertices and
// triangles), return Shape{ mesh, border_width }. Nothing else in the library has to change.
// ============================================================================

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <initializer_list>
#include <map>
#include <memory>
#include <numbers>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "_cpp.hpp"    // Program, GL_Draw
#include "Buffers.hpp" // Vec2, Vec3, Vec4, Vertex_Array, Buffer, Index_Buffer
#include "Lighting.hpp"// Material, Receives
#include "Mat4.hpp"    // Mat4, dot(), cross(), normalize()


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
  Vec3 to_vec3() const { return { r, g, b }; }// without the alpha (for a Light's color, a Material's emission...)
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
// The mesh: what a Shape is made of, on the CPU (no OpenGL here, so it can be built before the window exists).
// ----------------------------------------------------------------------------------------------------------------

// One corner. Its four fields are the four inputs of the vertex shaders: layout(location = 0 .. 3).
class Vertex
{
public:
  Vec3 pos;   // location 0: where it is, in the shape's own coordinates
  Vec4 color; // location 1: r, g, b, alpha (the "surface color" of the lighting)
  Vec2 uv;    // location 2: where this corner is in a picture, 0..1 (used only when the shape has a texture)
  Vec3 normal;// location 3: the direction the surface looks at here, length 1, pointing OUT of the shape
};

// Where the data of one face made with add_face() lives (to recolor it, or to draw it alone).
class Face_Range
{
public:
  uint32_t first_vertex;// its filled vertices: first_vertex .. first_vertex + vertex_count - 1
  uint32_t vertex_count;
  uint32_t first_index; // its triangle indices inside `triangles`
  uint32_t index_count;
};

class Mesh_Data
{
public:
  std::vector<Vertex> vertices;
  std::vector<uint32_t> triangles;// 3 indices per triangle
  std::vector<uint32_t> lines;    // 2 indices per segment (the borders)
  std::vector<Face_Range> faces;  // the faces made with add_face()

  // ---- FACE mesh ----------------------------------------------------------------------------------------------
  // One flat face. `corners` go counter-clockwise seen from OUTSIDE; a face with more than 3 corners is cut into a fan
  // of triangles (so it must be convex). `uvs` has one entry per corner (or is empty: all 0).
  // `normals`: empty = every corner gets the normal of the flat face (computed here). Give one per corner to make a
  // curved surface look smooth (the smooth sphere gives the direction from the center to each corner).
  void add_face(const std::vector<Vec3> &corners, const std::vector<Vec2> &uvs, const Color &fill, const Color &border,
                const std::vector<Vec3> &normals = {})
  {
    const uint32_t count = static_cast<uint32_t>(corners.size());
    const uint32_t first = static_cast<uint32_t>(vertices.size());
    faces.push_back({ first, count, static_cast<uint32_t>(triangles.size()), 3 * (count - 2) });

    // The normal of a flat face: the cross product of two of its edges is perpendicular to both, so to the face.
    // Because the corners go counter-clockwise seen from outside, it points OUT of the shape (right-hand rule).
    const Vec3 face_normal = normalize(cross(corners[1] - corners[0], corners[2] - corners[0]));
    auto normal_of = [&](uint32_t i) { return normals.empty() ? face_normal : normals[i]; };
    auto uv_of = [&](uint32_t i) { return uvs.empty() ? Vec2{ 0.0f, 0.0f } : uvs[i]; };

    for (uint32_t i = 0; i < count; ++i) { vertices.push_back({ corners[i], fill.to_vec4(), uv_of(i), normal_of(i) }); }
    for (uint32_t i = 1; i + 1 < count; ++i) { triangles.insert(triangles.end(), { first, first + i, first + i + 1 }); }

    // The border: copies of the corners in the border color (same place, same normal), joined by lines.
    const uint32_t first_border = static_cast<uint32_t>(vertices.size());
    for (uint32_t i = 0; i < count; ++i) { vertices.push_back({ corners[i], border.to_vec4(), uv_of(i), normal_of(i) }); }
    for (uint32_t i = 0; i < count; ++i) { lines.insert(lines.end(), { first_border + i, first_border + (i + 1) % count }); }
  }
  void add_face(const std::vector<Vec3> &corners, const Color &fill, const Color &border)
  {
    add_face(corners, {}, fill, border);
  }

  // ---- TRIANGLE mesh ------------------------------------------------------------------------------------------
  // A corner that several triangles share. Returns its number, to use in add_triangle().
  uint32_t add_vertex(const Vertex &vertex)
  {
    vertices.push_back(vertex);
    return static_cast<uint32_t>(vertices.size() - 1);
  }

  // A triangle between three corners made with add_vertex(), counter-clockwise seen from outside.
  void add_triangle(uint32_t a, uint32_t b, uint32_t c) { triangles.insert(triangles.end(), { a, b, c }); }

  // A segment between two corners (drawn as the border).
  void add_line(uint32_t a, uint32_t b) { lines.insert(lines.end(), { a, b }); }

  // For a triangle mesh whose corners have no normals yet: each corner gets the AVERAGE of the normals of the
  // triangles around it (the lecture: "average face normals for more complex shapes"). The cross product is not
  // normalized before adding, so a big triangle counts more than a small one.
  void compute_smooth_normals()
  {
    for (Vertex &v : vertices) { v.normal = { 0.0f, 0.0f, 0.0f }; }
    for (std::size_t t = 0; t + 2 < triangles.size(); t += 3) {
      Vertex &a = vertices[triangles[t]];
      Vertex &b = vertices[triangles[t + 1]];
      Vertex &c = vertices[triangles[t + 2]];
      const Vec3 face = cross(b.pos - a.pos, c.pos - a.pos);
      a.normal += face;
      b.normal += face;
      c.normal += face;
    }
    for (Vertex &v : vertices) { v.normal = normalize(v.normal); }
  }
};


// ----------------------------------------------------------------------------------------------------------------
// Shape: a mesh on the GPU, ready to draw, plus how it looks under the lights.
// ----------------------------------------------------------------------------------------------------------------
class Shape
{
public:
  // ---- how it looks: change any of these at any time, draw() uses them ----------------------------------------
  Material material;      // how it shines (Lighting.hpp)
  Receives receives;      // which lights reach it, and with which terms (Lighting.hpp)
  bool lit = true;        // false: its plain colors, no light at all (the bulb of a lamp, a halo)
  bool show_border = true;// draw the border lines (only face meshes have them)
  GLuint texture = 0;     // a picture on it (a Texture's id, Texture.hpp), multiplied with its colors. 0 = none

  Shape(const Mesh_Data &mesh, float border_width = 1.0f)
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

    vao_->attach_vertices(*vbo_, vertices_, GL_DYNAMIC_DRAW);// DYNAMIC: set_face_color() and set_vertices() rewrite it
    vao_->attribute(0, &Vertex::pos);                        // layout(location = 0) in the vertex shaders
    vao_->attribute(1, &Vertex::color);
    vao_->attribute(2, &Vertex::uv);
    vao_->attribute(3, &Vertex::normal);
    vao_->attach_indices(*ebo_, indices);

    update_transparency();
  }

  int face_count() const { return static_cast<int>(faces_.size()); }

  // True if some face has an alpha below 1: draw such shapes after the opaque ones (see TRANSPARENCY at the top).
  bool is_transparent() const { return transparent_; }

  // Paint one face (0 .. face_count() - 1, in the FACE ORDER at the top of this file) with another color.
  void set_face_color(int face, const Color &color)
  {
    const Face_Range &range = faces_.at(face);
    for (uint32_t i = 0; i < range.vertex_count; ++i) { vertices_[range.first_vertex + i].color = color.to_vec4(); }
    vbo_->upload(vertices_, GL_DYNAMIC_DRAW);
    update_transparency();
  }

  // For a mesh that moves every frame (the waves of the sea): new corners, the SAME number and in the same order.
  // The triangles do not change: moving a corner does not change which corners are joined.
  void set_vertices(const std::vector<Vertex> &vertices)
  {
    if (vertices.size() != vertices_.size()) {
      throw std::invalid_argument("Shape::set_vertices: " + std::to_string(vertices.size()) + " vertices, the shape has "
                                  + std::to_string(vertices_.size()));
    }
    vertices_ = vertices;
    vbo_->upload(vertices_, GL_DYNAMIC_DRAW);
  }
  const std::vector<Vertex> &vertices() const { return vertices_; }

  // Everything in one call: the matrices, how it looks, the faces and then the border.
  //   u_mvp    projection * view * model: where each corner lands on the screen
  //   u_model  model alone: where each corner and normal are in the WORLD, which is where the lights are
  void draw(const Program &program, const Mat4 &view_projection, const Mat4 &model) const
  {
    program.set_uniform("u_mvp", view_projection * model);
    program.set_uniform("u_model", model);
    send_appearance(program);
    draw_fill();
    if (show_border) { draw_border(); }
  }

  // ---- the pieces of draw(), for when something has to happen in between ------------------------------------
  // Material, Receives, u_unlit and the texture (lighting.glsl and the fragment shaders read them).
  void send_appearance(const Program &program) const
  {
    material.send_to(program);
    receives.send_to(program);
    program.set_uniform("u_unlit", not lit);
    program.set_uniform("u_textured", texture != 0);
    if (texture != 0) {
      glActiveTexture(GL_TEXTURE0);
      glBindTexture(GL_TEXTURE_2D, texture);
      program.set_uniform("u_texture", 0);// the sampler2D reads texture unit 0
    }
  }

  void draw_fill() const { draw_triangles(0, triangle_index_count_); }
  void draw_face(int face) const { draw_triangles(faces_.at(face).first_index, faces_.at(face).index_count); }

  void draw_border() const
  {
    if (line_index_count_ == 0) { return; }
    glLineWidth(border_width_);// core-profile drivers may cap it (macOS gives 1)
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
  std::vector<Vertex> vertices_;// a copy on the CPU, to recolor or move the corners
  std::vector<Face_Range> faces_;
  GLsizei triangle_index_count_;
  GLsizei line_index_count_;
  float border_width_;
  bool transparent_{ false };
};


// ----------------------------------------------------------------------------------------------------------------
// The parameters of every shape. Write them with designated initializers, in THIS order (C++ requires the order),
// and leave out what you do not need:  pyramid({ .base = 5, .border_width = 10 })
// ----------------------------------------------------------------------------------------------------------------
class Pyramid_Params
{
public:
  int base = 4;                                       // sides of the base polygon (3 or more)
  Color base_color = Color{ 0.5f, 0.5f, 0.5f };
  Color_List colors = Color{ 0.8f, 0.8f, 0.8f };      // the side faces, one color each
  Color_List border_colors = Color{ 0.0f, 0.0f, 0.0f };
  float border_width = 2.0f;
  float radius = 1.0f;                                // of the circle that passes through the corners of the base
  float height = 1.0f;                                // centered: the base is at -height/2, the tip at +height/2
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
  bool smooth = false;                                // false: flat cells (you see the facets); true: a round ball
};

class Cylinder_Params
{
public:
  float radius = 0.5f;
  float height = 1.0f;                                // centered: the bottom at -height/2, the top at +height/2
  int sides = 24;                                     // a cylinder is a prism with many sides
  Color cap_color = Color{ 0.5f, 0.5f, 0.5f };        // the top and the bottom
  Color_List colors = Color{ 0.8f, 0.8f, 0.8f };      // the sides, one color each
  Color_List border_colors = Color{ 0.0f, 0.0f, 0.0f };
  float border_width = 1.0f;
  bool smooth = true;                                 // true: a round side; false: you see every side
};

// The three 2D shapes lie in the plane z = 0, centered at the origin, looking at +Z. One color (one face).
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
// The shapes
// ----------------------------------------------------------------------------------------------------------------

// The corners of a regular polygon in the plane y = `y`, counter-clockwise seen from above (+Y looking down).
inline std::vector<Vec3> ring_of_corners(int sides, float radius, float y)
{
  std::vector<Vec3> ring;
  for (int k = 0; k < sides; ++k) {
    const float angle = 2.0f * std::numbers::pi_v<float> * static_cast<float>(k) / static_cast<float>(sides);
    ring.push_back({ radius * std::cos(angle), y, -radius * std::sin(angle) });
  }
  return ring;
}

// A pyramid whose base is a regular polygon with `base` sides. Face 0 is the base, faces 1.. are the sides.
inline Shape pyramid(const Pyramid_Params &p)
{
  const int sides = std::max(p.base, 3);
  const Vec3 tip{ 0.0f, p.height * 0.5f, 0.0f };
  const std::vector<Vec3> ring = ring_of_corners(sides, p.radius, -p.height * 0.5f);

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
// smooth = true: every corner gets the direction from the center to it as its normal (on a sphere that IS the
// normal of the surface), so the light changes smoothly and the facets disappear (with GOURAUD or PHONG shading).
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
  // The normals of a face: none (flat) or one per corner, pointing away from the center.
  auto normals = [&](const std::vector<Vec3> &corners) {
    std::vector<Vec3> result;
    if (p.smooth) {
      for (const Vec3 &corner : corners) { result.push_back(normalize(corner)); }
    }
    return result;
  };

  Mesh_Data mesh;
  std::size_t face = 0;
  for (int i = 0; i < stacks; ++i) {
    for (int j = 0; j < sectors; ++j) {
      // Seen from outside: A top-left, B bottom-left, C bottom-right, D top-right (counter-clockwise).
      const Vec3 a = point(i, j), b = point(i + 1, j), c = point(i + 1, j + 1), d = point(i, j + 1);
      std::vector<Vec3> corners;
      std::vector<Vec2> uvs;
      if (i == 0) {// the north cap: A and D are the same point
        corners = { a, b, c };
        uvs = { uv(i, j), uv(i + 1, j), uv(i + 1, j + 1) };
      } else if (i == stacks - 1) {// the south cap: B and C are the same point
        corners = { a, b, d };
        uvs = { uv(i, j), uv(i + 1, j), uv(i, j + 1) };
      } else {
        corners = { a, b, c, d };
        uvs = { uv(i, j), uv(i + 1, j), uv(i + 1, j + 1), uv(i, j + 1) };
      }
      mesh.add_face(corners, uvs, p.colors.at(face), p.border_colors.at(face), normals(corners));
      ++face;
    }
  }
  return Shape{ mesh, p.border_width };
}


// A cylinder standing on the Y axis, centered at the origin. Face 0 is the top, face 1 the bottom, faces 2.. the sides.
// This is also the example of "adding a figure": a ring of corners at the bottom, the same ring at the top, and faces
// between them.
inline Shape cylinder(const Cylinder_Params &p)
{
  const int sides = std::max(p.sides, 3);
  const std::vector<Vec3> bottom = ring_of_corners(sides, p.radius, -p.height * 0.5f);
  const std::vector<Vec3> top = ring_of_corners(sides, p.radius, p.height * 0.5f);

  auto cap_uvs = [&](const std::vector<Vec3> &ring) {
    std::vector<Vec2> uvs;
    for (const Vec3 &corner : ring) { uvs.push_back({ 0.5f + 0.5f * corner.x / p.radius, 0.5f - 0.5f * corner.z / p.radius }); }
    return uvs;
  };

  Mesh_Data mesh;
  // The top looks up: the ring as it is is counter-clockwise seen from above. The bottom looks down: reversed.
  mesh.add_face(top, cap_uvs(top), p.cap_color, p.border_colors.at(0));
  const std::vector<Vec3> bottom_reversed(bottom.rbegin(), bottom.rend());
  mesh.add_face(bottom_reversed, cap_uvs(bottom_reversed), p.cap_color, p.border_colors.at(1));

  for (int k = 0; k < sides; ++k) {
    const int next = (k + 1) % sides;
    // bottom k, bottom k+1, top k+1, top k: counter-clockwise seen from outside (like the sides of the pyramid).
    const std::vector<Vec3> corners = { bottom[k], bottom[next], top[next], top[k] };
    const float u0 = static_cast<float>(k) / static_cast<float>(sides);
    const float u1 = static_cast<float>(k + 1) / static_cast<float>(sides);
    const std::vector<Vec2> uvs = { { u0, 0.0f }, { u1, 0.0f }, { u1, 1.0f }, { u0, 1.0f } };
    // smooth: the normal of a round side at a corner is the direction from the axis to that corner (y = 0).
    std::vector<Vec3> normals;
    if (p.smooth) {
      for (const Vec3 &corner : corners) { normals.push_back(normalize(Vec3{ corner.x, 0.0f, corner.z })); }
    }
    mesh.add_face(corners, uvs, p.colors.at(k), p.border_colors.at(k + 2), normals);
  }
  return Shape{ mesh, p.border_width };
}


// ---- 2D: in the plane z = 0, centered at the origin, looking at +Z -------------------------------------------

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


// ---- a model from a file ------------------------------------------------------------------------------------

// Reads a Wavefront .obj file (the teapot of hw0, or anything exported by Blender / MeshLab) into a TRIANGLE mesh:
//   v x y z        a corner            vn x y z   a normal          vt u v   a place in a picture
//   f a b c ...    a face: each corner is "v", "v/vt", "v//vn" or "v/vt/vn" (numbers from 1; negative = from the end)
// Faces with more than 3 corners are cut into a fan. Every corner gets `color`. If the file has no normals, they are
// computed with compute_smooth_normals(). Other lines (comments, materials, groups) are skipped.
// `path` is the path of the file: find it with find_asset() (Assets.hpp). Throws if the file cannot be opened.
inline Mesh_Data load_obj(const std::string &path, const Color &color = Color{ 0.8f, 0.8f, 0.8f })
{
  std::ifstream file{ path };
  if (not file) { throw std::runtime_error("load_obj: cannot open \"" + path + "\""); }

  std::vector<Vec3> positions;
  std::vector<Vec3> normals;
  std::vector<Vec2> uvs;
  // The same (v, vt, vn) triple is used by several faces: it becomes ONE shared vertex. This map remembers which.
  std::map<std::array<int, 3>, uint32_t> vertex_of;
  Mesh_Data mesh;

  // "3" -> 3, "-1" -> the last one. Returns a position in the list (from 0), or -1 if there is no number.
  auto list_index = [](const std::string &number, std::size_t list_size) {
    if (number.empty()) { return -1; }
    const int n = std::stoi(number);
    return n > 0 ? n - 1 : static_cast<int>(list_size) + n;
  };

  std::string line;
  while (std::getline(file, line)) {
    std::istringstream words{ line };
    std::string kind;
    words >> kind;

    if (kind == "v") {
      Vec3 p{};
      words >> p.x >> p.y >> p.z;// a color after x y z (MeshLab writes one) is ignored
      positions.push_back(p);
    } else if (kind == "vn") {
      Vec3 n{};
      words >> n.x >> n.y >> n.z;
      normals.push_back(normalize(n));
    } else if (kind == "vt") {
      Vec2 t{};
      words >> t.x >> t.y;
      uvs.push_back(t);
    } else if (kind == "f") {
      std::vector<uint32_t> corners;
      std::string corner;
      while (words >> corner) {
        // Split "v/vt/vn" at the slashes (missing parts stay empty).
        std::string parts[3];
        std::size_t part = 0;
        for (char c : corner) {
          if (c == '/') { ++part; } else if (part < 3) { parts[part] += c; }
        }
        const std::array<int, 3> key = { list_index(parts[0], positions.size()), list_index(parts[1], uvs.size()),
                                         list_index(parts[2], normals.size()) };
        const auto found = vertex_of.find(key);
        if (found != vertex_of.end()) {
          corners.push_back(found->second);
          continue;
        }
        Vertex v{ positions.at(key[0]), color.to_vec4(), Vec2{ 0.0f, 0.0f }, Vec3{ 0.0f, 0.0f, 0.0f } };
        if (key[1] >= 0) { v.uv = uvs.at(key[1]); }
        if (key[2] >= 0) { v.normal = normals.at(key[2]); }
        const uint32_t index = mesh.add_vertex(v);
        vertex_of[key] = index;
        corners.push_back(index);
      }
      for (std::size_t i = 1; i + 1 < corners.size(); ++i) { mesh.add_triangle(corners[0], corners[i], corners[i + 1]); }
    }
  }

  if (normals.empty()) { mesh.compute_smooth_normals(); }
  return mesh;
}

#endif// __BASIC_SHAPES_HPP__
