// hw0_1_lighting: the hw0 of the course (hw0-glfw: a wooden floor, four pillars and a teapot) on my_lib, variation 1 of 3:
//   1  hw0_1_lighting                      THIS ONE: my_lib + Lighting.hpp, the geometry written by hand (like hw0)
//   2  hw0_2_lighting_basic_shapes         the same scene, every object a Shape of Basic_Shapes.hpp
//   3  hw0_3_lighting_basic_shapes_teapot  the same, and the teapot lit by the pillars too
//
// What my_lib replaces: glm (Mat4.hpp), shaders.cpp / initshaders (Program), the raw glGen* / glBufferData calls
// (Vertex_Array, Buffer, Index_Buffer), the PPM reader (Texture.hpp), and hw0's two hand-made lights and material
// uniforms (Lighting.hpp). The geometry is still hw0's numbers, written by hand: this is what variation 2 shortens.
//
// THE LIGHT: the four pillars ARE the lights. Each one is a box lamp: a point light of the pillar's color (red, green,
// blue, yellow) sits inside it, at its middle, and the box around it is drawn unlit, in that color, so it glows. The
// four lamps do not move. They light the floor, which hw0 drew unlit. The teapot keeps the light hw0 gives it: hw0's
// orange directional light (light 0) and blue point light (light 1), and nothing else.
// (Nothing in this lighting model casts shadows, so the light inside a box goes through its walls: the box is only
// the visible body of the lamp.)
//
// WHY THE PILLARS HAVE 24 CORNERS AND NOT 8: hw0's cube has 8 corners shared by its 6 faces, which is fine for a flat
// color without light, like a lamp that is on. Switch a lamp off (keys 1..4) and its pillar is an ordinary box, lit by
// the other lamps. The light needs a NORMAL at every corner, and a corner of a box belongs to 3 faces that look 3
// different ways. One vertex holds one normal, so every face gets its own 4 copies of its corners: 6 x 4 = 24.
//
// The teapot and the wood are files of the course's hw0-glfw (not ours, so not copied here). They are looked for next
// to the program (bin/models, bin/textures: hw0-glfw's CMake copies them there) and in ../hw0-glfw/.
//
// KEYS (hw0's, plus the lighting keys of Shading.hpp)
//   h                   help                          p    start / stop the teapot animation
//   i                   the teapot to hw0's screenshot position     t    the wood texture on / off
//   s                   the lighting on / off (everything)          r g b   the background's red, green, blue on / off
//   left mouse drag     closer / away (up and down)   right click   the camera back to its place
//   F1 F2 F3 F4         ambient, diffuse, specular, emission on / off
//   F5                  flat -> Gouraud -> Phong shading            F6   Blinn-Phong <-> Phong highlight
//   1 2 3 4             the red, green, blue, yellow lamp on / off   5 6   hw0's light 0, light 1 on / off
//   Esc                 quit

#define GLAD_GL_IMPLEMENTATION
#include "_cpp.hpp"
#include "Buffers.hpp"
#include "Assets.hpp"
#include "Colors.hpp"
#include "Lighting.hpp"
#include "Mat4.hpp"
#include "Shading.hpp"
#include "Texture.hpp"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>


// ---------------------------------------------------------------------------------------------------------------
// One corner. Its four fields are the four inputs of the vertex shaders (layout(location = 0 .. 3)).
// ---------------------------------------------------------------------------------------------------------------
class Hw0_Vertex
{
public:
  Vec3 pos;   // location 0
  Vec4 color; // location 1: r, g, b, alpha
  Vec2 uv;    // location 2: where it is in the picture (only the floor has one)
  Vec3 normal;// location 3: the direction the surface looks at here (length 1)
};

// One object of the scene: its corners on the GPU, and how it looks under the lights. (Basic_Shapes.hpp's Shape does
// this, and more, for variations 2 and 3.) Not copyable: create it with new in init().
class Hw0_Object
{
public:
  Material material;// how it shines (Lighting.hpp)
  Receives receives;// which lights reach it (Lighting.hpp)
  bool lit = true;  // false: its plain color
  GLuint texture = 0;

  Hw0_Object(const std::vector<Hw0_Vertex> &vertices, const std::vector<uint32_t> &indices)
  {
    vao_.attach_vertices(vbo_, vertices);
    vao_.attribute(0, &Hw0_Vertex::pos);
    vao_.attribute(1, &Hw0_Vertex::color);
    vao_.attribute(2, &Hw0_Vertex::uv);
    vao_.attribute(3, &Hw0_Vertex::normal);
    vao_.attach_indices(ebo_, indices);
  }

  // The matrices, the uniforms of the object (lighting.glsl), the triangles.
  void draw(const Program &program, const Mat4 &view_projection, const Mat4 &model) const
  {
    program.set_uniform("u_mvp", view_projection * model);
    program.set_uniform("u_model", model);// the light is computed in the world: the shaders need the model alone
    material.send_to(program);
    receives.send_to(program);
    program.set_uniform("u_unlit", not lit);
    program.set_uniform("u_textured", texture != 0);
    if (texture != 0) {
      glActiveTexture(GL_TEXTURE0);
      glBindTexture(GL_TEXTURE_2D, texture);
      program.set_uniform("u_texture", 0);
    }
    vao_.draw_elements(GL_TRIANGLES);
  }

private:
  Vertex_Array vao_;
  Buffer vbo_;
  Index_Buffer<uint32_t> ebo_;
};


// ---------------------------------------------------------------------------------------------------------------
// hw0's geometry (geometry3.h), with the normals the light needs. The world has z UP (the floor is the plane z = 0).
// ---------------------------------------------------------------------------------------------------------------
constexpr Vec4 WHITE{ 1.0f, 1.0f, 1.0f, 1.0f };
constexpr Vec3 UP{ 0.0f, 0.0f, 1.0f };

// The floor: hw0's floorverts and floortex, every corner looking up.
const std::vector<Hw0_Vertex> FLOOR_VERTICES = {
  { { 0.5f, 0.5f, 0.0f }, WHITE, { 1.0f, 1.0f }, UP },
  { { -0.5f, 0.5f, 0.0f }, WHITE, { 0.0f, 1.0f }, UP },
  { { -0.5f, -0.5f, 0.0f }, WHITE, { 0.0f, 0.0f }, UP },
  { { 0.5f, -0.5f, 0.0f }, WHITE, { 1.0f, 0.0f }, UP },
};
const std::vector<uint32_t> FLOOR_INDICES = { 0, 1, 2, 0, 2, 3 };// hw0's floorinds

// The pillar: hw0's cubeverts (wd = 0.1, ht = 0.5)...
constexpr float WD = 0.1f;
constexpr float HT = 0.5f;
constexpr Vec3 CUBE_CORNERS[8] = {
  { -WD, -WD, 0.0f }, { -WD, WD, 0.0f }, { WD, WD, 0.0f }, { WD, -WD, 0.0f },
  { -WD, -WD, HT }, { WD, -WD, HT }, { WD, WD, HT }, { -WD, WD, HT },
};
// ... and hw0's cubeinds: 12 triangles that are 6 squares. The 4 corners of each square, counter-clockwise seen from
// outside (so that cross(c1 - c0, c2 - c0) points out of the box).
constexpr int CUBE_FACES[6][4] = {
  { 0, 1, 2, 3 },// bottom (-z)
  { 4, 5, 6, 7 },// top    (+z)
  { 0, 4, 7, 1 },// left   (-x)
  { 0, 3, 5, 4 },// front  (-y)
  { 3, 2, 6, 5 },// right  (+x)
  { 1, 7, 6, 2 },// back   (+y)
};

// The 24 corners of a pillar of one color: every face its own 4 corners, with the face's normal.
std::vector<Hw0_Vertex> pillar_vertices(const Vec3 &color)
{
  std::vector<Hw0_Vertex> vertices;
  for (const auto &face : CUBE_FACES) {
    const Vec3 &c0 = CUBE_CORNERS[face[0]];
    const Vec3 &c1 = CUBE_CORNERS[face[1]];
    const Vec3 &c2 = CUBE_CORNERS[face[2]];
    const Vec3 normal = normalize(cross(c1 - c0, c2 - c0));
    for (const int corner : face) {
      vertices.push_back({ CUBE_CORNERS[corner], Vec4{ color.x, color.y, color.z, 1.0f }, Vec2{ 0.0f, 0.0f }, normal });
    }
  }
  return vertices;
}

// Two triangles per square face: (0, 1, 2) and (0, 2, 3) of its 4 corners.
std::vector<uint32_t> pillar_indices()
{
  std::vector<uint32_t> indices;
  for (uint32_t face = 0; face < 6; ++face) {
    const uint32_t first = 4 * face;
    indices.insert(indices.end(), { first, first + 1, first + 2, first, first + 2, first + 3 });
  }
  return indices;
}

// hw0's loadteapot(), with my_lib types. The file lists a normal (vn) right before every corner (v), so corner k and
// normal k belong together, and a face "f a//a b//b c//c" uses the same number for both (numbers start at 1).
// Then hw0 moves the teapot so that the middle of its height (y) and depth (z) is at the origin, a little lower.
void load_teapot(const std::string &path, std::vector<Hw0_Vertex> &vertices, std::vector<uint32_t> &indices)
{
  std::ifstream file{ path };
  if (not file) { throw std::runtime_error("cannot open \"" + path + "\""); }

  std::vector<Vec3> positions;
  std::vector<Vec3> normals;
  std::string line;
  while (std::getline(file, line)) {
    std::istringstream words{ line };
    std::string kind;
    words >> kind;
    if (kind == "v") {
      Vec3 p{};
      words >> p.x >> p.y >> p.z;// the file also has a color after x y z: ignored
      positions.push_back(p);
    } else if (kind == "vn") {
      Vec3 n{};
      words >> n.x >> n.y >> n.z;
      normals.push_back(normalize(n));
    } else if (kind == "f") {
      std::string corner;
      while (words >> corner) { indices.push_back(static_cast<uint32_t>(std::stoi(corner) - 1)); }// "34//34" -> 33
    }
  }

  float min_y = std::numeric_limits<float>::max(), max_y = std::numeric_limits<float>::lowest();
  float min_z = std::numeric_limits<float>::max(), max_z = std::numeric_limits<float>::lowest();
  for (const Vec3 &p : positions) {
    min_y = std::min(min_y, p.y);
    max_y = std::max(max_y, p.y);
    min_z = std::min(min_z, p.z);
    max_z = std::max(max_z, p.z);
  }
  const Vec3 middle{ 0.0f, (min_y + max_y) / 2.0f - 0.02f, (min_z + max_z) / 2.0f };

  // hw0 lights the teapot with diffuse = medium grey: that is its surface color here.
  for (std::size_t k = 0; k < positions.size(); ++k) {
    vertices.push_back({ positions[k] - middle, Vec4{ 0.5f, 0.5f, 0.5f, 1.0f }, Vec2{ 0.0f, 0.0f }, normals.at(k) });
  }
}


// ---------------------------------------------------------------------------------------------------------------
// The lights
// ---------------------------------------------------------------------------------------------------------------
constexpr Vec3 PILLAR_PLACE[4] = { { -0.4f, -0.4f, 0.0f }, { 0.4f, -0.4f, 0.0f }, { 0.4f, 0.4f, 0.0f }, { -0.4f, 0.4f, 0.0f } };
constexpr Vec3 PILLAR_COLOR[4] = { colors::red, colors::lime, colors::blue, colors::yellow };// hw0's _cubecol
constexpr float LAMP_HEIGHT = HT / 2.0f;// the light is INSIDE its pillar, at its middle

// Their numbers are their places in lighting.lights.
constexpr int RED_LAMP = 0;
constexpr int GREEN_LAMP = 1;
constexpr int BLUE_LAMP = 2;
constexpr int YELLOW_LAMP = 3;
constexpr int HW0_LIGHT_0 = 4;// hw0's directional light (light0dirn, light0color)
constexpr int HW0_LIGHT_1 = 5;// hw0's point light (light1posn, light1color)

// The light inside pillar `i`, at its middle: a bulb of the pillar's color that fades with the distance
// (1 / (1 + 2 d^2): a little more than half its light at 0.62, the distance from a lamp to the middle of the floor).
Light pillar_lamp(int i)
{
  return Light{ .position = PILLAR_PLACE[i] + Vec3{ 0.0f, 0.0f, LAMP_HEIGHT }, .color = PILLAR_COLOR[i],
                .intensity = 2.0f, .quadratic_attenuation = 2.0f };// twice as bright: from the middle of its box the light reaches the floor low
}

Lighting lighting{
  .ambient = { .color = colors::white, .intensity = 0.2f },
  .lights = {
    pillar_lamp(RED_LAMP), pillar_lamp(GREEN_LAMP), pillar_lamp(BLUE_LAMP), pillar_lamp(YELLOW_LAMP),
    // hw0's two lights, in world coordinates. (hw0 multiplies them by the view matrix itself, transformvec(), because
    // its shader works in eye coordinates; lighting.glsl works in world coordinates, so they are written as they are.)
    Light{ .type = Light_Type::DIRECTIONAL, .position = { 0.5f, 0.0f, 0.0f }, .color = { 1.0f, 0.5f, 0.0f } },// light_specular
    Light{ .position = { 0.0f, -0.5f, 0.0f }, .color = { 0.0f, 0.5f, 1.0f } },                                // light_specular1
  },
};

// Only the four lamps of the pillars (the floor, and a pillar whose lamp is switched off).
Receives only_the_pillar_lamps()
{
  Receives receives = Receives::everything();
  receives.from[HW0_LIGHT_0] = { .ambient = 0.0f, .diffuse = 0.0f, .specular = 0.0f };
  receives.from[HW0_LIGHT_1] = { .ambient = 0.0f, .diffuse = 0.0f, .specular = 0.0f };
  return receives;
}

// Only hw0's two lights, as hw0 lights its teapot (and the ambient light).
Receives only_the_hw0_lights()
{
  Receives receives = Receives::nothing();
  receives.scene_ambient = 1.0f;
  receives.from[HW0_LIGHT_0] = From_Light{};// everything from it
  receives.from[HW0_LIGHT_1] = From_Light{};
  return receives;
}


// The file of hw0-glfw called `name` ("models/teapot.obj"): next to the program, or in ../hw0-glfw/.
std::string hw0_file(const std::string &name)
{
  std::string path = find_asset(name);
  if (path.empty()) { path = find_asset("../hw0-glfw/" + name); }
  if (path.empty()) {
    throw std::runtime_error("hw0's file \"" + name + "\" not found: this project needs the folder hw0-glfw of the course "
                             "next to it (glfw-master/OwnProjects/hw0-glfw)");
  }
  return path;
}


// ---------------------------------------------------------------------------------------------------------------
// The state of the program (hw0's globals). Objects that own GPU objects are created with new in init().
// ---------------------------------------------------------------------------------------------------------------
Lit_Programs *programs_ptr;
Texture *wood_ptr;
Hw0_Object *floor_ptr;
Hw0_Object *pillar_ptrs[4];
Hw0_Object *teapot_ptr;

float eye_distance = 2.0f;  // hw0: eyeloc. The eye is at (0, -eye_distance, eye_distance)
float teapot_x = -0.5f;     // hw0: teapotloc
float teapot_degrees = 0.0f;// hw0: rotamount
bool animate = false;
bool texturing = true;
bool lighting_on = true;
Vec3 background{ 0.0f, 0.0f, 0.0f };
double mouse_old_y = 0.0;
bool title_changed = true;


void print_help()
{
  std::cout << "\nh: this help   Esc: quit   i: the teapot to hw0's screenshot position   p: teapot animation\n"
            << "t: texture on / off   s: lighting on / off   r g b: background   mouse: left drag zoom, right click reset\n"
            << "F1 F2 F3 F4: ambient diffuse specular emission   F5: flat / Gouraud / Phong   F6: highlight\n"
            << "1 2 3 4: red, green, blue, yellow lamp   5 6: hw0's light 0, light 1" << std::endl;
}

void init()
{
  programs_ptr = new Lit_Programs{};

  wood_ptr = new Texture{ hw0_file("textures/wood.ppm") };
  floor_ptr = new Hw0_Object{ FLOOR_VERTICES, FLOOR_INDICES };
  floor_ptr->material = { .specular_intensity = 0.1f };
  floor_ptr->receives = only_the_pillar_lamps();

  for (int i = 0; i < 4; ++i) {
    pillar_ptrs[i] = new Hw0_Object{ pillar_vertices(PILLAR_COLOR[i]), pillar_indices() };
    pillar_ptrs[i]->receives = only_the_pillar_lamps();
  }

  // hw0's material for the teapot: diffuse = medium grey (the color of its corners), specular = one, shininess = 100.
  std::vector<Hw0_Vertex> teapot_vertices;
  std::vector<uint32_t> teapot_indices;
  load_teapot(hw0_file("models/teapot.obj"), teapot_vertices, teapot_indices);
  teapot_ptr = new Hw0_Object{ teapot_vertices, teapot_indices };
  teapot_ptr->material = { .specular = colors::white, .specular_intensity = 1.0f, .shininess = 100.0f };
  teapot_ptr->receives = only_the_hw0_lights();

  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  print_help();
}

// hw0's animation, measured in seconds instead of frames: hw0 adds 0.0025 and 0.25 degrees per frame, which at 60
// frames per second is 0.15 units and 15 degrees per second.
void update(float dt)
{
  if (not animate) { return; }
  teapot_x += 0.15f * dt;
  teapot_degrees += 15.0f * dt;
  if (teapot_x > 0.5f) { teapot_x = -0.5f; }
  if (teapot_degrees > 360.0f) { teapot_degrees -= 360.0f; }
}

void display(GLFWwindow *window)
{
  int width{}, height{};
  glfwGetFramebufferSize(window, &width, &height);
  glViewport(0, 0, width, height);
  const float aspect = (height > 0) ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;

  glClearColor(background.x, background.y, background.z, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  // hw0's camera: perspective of 30 degrees, near 1, far 10; the eye at (0, -d, d) looking at the origin, up = (0, 1, 1).
  const Vec3 eye{ 0.0f, -eye_distance, eye_distance };
  const Mat4 view = mat4_look_at(eye, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 1.0f });
  const Mat4 view_projection = mat4_perspective(radians(30.0f), aspect, 1.0f, 10.0f) * view;

  const Program &program = programs_ptr->current();
  lighting.send_to(program, eye);

  floor_ptr->lit = lighting_on;
  floor_ptr->texture = texturing ? wood_ptr->id : 0;
  floor_ptr->draw(program, view_projection, Mat4::identity());

  for (int i = 0; i < 4; ++i) {
    // A pillar is the body of its lamp: while the lamp is on it glows, unlit, in its plain color (nothing lights a
    // lamp). Switched off (keys 1..4), it is an ordinary box, lit by the other lamps.
    pillar_ptrs[i]->lit = lighting_on && not lighting.lights[i].on;
    pillar_ptrs[i]->draw(program, view_projection, mat4_translate(PILLAR_PLACE[i]));// hw0's pillar already stands on z = 0
  }

  // hw0's teapot transforms, read right to left: scale it, stand it up (the file has y up, this world z up), turn it
  // about the vertical, lift it a little and slide it along x.
  const Mat4 teapot_model = mat4_translate({ teapot_x, 0.0f, 0.0f }) * mat4_translate({ 0.0f, 0.0f, 0.1f })
                            * mat4_rotate_z(radians(teapot_degrees)) * mat4_rotate_x(radians(90.0f)) * mat4_scale(0.235f);
  teapot_ptr->lit = lighting_on;
  teapot_ptr->draw(program, view_projection, teapot_model);

  glfwSwapBuffers(window);
}

void key_callback(GLFWwindow *window, int key, int, int action, int)
{
  if (action != GLFW_PRESS) { return; }

  if (handle_lighting_key(key, lighting, *programs_ptr)) {// F1..F6, 1..6 (Shading.hpp)
    title_changed = true;
    return;
  }
  switch (key) {
    case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window, GLFW_TRUE); break;
    case GLFW_KEY_H: print_help(); break;
    case GLFW_KEY_I:// hw0's moveTeapot() and the screenshot settings
      teapot_degrees = 45.0f;
      teapot_x = -0.05f;
      eye_distance = 2.0f;
      texturing = true;
      lighting_on = true;
      animate = false;
      break;
    case GLFW_KEY_P: animate = not animate; break;
    case GLFW_KEY_T: texturing = not texturing; break;
    case GLFW_KEY_S: lighting_on = not lighting_on; break;
    case GLFW_KEY_R: background.x = 1.0f - background.x; break;
    case GLFW_KEY_G: background.y = 1.0f - background.y; break;
    case GLFW_KEY_B: background.z = 1.0f - background.z; break;
    default: break;
  }
}

// hw0's zoom: drag with the left button, up and down. Right click: back to the start.
void mouse_button_callback(GLFWwindow *window, int button, int action, int)
{
  if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
    double x{};
    glfwGetCursorPos(window, &x, &mouse_old_y);
  }
  if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_PRESS) { eye_distance = 2.0f; }
}

void cursor_position_callback(GLFWwindow *window, double, double y)
{
  if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) != GLFW_PRESS) { return; }
  eye_distance = std::max(eye_distance + 0.005f * static_cast<float>(y - mouse_old_y), 0.0f);
  mouse_old_y = y;
}


int main()
{
  if (glfwInit() == 0) {
    std::cerr << "Failed to initialize GLFW" << std::endl;
    return -1;
  }
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);// OpenGL 3.3 core, like hw0
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
  glfwWindowHint(GLFW_SAMPLES, 4);

  GLFWwindow *window = glfwCreateWindow({ .width = 700, .height = 700, .title = "hw0_1_lighting" });
  if (window == nullptr) {
    std::cerr << "Failed to create window" << std::endl;
    glfwTerminate();
    return -1;
  }
  glfwMakeContextCurrent(window);
  if (gladLoadGL(glfwGetProcAddress) == 0) { return -1; }

  glfwSetKeyCallback(window, key_callback);
  glfwSetMouseButtonCallback(window, mouse_button_callback);
  glfwSetCursorPosCallback(window, cursor_position_callback);
  try {
    init();
  } catch (const std::exception &error) {
    std::cerr << "Error: " << error.what() << std::endl;
    glfwTerminate();
    return -1;
  }

  glfwSwapInterval(1);
  double previous_time = glfwGetTime();
  while (not glfwWindowShouldClose(window)) {
    const double current_time = glfwGetTime();
    float dt = static_cast<float>(current_time - previous_time);
    previous_time = current_time;
    if (dt > 0.05f) { dt = 0.05f; }

    if (title_changed) {
      const std::string summary = lighting_summary(lighting, *programs_ptr);
      glfwSetWindowTitle(window, ("hw0_1 | " + summary).c_str());
      std::cout << summary << std::endl;
      title_changed = false;
    }

    update(dt);
    display(window);
    glfwPollEvents();
  }

  delete teapot_ptr;
  for (Hw0_Object *pillar : pillar_ptrs) { delete pillar; }
  delete floor_ptr;
  delete wood_ptr;
  delete programs_ptr;
  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}
