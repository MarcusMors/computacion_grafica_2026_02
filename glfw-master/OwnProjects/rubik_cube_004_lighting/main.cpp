// rubik_cube_004_lighting: rubik_cube_template plus LIGHT. The cube is lit by one light (a lamp) and an ambient light,
// with the model of the course: color = ambient + lambert + phong (fragment.glsl, the function ComputeLight).
// What changed from the template, and nothing else:
//   - `lighting` below (my_lib/Lighting.hpp): the ambient light, the light and the shine of the plastic, in one place
//   - display() sends it to the shaders every frame and draws a small sphere where the light is
//   - the keys J L (the light goes around the cube) and I K (up / down): move_light()
//   - simple_shapes.hpp: every vertex has a normal, and Shape::draw() takes the model matrix on its own
//   - vertex.glsl / fragment.glsl: the lighting
// README.md explains the lighting with numbers.
//
// The cube is 3x3x3. Its cubies live in "cube coordinates": each of x, y, z is -1, 0 or 1, and (0, 0, 0) is the center
// of the cube. That never changes. WHERE the cube is in the world is only CUBE_CENTER below (one translation when
// drawing), so every move, layer and number in this file works the same wherever the cube is.
// "Clockwise" and "counter-clockwise" are seen from the positive end of the axis, looking towards the center. That is
// the right-hand rule of Mat4.hpp: counter-clockwise is a POSITIVE angle, clockwise a negative one. It is also how
// R, U and F are seen (from the right, from above, from the front), so for those three faces clockwise = the standard move.
//
// An action is (axis + layer + direction):  xncc = "axis x, negative layer (x = -1), counter-clockwise".
//   n = negative layer (coordinate -1)   m = middle layer (coordinate 0)   p = positive layer (coordinate +1)
//   cc = counter-clockwise               c = clockwise
//   xncc = L    xmcc = M    xpcc = R'        yncc = D    ymcc = E    ypcc = U'        zncc = B    zmcc = S'   zpcc = F'
//   xnc  = L'   xmc  = M'   xpc  = R         ync  = D'   ymc  = E'   ypc  = U         znc  = B'   zmc  = S    zpc  = F

#define GLAD_GL_IMPLEMENTATION
#include "_cpp.hpp"
#include "Buffers.hpp"
#include "Assets.hpp"
#include "Colors.hpp"
#include "Lighting.hpp"
#include "Mat4.hpp"
#include "cube_camera.hpp"
#include "simple_shapes.hpp"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <exception>
#include <iostream>
#include <memory>
#include <optional>
#include <vector>


// ---------------------------------------------------------------------------------------------------------------
// The two things you will most often change.
// ---------------------------------------------------------------------------------------------------------------

// Where the center of the cube is in the world. Any point works: try { 100, 50, 20 } or { -50, 17, 0 }.
constexpr Vec3 CUBE_CENTER{ 0.0f, 0.0f, 0.0f };

// false = the camera always looks at the cube and goes around it (arrows) and closer / away (W S).
// true  = a free fly camera: W A S D, Shift, Ctrl, arrows. It starts aimed at the cube.
constexpr bool FREE_CAMERA = false;

// The light of the scene (my_lib/Lighting.hpp). Change any number and run again:
//   ambient   the light that is everywhere; intensity 0 = the faces the light does not reach are black
//   light     a lamp at `position`. It starts between the camera and the cube, a little up and to the right, so
//             its marker (a small sphere) is in view and the three faces you see get three different amounts of
//             light. J L I K move it while the program runs.
//   material  how the plastic shines: the color and strength of the highlight, and its size (shininess: bigger =
//             smaller and sharper)
Lighting lighting{
  .ambient = { .color = colors::white, .intensity = 0.2f },
  .light = { .position = CUBE_CENTER + Vec3{ 2.5f, 3.5f, 4.0f }, .color = colors::white, .intensity = 1.0f },
  .material = { .specular = colors::white, .specular_intensity = 0.5f, .shininess = 32.0f },
};


// ---------------------------------------------------------------------------------------------------------------
// The six faces. Every array of 6 in this file uses this order: +X, -X, +Y, -Y, +Z, -Z.
// Faces 2k and 2k+1 are the two ends of axis k, so  face / 2  is the axis and  face % 2  tells which end.
// ---------------------------------------------------------------------------------------------------------------
namespace face {
enum { RIGHT, LEFT, UP, DOWN, FRONT, BACK };// R, L, U, D, F, B in the glossary
}

// The direction each face looks at, in world axes.
constexpr int NORMAL[6][3] = {
  {  1,  0,  0 },// RIGHT  +X
  { -1,  0,  0 },// LEFT   -X
  {  0,  1,  0 },// UP     +Y
  {  0, -1,  0 },// DOWN   -Y
  {  0,  0,  1 },// FRONT  +Z (towards the viewer; Camera::front() is the opposite)
  {  0,  0, -1 },// BACK   -Z
};

// The standard color scheme of the glossary: U white, D yellow, F green, B blue, L orange, R red.
constexpr Color FACE_COLOR[6] = {
  colors::red,   // RIGHT
  colors::orange,// LEFT
  colors::white, // UP
  colors::yellow,// DOWN
  colors::green, // FRONT
  colors::blue,  // BACK
};
constexpr Color PLASTIC = colors::dark_grey;  // a cubie face without sticker (it looks inside the cube)
constexpr Color OUTLINE_COLOR = colors::black;// the thin line around every cubie face


// ---------------------------------------------------------------------------------------------------------------
// A move: one quarter turn of one layer.   (A half turn is two moves.)
// ---------------------------------------------------------------------------------------------------------------

// The three layers along an axis are named by the coordinate their cubies have on that axis.
constexpr int NEGATIVE = -1;
constexpr int MIDDLE = 0;
constexpr int POSITIVE = 1;

enum class Direction { COUNTER_CLOCKWISE, CLOCKWISE };// seen from the positive end of the axis (see the top of the file)

class Move
{
public:
  Axis axis = Axis::X;// Axis::X, Axis::Y or Axis::Z (Mat4.hpp). The NEG_* values are not used.
  int layer = MIDDLE; // NEGATIVE, MIDDLE or POSITIVE: which of the 3 layers along that axis turns
  Direction direction = Direction::COUNTER_CLOCKWISE;
};

// The angle of a quarter turn, in radians. Counter-clockwise is positive (right-hand rule, see Mat4.hpp).
float quarter_angle(Direction direction)
{
  return radians(direction == Direction::CLOCKWISE ? -90.0f : 90.0f);
}


Mat4 quarter_turn(Axis axis, Direction direction)
{
  Mat4 turn = mat4_rotate(axis, quarter_angle(direction));
  for (float &entry : turn.m) { entry = std::round(entry); } // cleans up round up errors.
  return turn;
}

class Turn_Animation
{
public:
  bool active = false;
  Move move;
  float progress = 0.0f; // 0 .. 1
  float duration = 0.35f;// seconds

  Mat4 layer_rotation() const
  {
    if (not active) { return Mat4::identity(); }
    return mat4_rotate(move.axis, quarter_angle(move.direction) * progress);
  }
};


// ---------------------------------------------------------------------------------------------------------------
// A cubie is a small box, made with cube() of simple_shapes.hpp: 6 faces with a color each plus a border.
// ---------------------------------------------------------------------------------------------------------------

// Side of a cubie. A bit less than 1 so a thin gap shows between neighbours (the black grid of a real cube).
constexpr float CUBIE_SIZE = 0.95f;

class Cubie
{
public:
  // WHERE the cubie is: each coordinate in {-1, 0, 1}, so the 27 positions of a 3x3x3. They are integers on purpose:
  // a position that was a float could drift after many turns; an int is always exactly right.
  // (Which cubie sits in which position is what the glossary calls the "permutation".)
  int x, y, z;

  // HOW the cubie is turned in place (the glossary's "orientation"). A rotation matrix whose entries are only
  // 0, 1 and -1, built from quarter_turn(), so it is exact too. Starts as "not turned": the identity.
  Mat4 orientation = Mat4::identity();

  // Where the cubie starts, to go back to the solved state.
  const int home_x, home_y, home_z;

  // The color of the sticker on each of the cubie's OWN faces, in the order RIGHT, LEFT, UP, DOWN, FRONT, BACK
  // *of the cubie*, not of the cube. These never change after the cubie is built: when the cube turns, the
  // cubie moves (x, y, z) and turns (orientation), and its stickers go along with it. A face without a sticker is PLASTIC.
  const std::array<Color, 6> stickers;

  Cubie(int x, int y, int z, const std::array<Color, 6> &sticker_colors)
    : x{ x }, y{ y }, z{ z }, home_x{ x }, home_y{ y }, home_z{ z }, stickers{ sticker_colors },
      shape_{ cube({ .x_length = CUBIE_SIZE,
                     .y_length = CUBIE_SIZE,
                     .z_length = CUBIE_SIZE,
                     .colors = std::vector<Color>(sticker_colors.begin(), sticker_colors.end()),
                     .border_colors = OUTLINE_COLOR,
                     .border_width = 3.0f }) }
  {}

  // The coordinate of the cubie along an axis. A layer is "all the cubies with the same coordinate on an axis".
  int coordinate(Axis axis) const { return (axis == Axis::X) ? x : (axis == Axis::Y) ? y : z; }

  bool is_in_layer(const Move &move) const { return coordinate(move.axis) == move.layer; }

  void go_home()
  {
    x = home_x;
    y = home_y;
    z = home_z;
    orientation = Mat4::identity();
  }

  // The color of the sticker that is looking towards `world_face` (face::RIGHT ... face::BACK) right now.
  // This answers "which sticker is which" after any number of turns, with no color ever being copied or moved.
  Color sticker_looking(int world_face) const
  {
    const int *n = NORMAL[world_face];

    // `orientation` carries each of the cubie's own axes into the world: column i is where own axis i points.
    // So  dot(column i, n)  is +1 if own axis i points along n, -1 if it points against n, and 0 if it is
    // perpendicular. Said another way: this writes the world direction n in the cubie's own axes
    // (multiplying by the inverse of a rotation, which is its transpose).
    for (int own_axis = 0; own_axis < 3; ++own_axis) {
      const int along = static_cast<int>(std::lround(orientation(0, own_axis) * static_cast<float>(n[0])
                                                     + orientation(1, own_axis) * static_cast<float>(n[1])
                                                     + orientation(2, own_axis) * static_cast<float>(n[2])));
      // Own faces 2k and 2k+1 are the two ends of own axis k (the face order at the top of the file).
      if (along == 1) { return stickers[2 * own_axis]; }
      if (along == -1) { return stickers[2 * own_axis + 1]; }
    }
    return PLASTIC;// not reached: the direction n always lies along exactly one of the cubie's own axes
  }

  // The matrix that takes the corners of this cubie (in its own coordinates, around its own center) to the world.
  // `cube_to_world` puts the whole cube where it is in the world (a translation by CUBE_CENTER).
  // `layer_rotation` is the temporary turn of the layer while it is animated (the identity when nothing turns).
  // Read the model matrix right to left, as GLSL does:
  //   1. orientation        turn the cubie in place        (about its own center)
  //   2. mat4_translate     carry it to its place in the cube
  //   3. layer_rotation     swing it with its layer         (about the center of the cube, which is (0, 0, 0) here)
  //   4. cube_to_world      carry the whole cube to its place in the world
  // The order of 3 and 4 is what lets the cube be anywhere: the layer turns about the center of the cube FIRST, and
  // only then does the cube travel. With the two swapped, the layer would swing around the origin of the world.
  Mat4 model(const Mat4 &cube_to_world, const Mat4 &layer_rotation) const
  {
    const Vec3 place{ static_cast<float>(x), static_cast<float>(y), static_cast<float>(z) };
    return cube_to_world * layer_rotation * mat4_translate(place) * orientation;
  }

  // The model matrix goes on its own (not only inside projection * view * model): the lighting needs to know where
  // each face is, and which way it looks, in the world.
  void draw(const Program &program, const Mat4 &view_projection, const Mat4 &cube_to_world, const Mat4 &layer_rotation) const
  {
    shape_.draw(program, view_projection, model(cube_to_world, layer_rotation));
  }

private:
  // Each cubie owns its own GPU objects because its 6 colors are different from every other cubie's.
  // RAII: they are released when the cubie is destroyed.
  Shape shape_;
};


// ---------------------------------------------------------------------------------------------------------------
// The cube: 26 cubies (the 27th position, the invisible core, has no cubie). This is the "state" of the glossary.
// ---------------------------------------------------------------------------------------------------------------
class Cube
{
public:
  explicit Cube(Vec3 center) : center_{ center }
  {
    cubies_.reserve(26);
    for (int x = -1; x <= 1; ++x) {
      for (int y = -1; y <= 1; ++y) {
        for (int z = -1; z <= 1; ++z) {
          if (x == 0 && y == 0 && z == 0) { continue; }// the core

          // A face gets a sticker only if it looks OUT of the big cube, i.e. the cubie is at the edge of that axis.
          // Faces that look inside have no sticker: PLASTIC (they are only seen while a layer turns).
          const std::array<Color, 6> stickers = {
            (x == 1) ? FACE_COLOR[face::RIGHT] : PLASTIC,
            (x == -1) ? FACE_COLOR[face::LEFT] : PLASTIC,
            (y == 1) ? FACE_COLOR[face::UP] : PLASTIC,
            (y == -1) ? FACE_COLOR[face::DOWN] : PLASTIC,
            (z == 1) ? FACE_COLOR[face::FRONT] : PLASTIC,
            (z == -1) ? FACE_COLOR[face::BACK] : PLASTIC,
          };
          cubies_.push_back(std::make_unique<Cubie>(x, y, z, stickers));
        }
      }
    }
  }

  // While a move is animated, the 9 cubies of its layer get the rotation of the animation.
  void draw(const Program &program, const Mat4 &view_projection, const Turn_Animation &animation) const
  {
    const Mat4 cube_to_world = mat4_translate(center_);
    const Mat4 layer_rotation = animation.layer_rotation();
    for (const auto &cubie : cubies_) {
      const bool swings = animation.active && cubie->is_in_layer(animation.move);
      cubie->draw(program, view_projection, cube_to_world, swings ? layer_rotation : Mat4::identity());
    }
  }

  // The animation of a move has just finished: make that quarter turn permanent in the data.
  void apply(const Move &move)
  {
    const Mat4 turn = quarter_turn(move.axis, move.direction);// exact: only 0, 1, -1
    for (const auto &cubie : cubies_) {
      if (not cubie->is_in_layer(move)) { continue; }// only the 9 cubies of the layer move

      // 1) WHERE: the position goes through the same matrix as the drawing does. The numbers are exact, so
      //    the result is exact too and we get the integers back by rounding (nothing is lost).
      const Vec3 moved = transform_point(turn, Vec3{ static_cast<float>(cubie->x),
                                                     static_cast<float>(cubie->y),
                                                     static_cast<float>(cubie->z) });
      cubie->x = static_cast<int>(std::lround(moved.x));
      cubie->y = static_cast<int>(std::lround(moved.y));
      cubie->z = static_cast<int>(std::lround(moved.z));

      // 2) HOW: the cubie itself is turned by the same rotation. `turn` goes on the LEFT because it happens
      //    after (and in world axes, not in the cubie's own axes).
      cubie->orientation = turn * cubie->orientation;
    }
  }

  // Back to the solved state, without rebuilding the GPU objects.
  void reset()
  {
    for (const auto &cubie : cubies_) { cubie->go_home(); }
  }

  // The cubie that sits at (x, y, z) now. Always found for the 26 positions around the core: a move only
  // permutes the cubies among the positions.
  const Cubie *cubie_at(int x, int y, int z) const
  {
    for (const auto &cubie : cubies_) {
      if (cubie->x == x && cubie->y == y && cubie->z == z) { return cubie.get(); }
    }
    return nullptr;
  }

private:
  Vec3 center_;// where the cube is in the world
  // Pointers because Cubie owns GPU objects and is not copyable; unique_ptr deletes them for us.
  std::vector<std::unique_ptr<Cubie>> cubies_;
};


// ---------------------------------------------------------------------------------------------------------------
// The state of the program. Objects are created with new/delete (not globals) because their RAII constructors
// call glGen*, which requires an active OpenGL context.
// ---------------------------------------------------------------------------------------------------------------
Program *program_ptr;// draws faces and borders (vertex color, with alpha, lit by `lighting`)
Cube *cube_ptr;
Cube_Camera *camera_ptr;
Shape *light_marker_ptr;// a small sphere drawn where the light is, so you can see where the light comes from

Turn_Animation animation;
std::deque<Move> pending_moves; // moves waiting for their turn, oldest first
std::optional<Axis> locked_axis;// set by the keys x, y, z
bool reset_requested = false;   // set by the key callback, consumed by update()


void init()
{
  program_ptr = new Program{};
  // The shaders are the files vertex.glsl and fragment.glsl: they are read when the program starts (see Assets.hpp).
  program_ptr->attach({ .vertex = load_shader("vertex.glsl"), .fragment = load_shader("fragment.glsl") });

  cube_ptr = new Cube{ CUBE_CENTER };

  // The camera starts 8.5 units from the center of the cube, aimed at it (the offset is (4.2, 4.1, 6.2)).
  camera_ptr = new Cube_Camera{ FREE_CAMERA, CUBE_CENTER, CUBE_CENTER + Vec3{ 4.2f, 4.1f, 6.2f } };

  // The light's marker: a small sphere in the light's color (its border too, so no black grid is drawn on it).
  light_marker_ptr = new Shape{ sphere({ .radius = 0.08f,
                                         .sectors = 16,
                                         .stacks = 8,
                                         .colors = lighting.light.color,
                                         .border_colors = lighting.light.color }) };

  // depth test, otherwise cubies drawn later simply paint over nearer ones.
  glEnable(GL_DEPTH_TEST);

  // Colors with alpha < 1 are see-through: the new color is mixed with what is already on the screen.
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

// J L: the light goes around the cube (it turns about the vertical line through the center of the cube).
// I K: the light goes up / down.  Held keys, checked every frame like the camera keys.
void move_light(GLFWwindow *window, float dt)
{
  Vec3 &position = lighting.light.position;
  const float turn = radians(60.0f) * dt;// 60 degrees per second
  const float climb = 3.0f * dt;         // 3 units per second

  // Turning about the center of the CUBE: take the light to "cube coordinates", turn it, and bring it back.
  if (glfwGetKey(window, GLFW_KEY_J) == GLFW_PRESS) {
    position = CUBE_CENTER + transform_point(mat4_rotate_y(-turn), position - CUBE_CENTER);
  }
  if (glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS) {
    position = CUBE_CENTER + transform_point(mat4_rotate_y(turn), position - CUBE_CENTER);
  }
  if (glfwGetKey(window, GLFW_KEY_I) == GLFW_PRESS) { position.y += climb; }
  if (glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS) { position.y -= climb; }
}

// handles requests of keys, starts next move, advances a running one and makes it permanent when it ends.
void update(float dt)
{
  if (reset_requested) {  // Space / 0: cancel all and reset.
    reset_requested = false;
    pending_moves.clear();
    animation.active = false;
    animation.progress = 0.0f;
    cube_ptr->reset();
  }

  // Nothing is turning and a move is waiting: start it.
  if (not animation.active && not pending_moves.empty()) {
    animation.active = true;
    animation.move = pending_moves.front();
    animation.progress = 0.0f;
    pending_moves.pop_front();
  }

  if (animation.active) {
    animation.progress += dt / animation.duration;
    if (animation.progress >= 1.0f) {
      cube_ptr->apply(animation.move);
      animation.active = false;
      animation.progress = 0.0f;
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

  // The light, every frame: the camera and the light may have moved (the highlight depends on both).
  lighting.send_to(*program_ptr, camera_ptr->position);

  program_ptr->set_uniform("u_unlit", false);
  cube_ptr->draw(*program_ptr, view_projection, animation);

  // Where the light is: drawn with its plain color, not lit (nothing lights the light).
  program_ptr->set_uniform("u_unlit", true);
  light_marker_ptr->draw(*program_ptr, view_projection, mat4_translate(lighting.light.position));

  glfwSwapBuffers(window);// present the rendered frame
}

void key_callback(GLFWwindow *window, int key, int, int action, int)
{
  if (action != GLFW_PRESS) { return; }// ignore releases and key-repeat

  const Axis axis = locked_axis.value_or(Axis::X);// only the numpad keys use it, and they check locked_axis below
  Move move;

  switch (key) {
    case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window, GLFW_TRUE); return;

    // Lock an axis.
    case GLFW_KEY_X: locked_axis = Axis::X; return;
    case GLFW_KEY_Y: locked_axis = Axis::Y; return;
    case GLFW_KEY_Z: locked_axis = Axis::Z; return;

    case GLFW_KEY_SPACE:
    case GLFW_KEY_0: reset_requested = true; return;

    // The six numpad keys of the table. The row 1 2 3 turns counter-clockwise, the row 7 8 9 clockwise.
    // The columns 1 7, 2 8 and 3 9 are the negative, the middle and the positive layer.
    case GLFW_KEY_KP_1: move = { axis, NEGATIVE, Direction::COUNTER_CLOCKWISE }; break;// xncc yncc zncc
    case GLFW_KEY_KP_2: move = { axis, MIDDLE, Direction::COUNTER_CLOCKWISE }; break;  // xmcc ymcc zmcc
    case GLFW_KEY_KP_3: move = { axis, POSITIVE, Direction::COUNTER_CLOCKWISE }; break;// xpcc ypcc zpcc
    case GLFW_KEY_KP_7: move = { axis, NEGATIVE, Direction::CLOCKWISE }; break;        // xnc  ync  znc
    case GLFW_KEY_KP_8: move = { axis, MIDDLE, Direction::CLOCKWISE }; break;          // xmc  ymc  zmc
    case GLFW_KEY_KP_9: move = { axis, POSITIVE, Direction::CLOCKWISE }; break;        // xpc  ypc  zpc
    default: return;
  }

  if (not locked_axis) {
    std::cout << "Press x, y or z first to lock an axis." << std::endl;
    return;
  }
  pending_moves.push_back(move);
}


int main()
{
  if (glfwInit() == 0) {
    std::cerr << "Failed to initialize GLFW" << std::endl;
    return -1;
  }

  // OpenGL 3.3 core: it is what the glad of the LabCompiler of the course has (my_lib's request_opengl_version() asks 4.3),
  // and nothing here needs more.
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
  glfwWindowHint(GLFW_SAMPLES, 4);// 4x multisampling: smooth edges

  // The title never changes: it is the list of keys.
  GLFWwindow *window = glfwCreateWindow(
    { .width = 900,
      .height = 900,
      .title = "numpad 1 2 3 = counter-clockwise, 7 8 9 = clockwise (negative, middle, positive layer) Space = reset" });
  if (window == nullptr) {
    std::cerr << "Failed to create window" << std::endl;
    glfwTerminate();
    return -1;
  }

  glfwMakeContextCurrent(window);

  // load OpenGL function pointers (glad2)
  if (gladLoadGL(glfwGetProcAddress) == 0) { return -1; }

  glfwSetKeyCallback(window, key_callback);
  try {
    init();
  } catch (const std::exception &error) {// a file that is not found (shader, picture): say which one
    std::cerr << "Error: " << error.what() << std::endl;
    glfwTerminate();
    return -1;
  }

  glfwSwapInterval(1);// enable vsync
  std::cout << "x y z: lock an axis    numpad 1 2 3: counter-clockwise (negative, middle, positive layer)\n"
            << "                       numpad 7 8 9: clockwise         (negative, middle, positive layer)\n"
            << "Space or 0: reset   Esc: quit\n"
            << "J L: the light goes around the cube   I K: the light goes up / down\n"
            << (FREE_CAMERA ? "Free camera: W A S D Shift Ctrl move, arrows turn the head"
                            : "Camera on the cube: arrows go around it, W S closer / away")
            << std::endl;

  double previous_time = glfwGetTime();

  while (not glfwWindowShouldClose(window)) {
    const double current_time = glfwGetTime();
    float dt = static_cast<float>(current_time - previous_time);
    previous_time = current_time;
    if (dt > 0.05f) { dt = 0.05f; }// after a long pause (window dragged...) do not skip the animation

    camera_ptr->update(window, dt);
    move_light(window, dt);
    update(dt);
    display(window);

    glfwPollEvents();// key_callback() is invoked from HERE
  }

  // Clean up: GPU objects first, while the context still exists.
  delete light_marker_ptr;
  delete camera_ptr;
  delete cube_ptr;
  delete program_ptr;
  glfwDestroyWindow(window);
  glfwTerminate();

  return 0;
}
