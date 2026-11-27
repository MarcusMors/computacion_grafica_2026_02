// hw0_2_lighting_basic_shapes: the hw0 of the course (hw0-glfw: a wooden floor, four pillars and a teapot) on my_lib,
// variation 2 of 3:
//   1  hw0_1_lighting                      my_lib + Lighting.hpp, the geometry written by hand (like hw0)
//   2  hw0_2_lighting_basic_shapes         THIS ONE: the same scene, every object a Shape of Basic_Shapes.hpp
//   3  hw0_3_lighting_basic_shapes_teapot  the same, and the teapot lit by the pillars too
//
// THE LIGHT: the four pillars ARE the lights. Each one is a box lamp: a point light of the pillar's color (red, green,
// blue, yellow) sits inside it, at its middle, and the box around it is drawn unlit, in that color, so it glows. The
// four lamps do not move. They light the floor. The teapot keeps the light hw0 gives it: hw0's orange directional
// light (light 0) and blue point light (light 1), and nothing else. That is the illumination variation 3 fixes: here
// the teapot ignores the four lamps that are right next to it.
// (Nothing in this lighting model casts shadows, so the light inside a box goes through its walls: the box is only
// the visible body of the lamp.)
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
#include "Basic_Shapes.hpp"
#include "Colors.hpp"
#include "Lighting.hpp"
#include "Mat4.hpp"
#include "Shading.hpp"
#include "Texture.hpp"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <exception>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>


// ---------------------------------------------------------------------------------------------------------------
// The scene of hw0. The world has z UP (the floor is the plane z = 0) and the camera looks from -y.
// ---------------------------------------------------------------------------------------------------------------
constexpr float PILLAR_WIDTH = 0.2f; // hw0: wd = 0.1 on each side
constexpr float PILLAR_HEIGHT = 0.5f;// hw0: ht
constexpr Vec3 PILLAR_PLACE[4] = { { -0.4f, -0.4f, 0.0f }, { 0.4f, -0.4f, 0.0f }, { 0.4f, 0.4f, 0.0f }, { -0.4f, 0.4f, 0.0f } };
constexpr Vec3 PILLAR_COLOR[4] = { colors::red, colors::lime, colors::blue, colors::yellow };// hw0's _cubecol
constexpr float LAMP_HEIGHT = PILLAR_HEIGHT / 2.0f;// the light is INSIDE its pillar, at its middle

// The lights. Their numbers are their places in lighting.lights.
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

// hw0 moves the teapot so that the middle of its height (y) and of its depth (z) is at the origin, a little lower.
void center_like_hw0(Mesh_Data &teapot)
{
  float min_y = std::numeric_limits<float>::max(), max_y = std::numeric_limits<float>::lowest();
  float min_z = std::numeric_limits<float>::max(), max_z = std::numeric_limits<float>::lowest();
  for (const Vertex &v : teapot.vertices) {
    min_y = std::min(min_y, v.pos.y);
    max_y = std::max(max_y, v.pos.y);
    min_z = std::min(min_z, v.pos.z);
    max_z = std::max(max_z, v.pos.z);
  }
  const Vec3 middle{ 0.0f, (min_y + max_y) / 2.0f - 0.02f, (min_z + max_z) / 2.0f };
  for (Vertex &v : teapot.vertices) { v.pos = v.pos - middle; }
}


// ---------------------------------------------------------------------------------------------------------------
// The state of the program (hw0's globals). Objects that own GPU objects are created with new in init().
// ---------------------------------------------------------------------------------------------------------------
Lit_Programs *programs_ptr;
Texture *wood_ptr;
Shape *floor_ptr;
Shape *pillar_ptrs[4];
Shape *teapot_ptr;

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
  floor_ptr = new Shape{ square_2d({ .side = 1.0f, .color = colors::white }) };// hw0's floor: 1 x 1, white, in z = 0
  floor_ptr->show_border = false;
  floor_ptr->material = { .specular_intensity = 0.1f };
  floor_ptr->receives = only_the_pillar_lamps();

  for (int i = 0; i < 4; ++i) {
    pillar_ptrs[i] = new Shape{ cube({ .x_length = PILLAR_WIDTH, .y_length = PILLAR_WIDTH, .z_length = PILLAR_HEIGHT,
                                       .colors = PILLAR_COLOR[i], .border_width = 1.0f }) };
    pillar_ptrs[i]->receives = only_the_pillar_lamps();
  }

  // The teapot: hw0's file, read by load_obj() into a triangle mesh with the file's normals. hw0 lights it with
  // diffuse = medium grey (its surface color here), specular = one, shininess = high (100).
  Mesh_Data teapot = load_obj(hw0_file("models/teapot.obj"), Color{ 0.5f, 0.5f, 0.5f });
  center_like_hw0(teapot);
  teapot_ptr = new Shape{ teapot };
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
    // cube() is centered on its origin; hw0's pillar stands on the floor: lift it half its height.
    pillar_ptrs[i]->draw(program, view_projection, mat4_translate(PILLAR_PLACE[i] + Vec3{ 0.0f, 0.0f, PILLAR_HEIGHT / 2.0f }));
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

  GLFWwindow *window = glfwCreateWindow({ .width = 700, .height = 700, .title = "hw0_2_lighting_basic_shapes" });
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
      glfwSetWindowTitle(window, ("hw0_2 | " + summary).c_str());
      std::cout << summary << std::endl;
      title_changed = false;
    }

    update(dt);
    display(window);
    glfwPollEvents();
  }

  delete teapot_ptr;
  for (Shape *pillar : pillar_ptrs) { delete pillar; }
  delete floor_ptr;
  delete wood_ptr;
  delete programs_ptr;
  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}
