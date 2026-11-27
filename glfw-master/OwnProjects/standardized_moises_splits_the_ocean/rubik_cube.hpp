#ifndef __RUBIK_CUBE_HPP__
#define __RUBIK_CUBE_HPP__

// ============================================================================
// rubik_cube.hpp — the Rubik's cube of rubik_cube_004_lighting as ONE class, Rubik_Cube, built on the standardized
// library (my_lib/Basic_Shapes.hpp). Any project of that library can have one: copy this file next to its main.cpp.
//
//     Rubik_Cube *rubik_ptr = new Rubik_Cube{ { 3, 1, 0 } };                 // in init(): its center in the world
//     rubik_ptr->push({ Axis::X, POSITIVE, Direction::CLOCKWISE });          // queue a quarter turn (that one is R)
//     rubik_ptr->update(dt);                                                 // every frame: animates the queue
//     rubik_ptr->draw(program, view_projection);                             // every frame, with a lit program
//     rubik_ptr->set_material({ .specular_intensity = 0.8f });               // how its plastic shines (Lighting.hpp)
//
// The cube is 3x3x3. Its cubies live in "cube coordinates": each of x, y, z is -1, 0 or 1, and (0, 0, 0) is the center
// of the cube. That never changes. WHERE the cube is in the world (center) and how big (size: 1 = the cubies are 1
// unit apart, the cube is 3 units wide) is only the matrix to_world(), applied when drawing. So every move, layer and
// number in this file works the same wherever the cube is.
// "Clockwise" and "counter-clockwise" are seen from the positive end of the axis, looking towards the center. That is
// the right-hand rule of Mat4.hpp: counter-clockwise is a POSITIVE angle, clockwise a negative one. It is also how
// R, U and F are seen (from the right, from above, from the front), so for those three faces clockwise = the standard move.
//
// An action is (axis + layer + direction):  xncc = "axis x, negative layer (x = -1), counter-clockwise".
//   n = negative layer (coordinate -1)   m = middle layer (coordinate 0)   p = positive layer (coordinate +1)
//   cc = counter-clockwise               c = clockwise
//   xncc = L    xmcc = M    xpcc = R'        yncc = D    ymcc = E    ypcc = U'        zncc = B    zmcc = S'   zpcc = F'
//   xnc  = L'   xmc  = M'   xpc  = R         ync  = D'   ymc  = E'   ypc  = U         znc  = B'   zmc  = S    zpc  = F
// ============================================================================

#include <array>
#include <cmath>
#include <deque>
#include <memory>
#include <vector>

#include "Basic_Shapes.hpp"// cube(), Shape, Color, Material, Receives
#include "Colors.hpp"
#include "Mat4.hpp"


// ---------------------------------------------------------------------------------------------------------------
// The six faces. Every array of 6 in this file uses this order: +X, -X, +Y, -Y, +Z, -Z.
// Faces 2k and 2k+1 are the two ends of axis k, so  face / 2  is the axis and  face % 2  tells which end.
// ---------------------------------------------------------------------------------------------------------------
namespace face {
enum { RIGHT, LEFT, UP, DOWN, FRONT, BACK };// R, L, U, D, F, B in the glossary
}

// The direction each face looks at, in cube axes.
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
inline float quarter_angle(Direction direction)
{
  return radians(direction == Direction::CLOCKWISE ? -90.0f : 90.0f);
}

inline Mat4 quarter_turn(Axis axis, Direction direction)
{
  Mat4 turn = mat4_rotate(axis, quarter_angle(direction));
  for (float &entry : turn.m) { entry = std::round(entry); }// only 0, 1, -1: no rounding errors pile up
  return turn;
}

class Turn_Animation
{
public:
  bool active = false;
  Move move;
  float progress = 0.0f;// 0 .. 1
  float duration = 0.35f;// seconds

  Mat4 layer_rotation() const
  {
    if (not active) { return Mat4::identity(); }
    return mat4_rotate(move.axis, quarter_angle(move.direction) * progress);
  }
};


// ---------------------------------------------------------------------------------------------------------------
// A cubie is a small box, made with cube() of Basic_Shapes.hpp: 6 faces with a color each plus a border.
// ---------------------------------------------------------------------------------------------------------------

// Side of a cubie. A bit less than 1 so a thin gap shows between neighbours (the black grid of a real cube).
constexpr float CUBIE_SIZE = 0.95f;

class Cubie
{
public:
  // WHERE the cubie is: each coordinate in {-1, 0, 1}, so the 27 positions of a 3x3x3. They are integers on purpose:
  // a position that was a float could drift after many turns; an int is always exactly right.
  int x, y, z;

  // HOW the cubie is turned in place (the glossary's "orientation"). A rotation matrix whose entries are only
  // 0, 1 and -1, built from quarter_turn(), so it is exact too. Starts as "not turned": the identity.
  Mat4 orientation = Mat4::identity();

  // Where the cubie starts, to go back to the solved state.
  const int home_x, home_y, home_z;

  // The color of the sticker on each of the cubie's OWN faces, in the order RIGHT, LEFT, UP, DOWN, FRONT, BACK
  // *of the cubie*. They never change: when the cube turns, the cubie moves and turns, and its stickers go with it.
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

  // The color of the sticker that is looking towards `cube_face` (face::RIGHT ... face::BACK) right now.
  Color sticker_looking(int cube_face) const
  {
    const int *n = NORMAL[cube_face];
    // Column i of `orientation` is where own axis i points. dot(column i, n) is +1 if own axis i points along n,
    // -1 if against n, 0 if perpendicular (it writes n in the cubie's own axes: the inverse of a rotation is its
    // transpose).
    for (int own_axis = 0; own_axis < 3; ++own_axis) {
      const int along = static_cast<int>(std::lround(orientation(0, own_axis) * static_cast<float>(n[0])
                                                     + orientation(1, own_axis) * static_cast<float>(n[1])
                                                     + orientation(2, own_axis) * static_cast<float>(n[2])));
      if (along == 1) { return stickers[2 * own_axis]; }
      if (along == -1) { return stickers[2 * own_axis + 1]; }
    }
    return PLASTIC;// not reached: the direction n always lies along exactly one of the cubie's own axes
  }

  // The matrix that takes the corners of this cubie (in its own coordinates, around its own center) to the world.
  // Read it right to left, as GLSL does:
  //   1. orientation        turn the cubie in place        (about its own center)
  //   2. mat4_translate     carry it to its place in the cube
  //   3. layer_rotation     swing it with its layer         (about the center of the cube)
  //   4. cube_to_world      carry (and size) the whole cube to its place in the world
  Mat4 model(const Mat4 &cube_to_world, const Mat4 &layer_rotation) const
  {
    const Vec3 place{ static_cast<float>(x), static_cast<float>(y), static_cast<float>(z) };
    return cube_to_world * layer_rotation * mat4_translate(place) * orientation;
  }

  void draw(const Program &program, const Mat4 &view_projection, const Mat4 &cube_to_world, const Mat4 &layer_rotation) const
  {
    shape_.draw(program, view_projection, model(cube_to_world, layer_rotation));
  }

  // Its Shape, to change how it looks (material, receives).
  Shape &shape() { return shape_; }

private:
  // Each cubie owns its own GPU objects because its 6 colors are different from every other cubie's.
  Shape shape_;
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
  void draw(const Program &program, const Mat4 &view_projection, const Turn_Animation &animation, const Mat4 &cube_to_world) const
  {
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

      // 1) WHERE: the position goes through the same matrix as the drawing does, and is rounded back to integers.
      const Vec3 moved = transform_point(turn, Vec3{ static_cast<float>(cubie->x),
                                                     static_cast<float>(cubie->y),
                                                     static_cast<float>(cubie->z) });
      cubie->x = static_cast<int>(std::lround(moved.x));
      cubie->y = static_cast<int>(std::lround(moved.y));
      cubie->z = static_cast<int>(std::lround(moved.z));

      // 2) HOW: the cubie itself is turned by the same rotation, on the LEFT (it happens after, in cube axes).
      cubie->orientation = turn * cubie->orientation;
    }
  }

  // Back to the solved state, without rebuilding the GPU objects.
  void reset()
  {
    for (const auto &cubie : cubies_) { cubie->go_home(); }
  }

  // The cubie that sits at (x, y, z) now.
  const Cubie *cubie_at(int x, int y, int z) const
  {
    for (const auto &cubie : cubies_) {
      if (cubie->x == x && cubie->y == y && cubie->z == z) { return cubie.get(); }
    }
    return nullptr;
  }

  // The same material / receives for every cubie (the plastic and the stickers shine the same).
  void set_material(const Material &material)
  {
    for (const auto &cubie : cubies_) { cubie->shape().material = material; }
  }
  void set_receives(const Receives &receives)
  {
    for (const auto &cubie : cubies_) { cubie->shape().receives = receives; }
  }

private:
  // Pointers because Cubie owns GPU objects and is not copyable; unique_ptr deletes them for us.
  std::vector<std::unique_ptr<Cubie>> cubies_;
};


// ---------------------------------------------------------------------------------------------------------------
// Rubik_Cube: the cube, where it is in the world, and its queue of moves with the animation of the first one.
// ---------------------------------------------------------------------------------------------------------------
class Rubik_Cube
{
public:
  Vec3 center;// where the center of the cube is in the world
  float size; // 1 = the cubies are 1 unit apart (the cube is 3 units wide); 0.5 = half that

  explicit Rubik_Cube(Vec3 center = { 0.0f, 0.0f, 0.0f }, float size = 1.0f) : center{ center }, size{ size } {}

  // Queue a quarter turn. It starts when the turns before it have finished.
  void push(const Move &move) { pending_.push_back(move); }

  // Cancel every turn and go back to the solved state.
  void reset()
  {
    pending_.clear();
    animation_.active = false;
    animation_.progress = 0.0f;
    cube_.reset();
  }

  // True while a turn is animated or waiting.
  bool busy() const { return animation_.active || not pending_.empty(); }

  // Once per frame: starts the next move, advances the running one, makes it permanent when it ends.
  void update(float dt)
  {
    if (not animation_.active && not pending_.empty()) {// nothing is turning and a move is waiting: start it
      animation_.active = true;
      animation_.move = pending_.front();
      animation_.progress = 0.0f;
      pending_.pop_front();
    }
    if (animation_.active) {
      animation_.progress += dt / animation_.duration;
      if (animation_.progress >= 1.0f) {
        cube_.apply(animation_.move);
        animation_.active = false;
        animation_.progress = 0.0f;
      }
    }
  }

  // Cube coordinates -> world: first the size, then the place. The layers turn about the center of the cube BEFORE
  // the cube travels, so the cube can be anywhere.
  Mat4 to_world() const { return mat4_translate(center) * mat4_scale(size); }

  void draw(const Program &program, const Mat4 &view_projection) const
  {
    cube_.draw(program, view_projection, animation_, to_world());
  }

  void set_turn_seconds(float seconds) { animation_.duration = seconds; }
  void set_material(const Material &material) { cube_.set_material(material); }
  void set_receives(const Receives &receives) { cube_.set_receives(receives); }
  const Cube &cube() const { return cube_; }

private:
  Cube cube_;
  Turn_Animation animation_;
  std::deque<Move> pending_;// moves waiting for their turn, oldest first
};

#endif// __RUBIK_CUBE_HPP__
