// standardized_moises_splits_the_ocean: moises_splitting_the_ocean on the standardized library. Moises prays (Space,
// as fast as you can) and the sea opens.
//
// What is new compared with moises_splitting_the_ocean:
//   - every mesh is a Shape of my_lib/Basic_Shapes.hpp: the desert and Moises are FACE meshes (add_face, cube()), the
//     sea is a TRIANGLE mesh (add_vertex, add_triangle) whose corners move every frame (Shape::set_vertices)
//   - each Shape carries its own Material (sand, water, cloth, skin), so display() no longer sends materials by hand
//   - the lights are the multi-light my_lib/Lighting.hpp (the sun is DIRECTIONAL, the halo a POINT that fades)
//   - the three shading models of lecture 7 and the lighting keys of Shading.hpp
//   - a Rubik's cube on the beach: rubik_cube.hpp of standardized_rubik_cube, copied here as it is. It shows that a
//     figure of another project drops into this one with 3 lines. SHOW_RUBIK_CUBE = false takes it away.
//
// KEYS
//   Space                 pray (press it again and again: faith drains all the time and the sea follows it)
//   left / right arrows   turn Moises (the camera follows behind him)
//   F1 F2 F3 F4           ambient, diffuse, specular, emission on / off
//   F5                    flat -> Gouraud -> Phong shading     F6   Blinn-Phong <-> Phong highlight
//   1 2                   the sun, the halo on / off
//   Esc                   quit
//
// mesh_and_split_explained.md and report.md (moises_splitting_the_ocean) explain the sea, the split and the waves.

#define GLAD_GL_IMPLEMENTATION
#include "_cpp.hpp"
#include "Buffers.hpp"
#include "Assets.hpp"
#include "Basic_Shapes.hpp"
#include "Camera.hpp"
#include "Colors.hpp"
#include "Lighting.hpp"
#include "Mat4.hpp"
#include "Shading.hpp"
#include "rubik_cube.hpp"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string>
#include <vector>


constexpr float SEA_HALF_SIZE_X = 80.0f;
constexpr float SEA_HALF_SIZE_Z = 100.0f;

constexpr float CELL_SIZE = 1.0f;

constexpr float SEA_DEPTH = 4.0f;
constexpr float DESERT_HEIGHT = 1.0f;
constexpr float BEACH_SIZE_Z = 20.0f;
constexpr float GROUND_HALF_SIZE = 300.0f;

constexpr float PATH_HALF_WIDTH = 8.0f;
constexpr float SPLIT_DURATION = 1.5f;

constexpr bool SHOW_RUBIK_CUBE = true;


constexpr Color SKY_COLOR{ 0.40f, 0.50f, 0.68f };
constexpr Color DESERT_COLOR{ 0.93f, 0.79f, 0.52f };
constexpr Color BEACH_COLOR{ 0.78f, 0.63f, 0.40f }; // wet_sand on the slope
constexpr Color SEABED_COLOR{ 0.55f, 0.45f, 0.32f };// wetter sand, at the sea bottom
constexpr Color WATER_COLOR{ 0.12f, 0.45f, 0.75f };
constexpr Color WATER_DEEP_COLOR{ 0.05f, 0.24f, 0.52f };

// How each kind of surface shines (my_lib/Lighting.hpp): the sand is matte, the water shines, cloth and skin a little.
constexpr Material SAND_MATERIAL{ .specular_intensity = 0.0f };
constexpr Material WATER_MATERIAL{ .specular = colors::white, .specular_intensity = 0.5f, .shininess = 64.0f };
constexpr Material CLOTH_MATERIAL{ .specular = colors::white, .specular_intensity = 0.1f, .shininess = 8.0f };


float ground_height(float z)
{
  const float distance_from_middle = std::abs(z);
  const float seabed_half_size = SEA_HALF_SIZE_Z - BEACH_SIZE_Z;

  if (distance_from_middle <= seabed_half_size) { return -SEA_DEPTH; }
  if (distance_from_middle >= SEA_HALF_SIZE_Z) { return DESERT_HEIGHT; }

  // On the beach: 0 where the seabed ends ... 1 where the desert starts.
  const float t = (distance_from_middle - seabed_half_size) / BEACH_SIZE_Z;
  return std::lerp(-SEA_DEPTH, DESERT_HEIGHT, t);
}


class Wave
{
public:
  float amplitude;
  float x_frequency;
  float z_frequency;
  float speed;

  float phase(float x, float z, float time) const { return x * x_frequency + z * z_frequency + time * speed; }

  float height(float x, float z, float time) const { return amplitude * std::sin(phase(x, z, time)); }
  float slope_x(float x, float z, float time) const { return amplitude * x_frequency * std::cos(phase(x, z, time)); }
  float slope_z(float x, float z, float time) const { return amplitude * z_frequency * std::cos(phase(x, z, time)); }
};

constexpr Wave WAVES[] = {
  { .amplitude = 0.22f, .x_frequency = 0.45f, .z_frequency = 0.10f, .speed = 1.1f },// the big swell
  { .amplitude = 0.12f, .x_frequency = 0.50f, .z_frequency = -0.60f, .speed = 1.7f },// a medium wave
  { .amplitude = 0.06f, .x_frequency = -0.90f, .z_frequency = 0.85f, .speed = 2.6f },// a small ripple
};

float wave_height(float x, float z, float time)
{
  float height = 0.0f;
  for (const Wave &wave : WAVES) { height += wave.height(x, z, time); }
  return height;
}

Vec3 wave_normal(float x, float z, float time)
{
  float slope_x = 0.0f;
  float slope_z = 0.0f;
  for (const Wave &wave : WAVES) {
    slope_x += wave.slope_x(x, z, time);
    slope_z += wave.slope_z(x, z, time);
  }
  return normalize(Vec3{ -slope_x, 1.0f, -slope_z });
}

Vertex water_vertex(const Vec3 &position, const Color &color, const Vec3 &normal)
{
  return Vertex{ position, color.to_vec4(), Vec2{ 0.0f, 0.0f }, normal };
}

// The wall looks at the path: towards x = 0.
Vec3 wall_normal(float side) { return Vec3{ -side, 0.0f, 0.0f }; }

// A point of the TOP of a block. distance_from_wall is how far it is from the wall of its own block: never changes.
Vertex top_vertex(float side, float distance_from_wall, float z, float path_half_width, float time)
{
  const float x = side * (path_half_width + distance_from_wall);// pushed away from x = 0 together with its block
  const float height = wave_height(x, z, time);
  return water_vertex({ x, height, z }, WATER_COLOR, wave_normal(x, z, time));
}

// The point at the TOP of the wall of a block: the edge of the top, but with the normal of the wall.
Vertex wall_top_vertex(float side, float z, float path_half_width, float time)
{
  const float x = side * path_half_width;
  return water_vertex({ x, wave_height(x, z, time), z }, WATER_COLOR, wall_normal(side));
}

// The point at the FOOT of the wall of a block: straight below the edge of the top, on the ground.
Vertex wall_foot_vertex(float side, float z, float path_half_width, float time)
{
  const float x = side * path_half_width;

  const float edge_of_the_top = wave_height(x, z, time);
  const float foot = std::min(ground_height(z), edge_of_the_top);
  return water_vertex({ x, foot, z }, WATER_DEEP_COLOR, wall_normal(side));
}

// How open the sea is. It follows the faith of Moises at a constant speed: the sea does not jump when you press.
class Sea_Split
{
public:
  float opening = 0.0f;// 0 = the sea is closed ... 1 = the path is completely open

  // `target` (0..1) is how open the sea wants to be. Called once per frame; dt = seconds since the last.
  void update(float dt, float target)
  {
    const float step = dt / SPLIT_DURATION;// the most it can move in this frame
    opening += std::clamp(target - opening, -step, step);
  }

  float path_half_width() const { return opening * PATH_HALF_WIDTH; }
};


constexpr float FAITH_PER_PRESS = 0.06f;
constexpr float BASE_DECAY = 0.18f;   // faith lost per second at the start of a prayer
constexpr float DECAY_GROWTH = 0.02f; // how much that grows each second the prayer lasts

class Prayer
{
public:
  float faith = 0.0f;           // 0 .. 1
  float seconds_praying = 0.0f;

  void press() { faith = std::min(faith + FAITH_PER_PRESS, 1.0f); }

  // Called once per frame; dt = seconds since the last.
  void update(float dt)
  {
    faith = std::max(faith - decay_per_second() * dt, 0.0f);
    seconds_praying = (faith > 0.0f) ? seconds_praying + dt : 0.0f;
  }

  float decay_per_second() const { return BASE_DECAY + DECAY_GROWTH * seconds_praying; }
};


// --------------------------------------
// The things in the scene: desert, seabed
// ---------------------------------------

// A FACE mesh: five flat bands (desert, beach, seabed, beach, desert), each one face of its own color.
class Ground
{
public:
  Ground() : shape_{ make_mesh() }
  {
    shape_.show_border = false;// a black grid on the sand would look wrong
    shape_.material = SAND_MATERIAL;
  }

  void draw(const Program &program, const Mat4 &view_projection) const
  {
    shape_.draw(program, view_projection, Mat4::identity());
  }

private:
  static Mesh_Data make_mesh()
  {
    // The z of every corner of the profile drawn above ground_height(), from the far desert to the near desert,
    // and the color of the band that ends at it.
    constexpr float CORNERS_Z[] = { -GROUND_HALF_SIZE,
                                    -SEA_HALF_SIZE_Z,
                                    -(SEA_HALF_SIZE_Z - BEACH_SIZE_Z),
                                    SEA_HALF_SIZE_Z - BEACH_SIZE_Z,
                                    SEA_HALF_SIZE_Z,
                                    GROUND_HALF_SIZE };
    constexpr Color BAND_COLORS[] = { DESERT_COLOR, BEACH_COLOR, SEABED_COLOR, BEACH_COLOR, DESERT_COLOR };

    Mesh_Data mesh;
    for (std::size_t band = 0; band < std::size(BAND_COLORS); ++band) {
      const float z_far = CORNERS_Z[band];
      const float z_near = CORNERS_Z[band + 1];
      const float y_far = ground_height(z_far);
      const float y_near = ground_height(z_near);

      // flat rectangle. counter-clockwise seen from above.
      mesh.add_face({ { -GROUND_HALF_SIZE, y_far, z_far },
                      { -GROUND_HALF_SIZE, y_near, z_near },
                      { GROUND_HALF_SIZE, y_near, z_near },
                      { GROUND_HALF_SIZE, y_far, z_far } },
                    BAND_COLORS[band], BAND_COLORS[band]);
    }
    return mesh;
  }

  Shape shape_;
};


// A TRIANGLE mesh: a grid of points shared by the triangles around them. The points move every frame (waves, split);
// the triangles never change.
class Sea_Block
{
public:
  static constexpr float LEFT = -1.0f;// the block at x < 0
  static constexpr float RIGHT = 1.0f;// the block at x > 0

  explicit Sea_Block(float side) : side_{ side }, vertices_(POINT_COUNT), shape_{ make_mesh() }
  {
    shape_.material = WATER_MATERIAL;
  }

  // Recomputes where every point is and sends the new points to the GPU. Called once per frame.
  void update(float path_half_width, float time)
  {
    for (int row = 0; row <= ROWS; ++row) {
      const float z = -SEA_HALF_SIZE_Z + static_cast<float>(row) * CELL_SIZE;

      vertices_[index_of(WALL_FOOT, row)] = wall_foot_vertex(side_, z, path_half_width, time);
      vertices_[index_of(WALL_TOP, row)] = wall_top_vertex(side_, z, path_half_width, time);

      for (int i = 0; i < TOP_POINTS; ++i) {
        const float distance_from_wall = static_cast<float>(i) * CELL_SIZE;
        vertices_[index_of(FIRST_TOP + i, row)] = top_vertex(side_, distance_from_wall, z, path_half_width, time);
      }
    }
    shape_.set_vertices(vertices_);// same number of points, same order: only where they are changes
  }

  // The points are already in world coordinates, so the model matrix is the identity.
  void draw(const Program &program, const Mat4 &view_projection) const
  {
    shape_.draw(program, view_projection, Mat4::identity());
  }

private:
  // The columns of the grid.
  static constexpr int WALL_FOOT = 0;
  static constexpr int WALL_TOP = 1;
  static constexpr int FIRST_TOP = 2;

  // A line of N cells has N + 1 points (like a fence: N gaps, N + 1 posts).
  static constexpr int TOP_CELLS = static_cast<int>(SEA_HALF_SIZE_X / CELL_SIZE);   // from the wall outwards
  static constexpr int TOP_POINTS = TOP_CELLS + 1;
  static constexpr int POINTS_PER_ROW = FIRST_TOP + TOP_POINTS;                     // 83
  static constexpr int ROWS = static_cast<int>(2.0f * SEA_HALF_SIZE_Z / CELL_SIZE); // cells from the far to the near shore
  static constexpr int POINT_COUNT = POINTS_PER_ROW * (ROWS + 1);

  static std::uint32_t index_of(int column, int row)
  {
    return static_cast<std::uint32_t>(row * POINTS_PER_ROW + column);
  }

  // POINT_COUNT shared points (update() gives them their places) and the triangles between them.
  // Every cell of the grid is a rectangle a-b-c-d, cut along a-c into the triangles (a, b, c) and (a, c, d).
  static Mesh_Data make_mesh()
  {
    Mesh_Data mesh;
    for (int i = 0; i < POINT_COUNT; ++i) { mesh.add_vertex(Vertex{}); }

    auto add_cell = [&](int column, int row) {
      const std::uint32_t a = index_of(column, row);
      const std::uint32_t b = index_of(column + 1, row);
      const std::uint32_t c = index_of(column + 1, row + 1);
      const std::uint32_t d = index_of(column, row + 1);
      mesh.add_triangle(a, b, c);
      mesh.add_triangle(a, c, d);
    };

    for (int row = 0; row < ROWS; ++row) {
      add_cell(WALL_FOOT, row);// the wall
      for (int column = FIRST_TOP; column < POINTS_PER_ROW - 1; ++column) { add_cell(column, row); }// the top
    }
    return mesh;
  }

  float side_;                  // LEFT or RIGHT
  std::vector<Vertex> vertices_;// our own copy of the points: rewritten every frame, then sent to the GPU
  Shape shape_;
};


// Moises: boxes, no legs, no animation except the arms. When he prays the arms go up (to the sky) and the halo above his
// head grows and shines brighter: all of that follows `faith` (0..1).
//
// His own coordinates: the feet are at the origin, y is up, and he FACES -z (his back is +z). Then he is turned about y
// (yaw_degrees, the same angle as Camera::yaw_deg: -90 = looking along -z) and carried to `position`.
class Moises
{
public:
  Vec3 position{ 0.0f, DESERT_HEIGHT, SEA_HALF_SIZE_Z + 1.5f };
  float yaw_degrees = -90.0f;
  float faith = 0.0f;

  Moises()
    : body_{ cube({ .x_length = BODY_WIDTH,
                    .y_length = BODY_HEIGHT,
                    .z_length = BODY_DEPTH,
                    .colors = ROBE_COLOR,
                    .border_width = 1.5f }) },
      // Faces: +X, -X, +Y, -Y, +Z, -Z. The top and the back (+Z) are hair, the front (-Z) is the face.
      head_{ cube({ .x_length = HEAD_SIZE,
                    .y_length = HEAD_SIZE,
                    .z_length = HEAD_SIZE,
                    .colors = { SKIN_COLOR, SKIN_COLOR, HAIR_COLOR, SKIN_COLOR, HAIR_COLOR, SKIN_COLOR },
                    .border_width = 1.5f }) },
      arm_{ cube({ .x_length = ARM_THICKNESS,
                   .y_length = ARM_LENGTH,
                   .z_length = ARM_THICKNESS,
                   .colors = ROBE_COLOR,
                   .border_width = 1.5f }) },
      halo_{ circle_2d({ .radius = HALO_RADIUS,
                         .sides = 40,
                         .color = HALO_COLOR,
                         .border_color = HALO_COLOR,
                         .border_width = 1.0f }) }
  {
    body_.material = CLOTH_MATERIAL;
    head_.material = CLOTH_MATERIAL;
    arm_.material = CLOTH_MATERIAL;
    halo_.lit = false;// it shines by itself: nothing lights it
  }

  // The center of the halo, in the world. The lamp of Moises is here.
  Vec3 halo_position() const { return position + Vec3{ 0.0f, BODY_HEIGHT + HEAD_SIZE + HALO_HEIGHT, 0.0f }; }

  // The body, head, arms.
  void draw(const Program &program, const Mat4 &view_projection) const
  {
    // Matrix reads order: right to left
    // as GLSL does: first the part is placed on Moises, then Moises is turned and carried to the world.
    const Mat4 to_world = mat4_translate(position) * mat4_rotate_y(radians(-(yaw_degrees + 90.0f)));

    body_.draw(program, view_projection, to_world * mat4_translate({ 0.0f, BODY_HEIGHT * 0.5f, 0.0f }));
    head_.draw(program, view_projection, to_world * mat4_translate({ 0.0f, BODY_HEIGHT + HEAD_SIZE * 0.5f, 0.0f }));

    // turned around z axis with angle `raise`
    const float raise = radians(ARM_RAISE_MAX_DEGREES * faith);

    {
      const float side = 1.0f;
      const Vec3 shoulder{ side * (BODY_WIDTH * 0.5f + ARM_THICKNESS * 0.5f), BODY_HEIGHT - 0.15f, 0.0f };
      const Mat4 arm_model = to_world * mat4_translate(shoulder) * mat4_rotate_z(side * raise)
                             * mat4_translate({ 0.0f, -ARM_LENGTH * 0.5f, 0.0f });
      arm_.draw(program, view_projection, arm_model);
    }
    {
      const float side = -1.0f;
      const Vec3 shoulder{ side * (BODY_WIDTH * 0.5f + ARM_THICKNESS * 0.5f), BODY_HEIGHT - 0.15f, 0.0f };
      const Mat4 arm_model = to_world * mat4_translate(shoulder) * mat4_rotate_z(side * raise)
                             * mat4_translate({ 0.0f, -ARM_LENGTH * 0.5f, 0.0f });
      arm_.draw(program, view_projection, arm_model);
    }
  }

  // The halo: a see-through golden disc above the head. Draw it after everything solid (see-through things go last).
  void draw_halo(const Program &program, const Mat4 &view_projection) const
  {
    const float size = std::lerp(HALO_MIN_SCALE, 1.0f, faith);// the halo grows with the faith
    // circle_2d lies in the plane z = 0 looking at +z; turned -90 degrees about x it lies flat and looks up.
    const Mat4 model = mat4_translate(halo_position()) * mat4_rotate_x(radians(-90.0f)) * mat4_scale(size, size, 1.0f);
    halo_.draw(program, view_projection, model);
  }

private:
  // The sizes of the boxes, in units.
  static constexpr float BODY_WIDTH = 1.2f;
  static constexpr float BODY_HEIGHT = 1.7f;
  static constexpr float BODY_DEPTH = 0.7f;
  static constexpr float HEAD_SIZE = 0.55f;
  static constexpr float ARM_THICKNESS = 0.28f;
  static constexpr float ARM_LENGTH = 1.2f;
  static constexpr float ARM_RAISE_MAX_DEGREES = 170.0f;
  static constexpr float HALO_RADIUS = 0.5f;
  static constexpr float HALO_HEIGHT = 0.45f;   // how far the halo floats above the top of the head
  static constexpr float HALO_MIN_SCALE = 0.7f; // the size of the halo with no faith, as a fraction of its full size

  static constexpr Color ROBE_COLOR{ 0.70f, 0.20f, 0.16f };
  static constexpr Color SKIN_COLOR{ 0.87f, 0.68f, 0.50f };
  static constexpr Color HAIR_COLOR{ 0.88f, 0.88f, 0.90f };// white: he is an old man
  static constexpr Color HALO_COLOR{ 1.0f, 0.84f, 0.25f, 0.75f };

  Shape body_;
  Shape head_;
  Shape arm_;// one box, drawn twice
  Shape halo_;
};


// ---------------------------------------------------------------------------------------------------------------
// The camera: my_lib's Camera (a position, and a direction given by yaw and pitch), placed behind Moises.
// ---------------------------------------------------------------------------------------------------------------

// The third-person camera: it floats behind Moises and a bit above, and looks where he looks, so you see his back and the
// sea ahead of him. It is placed again every frame: it follows him wherever he is and whichever way he turns.
class Follow_Camera : public Camera
{
public:
  float distance = 6.5f;// how far behind him
  float height = 4.2f;  // how far above his feet

  Follow_Camera()
  {
    fov_y_deg = 55.0f;
    far_plane = 1000.0f;// the desert goes on for 300 units
    pitch_deg = -17.0f; // looking down a little, over his shoulders
  }

  void follow(const Moises &moises)
  {
    yaw_deg = moises.yaw_degrees;// the same direction as Moises
    const float yaw = radians(yaw_deg);
    const Vec3 forward{ std::cos(yaw), 0.0f, std::sin(yaw) };// the way he faces, along the ground
    position = moises.position + Vec3{ 0.0f, height, 0.0f } - forward * distance;
  }
};


// The lights (my_lib/Lighting.hpp). Their numbers are their places in lighting.lights.
constexpr int SUN = 0;
constexpr int HALO_LIGHT = 1;

constexpr float HALO_LIGHT_MIN = 0.3f; // intensity of the halo with no faith ...
constexpr float HALO_LIGHT_GAIN = 1.0f;// ... plus this much with full faith

Lighting lighting{
  .ambient = { .color = { 0.50f, 0.60f, 0.95f }, .intensity = 0.22f },
  .lights = {
    // early morning: a low orange sun, parallel rays from up-right-behind Moises
    Light{ .type = Light_Type::DIRECTIONAL, .position = { 0.4f, 0.4f, 0.6f }, .color = { 1.0f, 0.80f, 0.62f },
           .intensity = 0.65f },
    // the halo: a golden lamp that fades with the distance:  color / (1 + 0.12 * d * d)
    Light{ .position = { 0.0f, 0.0f, 0.0f }, .color = colors::gold, .intensity = HALO_LIGHT_MIN,
           .constant_attenuation = 1.0f, .quadratic_attenuation = 0.12f },
  },
};

// The Rubik's cube on the beach, next to Moises: half the size of standardized_rubik_cube's (1.5 units wide), standing
// on the sand. While nothing else happens it repeats R U R' U' (six times that is the solved cube again).
constexpr Vec3 RUBIK_CENTER{ 3.5f, DESERT_HEIGHT + 0.75f, SEA_HALF_SIZE_Z + 1.0f };// on the flat desert, at his right
const Move RUBIK_LOOP[] = {
  { Axis::X, POSITIVE, Direction::CLOCKWISE },        // R
  { Axis::Y, POSITIVE, Direction::CLOCKWISE },        // U
  { Axis::X, POSITIVE, Direction::COUNTER_CLOCKWISE },// R'
  { Axis::Y, POSITIVE, Direction::COUNTER_CLOCKWISE },// U'
};


// -------------------------------------------------------------------
// objects that own GPU objects are created with new in init()
// -------------------------------------------------------------------

Lit_Programs *programs_ptr;// flat, Gouraud and Phong: draws everything, lit by `lighting`
Ground *ground_ptr;
Sea_Block *left_block_ptr;
Sea_Block *right_block_ptr;
Moises *moises_ptr;
Rubik_Cube *rubik_ptr;

Follow_Camera camera;// behind Moises

Prayer prayer;
Sea_Split sea_split;
float elapsed_time = 0.0f;// seconds since the program started: what makes the waves move
bool title_changed = true;


void init()
{
  programs_ptr = new Lit_Programs{};// lighting.glsl + the six shader files (Shading.hpp)

  ground_ptr = new Ground{};
  left_block_ptr = new Sea_Block{ Sea_Block::LEFT };
  right_block_ptr = new Sea_Block{ Sea_Block::RIGHT };
  moises_ptr = new Moises{};
  rubik_ptr = new Rubik_Cube{ RUBIK_CENTER, 0.5f };

  // Depth test: a triangle that is behind another one already drawn is not painted over it.
  glEnable(GL_DEPTH_TEST);

  // Blending: a color with alpha < 1 is mixed with what is already drawn behind it, in the proportion alpha says.
  // (The halo is see-through.)
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

// The left and right arrows turn Moises (the camera behind him follows). Held keys, checked every frame.
void turn_moises(GLFWwindow *window, float dt)
{
  const float turn = 60.0f * dt;// degrees: 60 per second
  if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) { moises_ptr->yaw_degrees += turn; }
  if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) { moises_ptr->yaw_degrees -= turn; }
}

// Called once per frame: advances the prayer, the split and the waves, and moves every point of the sea.
void update(float dt)
{
  elapsed_time += dt;

  prayer.update(dt);
  sea_split.update(dt, prayer.faith);// the sea opens as far as the faith

  // Moises prays with his arms, and his halo is a lamp that shines brighter the more he prays.
  moises_ptr->faith = prayer.faith;
  lighting.lights[HALO_LIGHT].position = moises_ptr->halo_position();
  lighting.lights[HALO_LIGHT].intensity = HALO_LIGHT_MIN + HALO_LIGHT_GAIN * prayer.faith;

  left_block_ptr->update(sea_split.path_half_width(), elapsed_time);
  right_block_ptr->update(sea_split.path_half_width(), elapsed_time);

  // The cube on the beach: when its queue is empty, queue the loop again.
  if (not rubik_ptr->busy()) {
    for (const Move &move : RUBIK_LOOP) { rubik_ptr->push(move); }
  }
  rubik_ptr->update(dt);

  camera.follow(*moises_ptr);
}

void display(GLFWwindow *window)
{
  // Keep the viewport and the aspect ratio correct even after a resize.
  int width{}, height{};
  glfwGetFramebufferSize(window, &width, &height);
  glViewport(0, 0, width, height);
  const float aspect = (height > 0) ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;

  glClearColor(SKY_COLOR.r, SKY_COLOR.g, SKY_COLOR.b, SKY_COLOR.a);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  const Mat4 view_projection = camera.projection(aspect) * camera.view();
  const Program &program = programs_ptr->current();// F5 changes it

  // The lights, every frame: the camera and the halo move (the highlights depend on both).
  lighting.send_to(program, camera.position);

  // First the solid things. Each Shape sends its own material (sand, water, cloth) when it is drawn...
  ground_ptr->draw(program, view_projection);
  left_block_ptr->draw(program, view_projection);
  right_block_ptr->draw(program, view_projection);
  moises_ptr->draw(program, view_projection);
  if (SHOW_RUBIK_CUBE) { rubik_ptr->draw(program, view_projection); }

  // ... then what shines by itself and is see-through: the halo.
  moises_ptr->draw_halo(program, view_projection);

  glfwSwapBuffers(window);// present the rendered frame
}

void key_callback(GLFWwindow *window, int key, int, int action, int)
{
  if (action != GLFW_PRESS) { return; }// ignore releases and key-repeat: holding Space down does not pray

  if (handle_lighting_key(key, lighting, *programs_ptr)) {// F1..F6, 1 2 (Shading.hpp)
    title_changed = true;
    return;
  }
  switch (key) {
    case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window, GLFW_TRUE); break;
    case GLFW_KEY_SPACE: prayer.press(); break;// one call per press, even if ten arrive between two frames
    default: break;
  }
}


int main()
{
  if (glfwInit() == 0) {
    std::cerr << "Failed to initialize GLFW" << std::endl;
    return -1;
  }

  // OpenGL 3.3 core: it is what the glad of the LabCompiler of the course has, and nothing here needs more.
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
  glfwWindowHint(GLFW_SAMPLES, 4);// 4x multisampling: smooth edges

  GLFWwindow *window = glfwCreateWindow({ .width = 1280, .height = 720, .title = "standardized_moises_splits_the_ocean" });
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
  } catch (const std::exception &error) {// a file that is not found (shader): say which one
    std::cerr << "Error: " << error.what() << std::endl;
    glfwTerminate();
    return -1;
  }

  glfwSwapInterval(1);// enable vsync
  std::cout << "Space: pray. Press it again and again, faster and faster: faith drains all the time and the sea\n"
            << "       follows it. (Holding the key down does not count.)\n"
            << "Left / right arrows: turn Moises (the camera follows behind him)\n"
            << "F1 F2 F3 F4: ambient diffuse specular emission   F5: flat / Gouraud / Phong   F6: highlight\n"
            << "1 2: the sun, the halo on / off   Esc: quit" << std::endl;

  double previous_time = glfwGetTime();

  while (not glfwWindowShouldClose(window)) {
    const double current_time = glfwGetTime();
    float dt = static_cast<float>(current_time - previous_time);
    previous_time = current_time;
    if (dt > 0.05f) { dt = 0.05f; }// after a long pause (window dragged...) do not jump ahead

    if (title_changed) {
      const std::string summary = lighting_summary(lighting, *programs_ptr);
      glfwSetWindowTitle(window, ("Space = pray   arrows = turn   " + summary).c_str());
      std::cout << summary << std::endl;
      title_changed = false;
    }

    turn_moises(window, dt);
    update(dt);
    display(window);

    glfwPollEvents();// key_callback() is invoked from HERE
  }

  // Clean up: GPU objects first, while the context still exists.
  delete rubik_ptr;
  delete moises_ptr;
  delete right_block_ptr;
  delete left_block_ptr;
  delete ground_ptr;
  delete programs_ptr;
  glfwDestroyWindow(window);
  glfwTerminate();

  return 0;
}
