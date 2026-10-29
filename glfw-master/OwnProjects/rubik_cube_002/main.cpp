// rubik_cube_002 - a 3x3x3 Rubik's cube whose RIGHT layer turns when you press R.
//
// Keys:  R = turn the right layer (animated)   arrow keys = orbit the camera   Esc = quit
//
// This is the group's week-1 code (original/week1_mainCuboRubikWeek1.cpp, which adds the layer turn to
// original/week0_cubo_avance_1.cpp) rebuilt on top of my_lib, using only what Project_10_pyramid uses:
//   Vertex_Array / Buffer / Index_Buffer   (Buffers.hpp)  VAO, VBO, EBO instead of raw glGen*/glBind*
//   Program + set_uniform()                (_cpp.hpp)     shaders from .glsl files, uniforms by name
//   Mat4, mat4_translate(), mat4_look_at() (Mat4.hpp)     instead of the hand-made Matriz4 class
//
// Name map from the handout (so the old code can be read side by side):
//   Matriz4 -> Mat4         Cubito -> Cubie        Cubo -> Cube        Camara -> Orbit_Camera
//   rotacion -> orientation rotacionCapa -> layer_rotation             aplicarGiroR -> apply_right_layer_turn
//   (lx, ly, lz) -> (x, y, z)                      AnimacionCapa -> Layer_Turn_Animation
#define GLAD_GL_IMPLEMENTATION
#include "_cpp.hpp"
#include "Buffers.hpp"
#include "Mat4.hpp"
#include <GLFW/glfw3.h>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>


// ---------------------------------------------------------------------------------------------------------------
// Colors. U white, D yellow, F green, B blue, L orange, R red (docs/rubik/GLOSSARY.md).
// ---------------------------------------------------------------------------------------------------------------
constexpr Vec3 WHITE { 0.95f, 0.95f, 0.95f };
constexpr Vec3 YELLOW{ 0.95f, 0.85f, 0.10f };
constexpr Vec3 GREEN { 0.10f, 0.65f, 0.20f };
constexpr Vec3 BLUE  { 0.10f, 0.30f, 0.85f };
constexpr Vec3 RED   { 0.85f, 0.10f, 0.10f };
constexpr Vec3 ORANGE{ 0.95f, 0.50f, 0.10f };
constexpr Vec3 BLACK { 0.05f, 0.05f, 0.05f };// the plastic: faces that look inside the cube, and the outline

// Outline color of every cubie. The week-0 comment said "borders in black" but the code drew them in the face color,
// so they were invisible; this constant makes them real. Change it here (r, g, b in 0..1).
constexpr Vec3 OUTLINE_COLOR = BLACK;


// ---------------------------------------------------------------------------------------------------------------
// Math that my_lib does not have (yet). Kept here on purpose: new things in my_lib start as a question.
// ---------------------------------------------------------------------------------------------------------------

// A quarter turn about the X axis made of exact numbers: the matrix only holds 0, 1 and -1.
// mat4_rotate() would hold cos(90 degrees) = -0.0000000437 instead of 0, and that error would grow with
// every turn we stack on a cubie. direction = +1 is +90 degrees, -1 is -90 degrees (right-hand rule).
//     y' = y cos - z sin = -direction * z        z' = y sin + z cos = direction * y
Mat4 quarter_turn_x(int direction)
{
  Mat4 r = Mat4::identity();
  r(1, 1) = 0.0f;
  r(1, 2) = static_cast<float>(-direction);
  r(2, 1) = static_cast<float>(direction);
  r(2, 2) = 0.0f;
  return r;
}

// Starts slowly, ends slowly. 0 -> 0, 1 -> 1, and flat at both ends.
float smoothstep(float t)
{
  if (t < 0.0f) { t = 0.0f; }
  if (t > 1.0f) { t = 1.0f; }
  return t * t * (3.0f - 2.0f * t);
}


// ---------------------------------------------------------------------------------------------------------------
// The camera. my_lib's Camera flies through a scene (WASD + look around). A Rubik's cube is looked at from the
// outside, so this camera ORBITS the origin: two angles and a distance. It offers the same two methods as Camera
// (view() and projection(aspect)), so the drawing code would not notice a swap.
// ---------------------------------------------------------------------------------------------------------------
class Orbit_Camera
{
public:
  float yaw_deg{ 34.4f };  // around the vertical axis (0.6 rad in the handout)
  float pitch_deg{ 28.6f };// above the horizon         (0.5 rad in the handout)
  float distance{ 8.5f };

  float fov_y_deg{ 45.0f };
  float near_plane{ 0.1f };
  float far_plane{ 100.0f };

  float turn_speed_deg{ 100.0f };// degrees per second while an arrow key is held

  // The eye sits on a sphere of radius `distance` around the origin.
  Vec3 position() const
  {
    const float yaw = radians(yaw_deg);
    const float pitch = radians(pitch_deg);
    return { distance * std::cos(pitch) * std::sin(yaw),
             distance * std::sin(pitch),
             distance * std::cos(pitch) * std::cos(yaw) };
  }

  // world -> camera space. Always looks at the center of the cube.
  Mat4 view() const { return mat4_look_at(position(), Vec3{ 0.0f, 0.0f, 0.0f }, Vec3{ 0.0f, 1.0f, 0.0f }); }

  // camera -> clip space. `aspect` = framebuffer width / height.
  Mat4 projection(float aspect) const { return mat4_perspective(radians(fov_y_deg), aspect, near_plane, far_plane); }

  // Arrow keys orbit. Call once per frame with the frame time.
  void process_keyboard(GLFWwindow *window, float dt)
  {
    const float turn = turn_speed_deg * dt;
    if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) { yaw_deg += turn; }
    if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) { yaw_deg -= turn; }
    if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) { pitch_deg += turn; }
    if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) { pitch_deg -= turn; }

    // Do not let the camera flip over the top of the cube (same guard as Camera).
    if (pitch_deg > MAX_PITCH_DEG) { pitch_deg = MAX_PITCH_DEG; }
    if (pitch_deg < -MAX_PITCH_DEG) { pitch_deg = -MAX_PITCH_DEG; }
  }
};


// ---------------------------------------------------------------------------------------------------------------
// One small cube of the puzzle (a "cubie").
//
// The mesh: every face has its own color and a vertex holds ONE color, so a cubie is 6 faces x 4 corners = 24
// vertices (a corner shared by 3 faces exists 3 times, once per color). Like the pyramid, ONE index buffer holds
// two lists back to back and each list is drawn with its own primitive mode:
//   [ 36 triangle indices (6 faces x 2 triangles x 3) | 48 line indices (6 faces x 4 edges x 2) ]
//   draw_elements(TRIANGLES, 36, 0)     the filled faces
//   draw_elements(LINES,     48, 36)    the outline
// ---------------------------------------------------------------------------------------------------------------
struct Vertex { Vec3 pos; Vec3 color; };

constexpr GLsizei TRIANGLE_INDEX_COUNT = 36;
constexpr GLsizei EDGE_INDEX_COUNT = 48;

// Side of a cubie. A bit less than 1 so a thin gap shows between neighbours (the black grid of a real cube).
constexpr float CUBIE_SIZE = 0.95f;

// The 4 corners of each face, in units of "half a cubie", counter-clockwise seen from outside.
// Face order everywhere in this file: +X, -X, +Y, -Y, +Z, -Z  (R, L, U, D, F, B).
constexpr Vec3 FACE_CORNERS[6][4] = {
  { {  1, -1, -1 }, {  1,  1, -1 }, {  1,  1,  1 }, {  1, -1,  1 } },// +X
  { { -1, -1,  1 }, { -1,  1,  1 }, { -1,  1, -1 }, { -1, -1, -1 } },// -X
  { { -1,  1,  1 }, {  1,  1,  1 }, {  1,  1, -1 }, { -1,  1, -1 } },// +Y
  { { -1, -1, -1 }, {  1, -1, -1 }, {  1, -1,  1 }, { -1, -1,  1 } },// -Y
  { { -1, -1,  1 }, {  1, -1,  1 }, {  1,  1,  1 }, { -1,  1,  1 } },// +Z
  { {  1, -1, -1 }, { -1, -1, -1 }, { -1,  1, -1 }, {  1,  1, -1 } },// -Z
};

class Cubie
{
public:
  // WHERE the cubie is: each coordinate in {-1, 0, 1}, so the 27 positions of a 3x3x3. They are integers on purpose:
  // a position that was a float could drift after many turns; an int is always exactly right.
  int x, y, z;

  // HOW the cubie is turned in place (its stickers point somewhere). A rotation matrix whose entries are only
  // 0, 1 and -1, built from quarter_turn_x(), so it is exact too. Starts as "not turned".
  Mat4 orientation = Mat4::identity();

  Cubie(int x, int y, int z, const std::array<Vec3, 6> &face_colors)
    : x{ x }, y{ y }, z{ z }
  {
    const float half = CUBIE_SIZE * 0.5f;

    std::vector<Vertex> vertices;
    for (int face = 0; face < 6; ++face) {
      for (const Vec3 &corner : FACE_CORNERS[face]) { vertices.push_back({ corner * half, face_colors[face] }); }
    }

    std::vector<uint32_t> indices;
    // The triangles: face number f owns vertices 4f .. 4f+3, called a, b, c, d here.
    // The quad is cut along a-c into the triangles (a, b, c) and (a, c, d).
    for (uint32_t face = 0; face < 6; ++face) {
      const uint32_t a = 4 * face;
      indices.insert(indices.end(), { a, a + 1, a + 2,  a, a + 2, a + 3 });
    }
    // The outline: the 4 sides of every face, as pairs (a,b) (b,c) (c,d) (d,a).
    for (uint32_t face = 0; face < 6; ++face) {
      const uint32_t a = 4 * face;
      indices.insert(indices.end(), { a, a + 1,  a + 1, a + 2,  a + 2, a + 3,  a + 3, a });
    }

    vao_.attach_vertices(vbo_, vertices);
    // attribute LOCATIONs connect to layout(location = N) in vertex.glsl.
    vao_.attribute(0, &Vertex::pos);
    vao_.attribute(1, &Vertex::color);
    // Upload + record the EBO inside the VAO; the index TYPE is deduced from Index_Buffer<uint32_t>.
    vao_.attach_indices(ebo_, indices);
  }

  // `layer_rotation` is the temporary turn of the layer while it is animated (the identity when nothing turns).
  // Read the model matrix right to left, as GLSL does:
  //   1. orientation        turn the cubie in place        (about its own center)
  //   2. mat4_translate     carry it to its place in the cube
  //   3. layer_rotation     swing it with its layer         (about the center of the whole cube)
  void draw(Program &fill, Program &outline, const Mat4 &view_projection, const Mat4 &layer_rotation) const
  {
    const Vec3 place{ static_cast<float>(x), static_cast<float>(y), static_cast<float>(z) };
    const Mat4 model = layer_rotation * mat4_translate(place) * orientation;
    const Mat4 mvp = view_projection * model;

    // 1) the filled faces
    fill.set_uniform("u_mvp", mvp);
    vao_.draw_elements(GL_Draw::TRIANGLES, TRIANGLE_INDEX_COUNT, 0);

    // 2) the outline: same vertices, same matrix, other program (its u_color is set once, in init()) + LINES.
    outline.set_uniform("u_mvp", mvp);
    vao_.draw_elements(GL_Draw::LINES, EDGE_INDEX_COUNT, TRIANGLE_INDEX_COUNT);
  }

private:
  // Each cubie owns its own GPU objects because its 6 colors are different from every other cubie's.
  // RAII: they are released when the cubie is destroyed.
  Vertex_Array vao_;
  Buffer vbo_;
  Index_Buffer<uint32_t> ebo_;
};


// ---------------------------------------------------------------------------------------------------------------
// The whole puzzle: 26 cubies (the 27th position, the invisible core, has no cubie).
// ---------------------------------------------------------------------------------------------------------------
class Cube
{
public:
  Cube()
  {
    cubies_.reserve(26);
    for (int x = -1; x <= 1; ++x) {
      for (int y = -1; y <= 1; ++y) {
        for (int z = -1; z <= 1; ++z) {
          if (x == 0 && y == 0 && z == 0) { continue; }// the core

          // A face is colored only if it looks OUT of the big cube, i.e. the cubie is at the edge of that axis.
          // Faces that look inside are black (they are never seen on a solved cube).
          const std::array<Vec3, 6> face_colors = {
            (x == 1) ? RED : BLACK,      // +X
            (x == -1) ? ORANGE : BLACK,  // -X
            (y == 1) ? WHITE : BLACK,    // +Y
            (y == -1) ? YELLOW : BLACK,  // -Y
            (z == 1) ? GREEN : BLACK,    // +Z
            (z == -1) ? BLUE : BLACK,    // -Z
          };
          cubies_.push_back(std::make_unique<Cubie>(x, y, z, face_colors));
        }
      }
    }
  }

  // While the right layer is animated (`right_layer_turning`), its 9 cubies (x == 1) get `layer_rotation`.
  void draw(Program &fill, Program &outline, const Mat4 &view_projection, bool right_layer_turning,
            const Mat4 &layer_rotation) const
  {
    for (const auto &cubie : cubies_) {
      const bool in_turning_layer = right_layer_turning && cubie->x == 1;
      cubie->draw(fill, outline, view_projection, in_turning_layer ? layer_rotation : Mat4::identity());
    }
  }

  // The animation of the right layer has just finished: make that quarter turn permanent in the data.
  // R is clockwise seen from +X, which is -90 degrees about the X axis (the right-hand rule turns the other way).
  void apply_right_layer_turn()
  {
    const Mat4 turn = quarter_turn_x(-1);
    for (const auto &cubie : cubies_) {
      if (cubie->x != 1) { continue; }// only the 9 cubies of the right layer move

      // 1) WHERE: the position (y, z) goes to (z, -y). This is `turn` applied to the position, written with
      //    integers so it stays exact. x does not change: the turn is about the X axis.
      const int old_y = cubie->y;
      const int old_z = cubie->z;
      cubie->y = old_z;
      cubie->z = -old_y;

      // 2) HOW: the cubie itself is turned by the same rotation. `turn` goes on the LEFT because it happens
      //    after (and in world axes, not in the cubie's own axes).
      cubie->orientation = turn * cubie->orientation;
    }
  }

private:
  // Pointers because Cubie owns GPU objects and is not copyable/movable; unique_ptr deletes them for us.
  std::vector<std::unique_ptr<Cubie>> cubies_;
};


// ---------------------------------------------------------------------------------------------------------------
// The state of the program. Objects are created with new/delete (not globals) because their RAII constructors
// call glGen*, which requires an active OpenGL context.
// ---------------------------------------------------------------------------------------------------------------
Program *program_ptr;        // draws the faces (vertex color)
Program *program_border_ptr; // draws the outline (one uniform color)
Cube *cube_ptr;
Orbit_Camera *camera_ptr;

// The animated turn of the right layer.
struct Layer_Turn_Animation
{
  bool active = false;
  float progress = 0.0f; // 0 .. 1
  float duration = 0.35f;// seconds
};

Layer_Turn_Animation right_turn;
bool right_turn_requested = false;// set by the key callback, consumed by update_right_turn()


void init()
{
  program_ptr = new Program{};
  program_ptr->attach({
    .vertex ={
#embed "vertex.glsl"
   }, .fragment = {
#embed "fragment.glsl"
  } });

  // Same vertex shader; only the fragment shader differs: it ignores the vertex color and paints u_color.
  program_border_ptr = new Program{};
  program_border_ptr->attach({
    .vertex ={
#embed "vertex.glsl"
   }, .fragment = {
#embed "fragment_border.glsl"
  } });
  // A uniform keeps its value inside the program until it is changed, so the outline color is set once.
  program_border_ptr->set_uniform("u_color", OUTLINE_COLOR);

  cube_ptr = new Cube{};
  camera_ptr = new Orbit_Camera{};

  // depth test, otherwise cubies drawn later simply paint over nearer ones.
  glEnable(GL_DEPTH_TEST);

  // The outline lies EXACTLY on the faces, so lines and faces would fight for the same depth (z-fighting).
  // Polygon offset pushes only the FILLED faces slightly back, so the lines win (see Project_10_pyramid).
  glEnable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(1.0f, 1.0f);

  glLineWidth(3.0f);
}

// Called once per frame: starts a requested turn, advances a running one, and commits it when it ends.
void update_right_turn(float dt)
{
  if (right_turn_requested && not right_turn.active) {
    right_turn.active = true;
    right_turn.progress = 0.0f;
    right_turn_requested = false;
  }

  if (right_turn.active) {
    right_turn.progress += dt / right_turn.duration;
    if (right_turn.progress >= 1.0f) {
      right_turn.progress = 0.0f;
      right_turn.active = false;
      // The drawing is exact at the end of the animation (-90 degrees), so changing the data now, in the same
      // frame, makes no visible jump.
      cube_ptr->apply_right_layer_turn();
    }
  }
}

void display(GLFWwindow *window)
{
  // Keep the viewport and the aspect ratio correct even after a resize.
  int width{}, height{};
  glfwGetFramebufferSize(window, &width, &height);
  glViewport(0, 0, width, height);
  const float aspect = (height > 0) ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;

  glClearColor(0.12f, 0.12f, 0.14f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  const Mat4 view_projection = camera_ptr->projection(aspect) * camera_ptr->view();

  // While the layer turns, the cubies of that layer are drawn rotated by 0 .. -90 degrees about X.
  Mat4 layer_rotation = Mat4::identity();
  if (right_turn.active) {
    const float angle = radians(-90.0f) * smoothstep(right_turn.progress);
    layer_rotation = mat4_rotate_x(angle);
  }

  cube_ptr->draw(*program_ptr, *program_border_ptr, view_projection, right_turn.active, layer_rotation);

  glfwSwapBuffers(window);// present the rendered frame
}

void key_callback(GLFWwindow *window, int key, int, int action, int)
{
  if (action != GLFW_PRESS) { return; }// ignore releases and key-repeat

  if (key == GLFW_KEY_ESCAPE) { glfwSetWindowShouldClose(window, GLFW_TRUE); }
  if (key == GLFW_KEY_R) { right_turn_requested = true; }
}


int main()
{
  if (glfwInit() == 0) {
    std::cerr << "Failed to initialize GLFW" << std::endl;
    return -1;
  }

  request_opengl_version();// 4.3 core profile

  GLFWwindow *window =
    glfwCreateWindow({ .width = 900, .height = 900, .title = "Rubik's cube - R: turn the right layer" });
  if (window == nullptr) {
    std::cerr << "Failed to create window" << std::endl;
    glfwTerminate();
    return -1;
  }

  glfwMakeContextCurrent(window);

  // load OpenGL function pointers (glad2)
  if (gladLoadGL(glfwGetProcAddress) == 0) { return -1; }

  glfwSetKeyCallback(window, key_callback);
  init();

  glfwSwapInterval(1);// enable vsync
  std::cout << "R: turn the right layer   arrows: orbit the camera   Esc: quit" << std::endl;

  double previous_time = glfwGetTime();

  while (not glfwWindowShouldClose(window)) {
    const double current_time = glfwGetTime();
    float dt = static_cast<float>(current_time - previous_time);
    previous_time = current_time;
    if (dt > 0.05f) { dt = 0.05f; }// after a long pause (window dragged...) do not skip the animation

    camera_ptr->process_keyboard(window, dt);
    update_right_turn(dt);
    display(window);

    glfwPollEvents();// key_callback() is invoked from HERE
  }

  // Clean up: GPU objects first, while the context still exists.
  delete camera_ptr;
  delete cube_ptr;
  delete program_border_ptr;
  delete program_ptr;
  glfwDestroyWindow(window);
  glfwTerminate();

  return 0;
}
