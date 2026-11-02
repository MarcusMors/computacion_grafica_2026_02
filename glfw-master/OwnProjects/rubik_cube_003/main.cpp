// rubik_cube_003 - a 3x3x3 Rubik's cube whose 9 layers turn from the keyboard, built on my_lib.
//
// This is the group's week-1 code (rubik_cube_003_raw_messa/main.cpp: Spanish names, its own math and camera) rebuilt
// on my_lib exactly as far as Project_10_pyramid goes, using the words of docs/rubik/GLOSSARY.md:
//   Vertex_Array / Buffer / Index_Buffer   (Buffers.hpp)  VAO, VBO, EBO instead of raw glGen*/glBind*
//   Program + set_uniform()                (_cpp.hpp)     shaders from .glsl files, uniforms by name
//   Mat4, mat4_rotate(), mat4_translate()  (Mat4.hpp)     instead of the hand-made Matriz4 class
//   Camera                                 (Camera.hpp)   instead of the orbiting Camara
//   colors::name                           (Colors.hpp)
// The cube is 3x3x3 and its center is the origin (0, 0, 0). That is assumed everywhere, on purpose: no size, no offset.
//
// KEYS
//   x  y  z            lock an axis. It stays locked until you press another one.
//   numpad 1 2 3       turn a layer of the locked axis COUNTER-CLOCKWISE: negative layer, middle layer, positive layer
//   numpad 7 8 9       turn a layer of the locked axis CLOCKWISE:         negative layer, middle layer, positive layer
//   Enter              solve the cube (ckociemba)           Space or 0   back to the solved state
//   W A S D  Shift  Ctrl  arrows      fly the camera (my_lib's Camera)       Esc   quit
//
// "Clockwise" and "counter-clockwise" are seen from the positive end of the axis, looking towards the center. That is
// the right-hand rule of Mat4.hpp: counter-clockwise is a POSITIVE angle, clockwise a negative one. It is also how
// R, U and F are seen (from the right, from above, from the front), so for those three faces clockwise = the standard move.
//
// An action is named axis + layer + direction:  xncc = "axis x, negative layer (x = -1), counter-clockwise".
//   n = negative layer (coordinate -1)   m = middle layer (coordinate 0)   p = positive layer (coordinate +1)
//   cc = counter-clockwise               c = clockwise
// The same actions in the standard notation of the glossary (needed only to talk to the solver and to compare with
// other cubes). The group's table has no z rows; they follow the pattern of x and y.
//
//   xncc = L    xmcc = M    xpcc = R'        yncc = D    ymcc = E    ypcc = U'        zncc = B    zmcc = S'   zpcc = F'
//   xnc  = L'   xmc  = M'   xpc  = R         ync  = D'   ymc  = E'   ypc  = U         znc  = B'   zmc  = S    zpc  = F
#define GLAD_GL_IMPLEMENTATION
#include "_cpp.hpp"
#include "Buffers.hpp"
#include "Camera.hpp"
#include "Colors.hpp"
#include "Mat4.hpp"
#include <GLFW/glfw3.h>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

// The solver is optional. We do not #include its "search.h" because MinGW has another, POSIX <search.h> that does
// not declare solution(). CMake defines RUBIK_WITH_SOLVER=1 when glfw-master/deps/ckociemba exists (see CMakeLists.txt).
#ifndef RUBIK_WITH_SOLVER
#define RUBIK_WITH_SOLVER 0
#endif

#if RUBIK_WITH_SOLVER
extern "C" {
// Same signature as ckociemba/include/search.h.
char *solution(char *facelets, int maxDepth, long timeOut, int useSeparator, const char *cache_dir);
}
#endif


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
constexpr Vec3 FACE_COLOR[6] = {
  colors::red,   // RIGHT
  colors::orange,// LEFT
  colors::white, // UP
  colors::yellow,// DOWN
  colors::green, // FRONT
  colors::blue,  // BACK
};
constexpr Vec3 PLASTIC = colors::dark_grey;  // a cubie face without sticker (it looks inside the cube)
constexpr Vec3 OUTLINE_COLOR = colors::black;// the thin line around every cubie face


// ---------------------------------------------------------------------------------------------------------------
// A move: one quarter turn of one layer.   (A half turn is two moves.)
// ---------------------------------------------------------------------------------------------------------------

// The three layers along an axis are named by the coordinate their cubies have on that axis.
constexpr int NEGATIVE = -1;
constexpr int MIDDLE = 0;
constexpr int POSITIVE = 1;

enum class Direction { COUNTER_CLOCKWISE, CLOCKWISE };// seen from the positive end of the axis (see the top of the file)

struct Move
{
  Axis axis = Axis::X;// Axis::X, Axis::Y or Axis::Z (Mat4.hpp). The NEG_* values are not used.
  int layer = MIDDLE; // NEGATIVE, MIDDLE or POSITIVE: which of the 3 layers along that axis turns
  Direction direction = Direction::COUNTER_CLOCKWISE;
};

Move inverse(Move move)
{
  move.direction = (move.direction == Direction::CLOCKWISE) ? Direction::COUNTER_CLOCKWISE : Direction::CLOCKWISE;
  return move;
}

char axis_letter(Axis axis) { return (axis == Axis::X) ? 'x' : (axis == Axis::Y) ? 'y' : 'z'; }

// The name of the action in the key table: "xncc", "ymc", "zpcc"...
std::string action_name(const Move &move)
{
  std::string name;
  name += axis_letter(move.axis);
  name += (move.layer == NEGATIVE) ? 'n' : (move.layer == MIDDLE) ? 'm' : 'p';
  name += (move.direction == Direction::CLOCKWISE) ? "c" : "cc";
  return name;
}

// The angle of a quarter turn, in radians. Counter-clockwise is positive (right-hand rule, see Mat4.hpp).
float quarter_angle(Direction direction)
{
  return radians(direction == Direction::CLOCKWISE ? -90.0f : 90.0f);
}

// A quarter turn about an axis through the center of the cube, as a matrix made of exact numbers: it only holds
// 0, 1 and -1. mat4_rotate() alone would hold cos(90 degrees) = -0.0000000437 instead of 0, and that error would
// grow with every turn we stack on a cubie. Rounding every entry removes it, because the exact value is an integer.
Mat4 quarter_turn(Axis axis, Direction direction)
{
  Mat4 turn = mat4_rotate(axis, quarter_angle(direction));
  for (float &entry : turn.m) { entry = std::round(entry); }
  return turn;
}

// The turn animation of ONE move: 0 to 90 degrees over `duration` seconds, at constant speed.
struct Turn_Animation
{
  bool active = false;
  Move move;
  float progress = 0.0f; // 0 .. 1
  float duration = 0.35f;// seconds

  // The rotation that the 9 cubies of the moving layer get while the animation runs (the identity otherwise).
  Mat4 layer_rotation() const
  {
    if (not active) { return Mat4::identity(); }
    return mat4_rotate(move.axis, quarter_angle(move.direction) * progress);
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

// The 4 corners of each face, in units of "half a cubie", counter-clockwise seen from outside. Face order as above.
constexpr Vec3 FACE_CORNERS[6][4] = {
  { {  1, -1, -1 }, {  1,  1, -1 }, {  1,  1,  1 }, {  1, -1,  1 } },// RIGHT  +X
  { { -1, -1,  1 }, { -1,  1,  1 }, { -1,  1, -1 }, { -1, -1, -1 } },// LEFT   -X
  { { -1,  1,  1 }, {  1,  1,  1 }, {  1,  1, -1 }, { -1,  1, -1 } },// UP     +Y
  { { -1, -1, -1 }, {  1, -1, -1 }, {  1, -1,  1 }, { -1, -1,  1 } },// DOWN   -Y
  { { -1, -1,  1 }, {  1, -1,  1 }, {  1,  1,  1 }, { -1,  1,  1 } },// FRONT  +Z
  { {  1, -1, -1 }, { -1, -1, -1 }, { -1,  1, -1 }, {  1,  1, -1 } },// BACK   -Z
};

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
  const std::array<Vec3, 6> stickers;

  Cubie(int x, int y, int z, const std::array<Vec3, 6> &sticker_colors)
    : x{ x }, y{ y }, z{ z }, home_x{ x }, home_y{ y }, home_z{ z }, stickers{ sticker_colors }
  {
    const float half = CUBIE_SIZE * 0.5f;

    std::vector<Vertex> vertices;
    for (int f = 0; f < 6; ++f) {
      for (const Vec3 &corner : FACE_CORNERS[f]) { vertices.push_back({ corner * half, sticker_colors[f] }); }
    }

    std::vector<uint32_t> indices;
    // The triangles: face number f owns vertices 4f .. 4f+3, called a, b, c, d here.
    // The quad is cut along a-c into the triangles (a, b, c) and (a, c, d).
    for (uint32_t f = 0; f < 6; ++f) {
      const uint32_t a = 4 * f;
      indices.insert(indices.end(), { a, a + 1, a + 2,  a, a + 2, a + 3 });
    }
    // The outline: the 4 sides of every face, as pairs (a,b) (b,c) (c,d) (d,a).
    for (uint32_t f = 0; f < 6; ++f) {
      const uint32_t a = 4 * f;
      indices.insert(indices.end(), { a, a + 1,  a + 1, a + 2,  a + 2, a + 3,  a + 3, a });
    }

    vao_.attach_vertices(vbo_, vertices);
    // attribute LOCATIONs connect to layout(location = N) in vertex.glsl.
    vao_.attribute(0, &Vertex::pos);
    vao_.attribute(1, &Vertex::color);
    // Upload + record the EBO inside the VAO; the index TYPE is deduced from Index_Buffer<uint32_t>.
    vao_.attach_indices(ebo_, indices);
  }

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
  Vec3 sticker_looking(int world_face) const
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

  // `layer_rotation` is the temporary turn of the layer while it is animated (the identity when nothing turns).
  // Read the model matrix right to left, as GLSL does:
  //   1. orientation        turn the cubie in place        (about its own center)
  //   2. mat4_translate     carry it to its place in the cube
  //   3. layer_rotation     swing it with its layer         (about the center of the whole cube, the origin)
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
// The cube: 26 cubies (the 27th position, the invisible core, has no cubie). This is the "state" of the glossary.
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

          // A face gets a sticker only if it looks OUT of the big cube, i.e. the cubie is at the edge of that axis.
          // Faces that look inside have no sticker: PLASTIC (they are only seen while a layer turns).
          const std::array<Vec3, 6> stickers = {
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
  void draw(Program &fill, Program &outline, const Mat4 &view_projection, const Turn_Animation &animation) const
  {
    const Mat4 layer_rotation = animation.layer_rotation();
    for (const auto &cubie : cubies_) {
      const bool swings = animation.active && cubie->is_in_layer(animation.move);
      cubie->draw(fill, outline, view_projection, swings ? layer_rotation : Mat4::identity());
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

  // The 54 stickers as text, in the order ckociemba wants:  U1..U9 R1..R9 F1..F9 D1..D9 L1..L9 B1..B9.
  // The letter of a sticker is the face whose CENTER has the same color. Middle-layer moves carry the centers
  // around, so naming the colors by the current centers makes the solver always see centers U, R, F, D, L, B.
  std::string to_facelets() const
  {
    constexpr int ORDER[6] = { face::UP, face::RIGHT, face::FRONT, face::DOWN, face::LEFT, face::BACK };
    constexpr char LETTER[6] = { 'U', 'R', 'F', 'D', 'L', 'B' };

    Vec3 center_color[6];
    for (int i = 0; i < 6; ++i) {
      const int *n = NORMAL[ORDER[i]];// the center of a face is the cubie at position n itself
      center_color[i] = cubie_at(n[0], n[1], n[2])->sticker_looking(ORDER[i]);
    }

    std::string facelets;
    facelets.reserve(54);
    for (int i = 0; i < 6; ++i) {
      for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
          const auto [x, y, z] = facelet_position(ORDER[i], row, col);
          const Vec3 color = cubie_at(x, y, z)->sticker_looking(ORDER[i]);

          char letter = '?';
          for (int j = 0; j < 6; ++j) {
            if (color == center_color[j]) { letter = LETTER[j]; }
          }
          facelets.push_back(letter);
        }
      }
    }
    return facelets;
  }

  // The glossary's "solved state": every face shows one color (whichever face holds which color).
  bool is_solved() const
  {
    const std::string facelets = to_facelets();
    for (int block = 0; block < 6; ++block) {
      for (int i = 1; i < 9; ++i) {
        if (facelets[9 * block + i] != facelets[9 * block]) { return false; }
      }
    }
    return true;
  }

private:
  // The position (x, y, z) of the cubie that carries sticker number (row, col) of a face, seen from outside with
  // the same orientation as the picture in ckociemba's documentation (row 0 is the top row of the face's picture;
  // for UP the picture has BACK at its top; for DOWN it has FRONT at its top).
  static std::array<int, 3> facelet_position(int world_face, int row, int col)
  {
    switch (world_face) {
      case face::UP: return { -1 + col, 1, -1 + row };
      case face::RIGHT: return { 1, 1 - row, 1 - col };
      case face::FRONT: return { -1 + col, 1 - row, 1 };
      case face::DOWN: return { -1 + col, -1, 1 - row };
      case face::LEFT: return { -1, 1 - row, -1 + col };
      default: return { 1 - col, 1 - row, -1 };// BACK
    }
  }

  // Pointers because Cubie owns GPU objects and is not copyable/movable; unique_ptr deletes them for us.
  std::vector<std::unique_ptr<Cubie>> cubies_;
};


// ---------------------------------------------------------------------------------------------------------------
// The solver, and the standard notation it speaks.
// ---------------------------------------------------------------------------------------------------------------

// A face letter of the standard notation -> its move (a clockwise quarter turn as seen from outside that face).
// The faces R, U, F are seen from the positive end of their axis, so for them clockwise is clockwise. The faces
// L, D, B are seen from the NEGATIVE end, which reverses it: clockwise from there is counter-clockwise from the positive end.
std::optional<Move> move_of_face_letter(char letter)
{
  switch (letter) {
    case 'R': return Move{ Axis::X, POSITIVE, Direction::CLOCKWISE };
    case 'L': return Move{ Axis::X, NEGATIVE, Direction::COUNTER_CLOCKWISE };
    case 'U': return Move{ Axis::Y, POSITIVE, Direction::CLOCKWISE };
    case 'D': return Move{ Axis::Y, NEGATIVE, Direction::COUNTER_CLOCKWISE };
    case 'F': return Move{ Axis::Z, POSITIVE, Direction::CLOCKWISE };
    case 'B': return Move{ Axis::Z, NEGATIVE, Direction::COUNTER_CLOCKWISE };
    default: return std::nullopt;
  }
}

// "R U2 F'" -> R, U, U, then F the other way round. The solver never writes M, E or S.
std::deque<Move> parse_sequence(const char *text)
{
  std::deque<Move> moves;
  std::istringstream in{ text ? text : "" };
  std::string token;
  while (in >> token) {
    const std::optional<Move> move = move_of_face_letter(token[0]);
    if (not move) { continue; }// anything that is not a face letter

    const char amount = (token.size() > 1) ? token[1] : ' ';
    if (amount == '\'') {
      moves.push_back(inverse(*move));
    } else {
      moves.push_back(*move);
      if (amount == '2') { moves.push_back(*move); }
    }
  }
  return moves;
}

// The seam between our cube and ckociemba: our state -> 54 letters -> the solver -> text -> moves.
std::deque<Move> solve(const Cube &cube)
{
  if (cube.is_solved()) {
    std::cout << "The cube is already solved." << std::endl;
    return {};
  }

#if RUBIK_WITH_SOLVER
  std::string facelets = cube.to_facelets();
  char *solution_text = solution(facelets.data(), 24, 1000, 0, "ckociemba_cache");
  if (solution_text == nullptr) {
    std::cout << "The solver found no solution (is the state a legal one?)." << std::endl;
    return {};
  }

  std::deque<Move> moves = parse_sequence(solution_text);
  std::free(solution_text);
  return moves;
#else
  std::cout << "Solver not available: glfw-master/deps/ckociemba is missing." << std::endl;
  return {};
#endif
}


// ---------------------------------------------------------------------------------------------------------------
// The state of the program. Objects are created with new/delete (not globals) because their RAII constructors
// call glGen*, which requires an active OpenGL context.
// ---------------------------------------------------------------------------------------------------------------
Program *program_ptr;        // draws the faces (vertex color)
Program *program_border_ptr; // draws the outline (one uniform color)
Cube *cube_ptr;
Camera *camera_ptr;

Turn_Animation animation;
std::deque<Move> pending_moves; // moves waiting for their turn, oldest first
std::optional<Axis> locked_axis;// set by the keys x, y, z
std::string last_action;        // name of the action that was animated last, for the window title
bool reset_requested = false;   // set by the key callback, consumed by update()
bool solve_requested = false;
bool title_changed = true;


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

  // my_lib's Camera, placed 8.5 units from the center and aimed at it. It is a fly camera: it looks along
  // yaw/pitch and does not orbit, so these three numbers are the direction from the camera to the origin,
  // (-4.2, -4.1, -6.2) normalized. Move it with W A S D Shift Ctrl and the arrow keys.
  camera_ptr = new Camera{};
  camera_ptr->position = { 4.2f, 4.1f, 6.2f };
  camera_ptr->yaw_deg = -124.3f;
  camera_ptr->pitch_deg = -28.7f;

  // depth test, otherwise cubies drawn later simply paint over nearer ones.
  glEnable(GL_DEPTH_TEST);

  // The outline lies EXACTLY on the faces, so lines and faces would fight for the same depth (z-fighting).
  // Polygon offset pushes only the FILLED faces slightly back, so the lines win (see Project_10_pyramid).
  glEnable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(1.0f, 1.0f);

  glLineWidth(3.0f);
}

// Called once per frame: handles the requests of the keys, starts the next move, advances a running one and
// makes it permanent when it ends.
void update(float dt)
{
  // Space / 0: cancel everything and go back to the solved state.
  if (reset_requested) {
    reset_requested = false;
    solve_requested = false;
    pending_moves.clear();
    animation.active = false;
    animation.progress = 0.0f;
    cube_ptr->reset();
  }

  // Enter: solve the cube as it is now. Waits until the cube is still, because the solver reads the data, and
  // the data only changes when an animation ends.
  if (solve_requested && not animation.active && pending_moves.empty()) {
    solve_requested = false;
    std::cout << "Solving (the first time it builds its tables, a second or so)..." << std::endl;
    const std::deque<Move> solution_moves = solve(*cube_ptr);
    if (not solution_moves.empty()) {
      std::cout << "Solution: " << solution_moves.size() << " quarter turns." << std::endl;
      pending_moves.insert(pending_moves.end(), solution_moves.begin(), solution_moves.end());
    }
  }

  // Nothing is turning and a move is waiting: start it.
  if (not animation.active && not pending_moves.empty()) {
    animation.active = true;
    animation.move = pending_moves.front();
    animation.progress = 0.0f;
    pending_moves.pop_front();
    last_action = action_name(animation.move);
    title_changed = true;
  }

  if (animation.active) {
    animation.progress += dt / animation.duration;
    if (animation.progress >= 1.0f) {
      // The drawing is exact at the end of the animation (a full quarter turn), so changing the data now, in
      // the same frame, makes no visible jump.
      cube_ptr->apply(animation.move);
      animation.active = false;
      animation.progress = 0.0f;
    }
  }
}

void update_title(GLFWwindow *window)
{
  std::string title = "Rubik's cube - locked axis: ";
  title += locked_axis ? std::string(1, axis_letter(*locked_axis)) : "none (press x, y or z)";
  title += " - last action: " + (last_action.empty() ? std::string("-") : last_action);
  title += "    numpad 1 2 3 = counter-clockwise, 7 8 9 = clockwise (negative, middle, positive layer)";
  title += "    Enter = solve, Space = reset";
  glfwSetWindowTitle(window, title.c_str());
  title_changed = false;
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
  cube_ptr->draw(*program_ptr, *program_border_ptr, view_projection, animation);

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
    case GLFW_KEY_X: locked_axis = Axis::X; title_changed = true; return;
    case GLFW_KEY_Y: locked_axis = Axis::Y; title_changed = true; return;
    case GLFW_KEY_Z: locked_axis = Axis::Z; title_changed = true; return;

    case GLFW_KEY_SPACE:
    case GLFW_KEY_0: reset_requested = true; return;

    case GLFW_KEY_ENTER:
    case GLFW_KEY_KP_ENTER: solve_requested = true; return;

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

  request_opengl_version();       // 4.3 core profile
  glfwWindowHint(GLFW_SAMPLES, 4);// 4x multisampling: smooth edges, as in the handout

  GLFWwindow *window = glfwCreateWindow({ .width = 900, .height = 900, .title = "Rubik's cube" });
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
  std::cout << "x y z: lock an axis    numpad 1 2 3: counter-clockwise (negative, middle, positive layer)\n"
            << "                       numpad 7 8 9: clockwise         (negative, middle, positive layer)\n"
            << "Enter: solve   Space or 0: reset   W A S D Shift Ctrl arrows: move the camera   Esc: quit" << std::endl;

  double previous_time = glfwGetTime();

  while (not glfwWindowShouldClose(window)) {
    const double current_time = glfwGetTime();
    float dt = static_cast<float>(current_time - previous_time);
    previous_time = current_time;
    if (dt > 0.05f) { dt = 0.05f; }// after a long pause (window dragged...) do not skip the animation

    camera_ptr->process_keyboard(window, dt);
    update(dt);
    if (title_changed) { update_title(window); }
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
