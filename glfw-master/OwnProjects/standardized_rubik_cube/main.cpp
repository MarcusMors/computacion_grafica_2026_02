// standardized_rubik_cube: rubik_cube_004_lighting on the standardized library. The cube itself is rubik_cube.hpp
// (one class, Rubik_Cube, that any standardized project can include); this file is the scene, the light and the keys.
//
// What is new compared with rubik_cube_004_lighting:
//   - the shapes come from my_lib/Basic_Shapes.hpp and the light from the multi-light my_lib/Lighting.hpp
//     (the same files as standardized_shapes and standardized_moises_splits_the_ocean)
//   - the three shading models of lecture 7 (flat, Gouraud, Phong) and the lighting keys of Shading.hpp
//
// KEYS
//   x y z                 lock an axis
//   numpad 1 2 3          the negative, middle, positive layer of that axis, counter-clockwise
//   numpad 7 8 9          the same layers, clockwise
//   Space or 0            reset
//   arrows, W S           camera (around the cube, closer / away)
//   J L                   the light goes around the cube      I K   the light goes up / down
//   F1 F2 F3 F4           ambient, diffuse, specular, emission on / off
//   F5                    flat -> Gouraud -> Phong shading     F6    Blinn-Phong <-> Phong highlight
//   1                     the light on / off
//   Esc                   quit

#define GLAD_GL_IMPLEMENTATION
#include "_cpp.hpp"
#include "Buffers.hpp"
#include "Assets.hpp"
#include "Basic_Shapes.hpp"
#include "Colors.hpp"
#include "Lighting.hpp"
#include "Mat4.hpp"
#include "Shading.hpp"
#include "cube_camera.hpp"
#include "rubik_cube.hpp"
#include <GLFW/glfw3.h>
#include <exception>
#include <iostream>
#include <optional>
#include <string>


// Where the center of the cube is in the world. Any point works: try { 100, 50, 20 } or { -50, 17, 0 }.
constexpr Vec3 CUBE_CENTER{ 0.0f, 0.0f, 0.0f };

// false = the camera always looks at the cube and goes around it (arrows) and closer / away (W S).
// true  = a free fly camera: W A S D, Shift, Ctrl, arrows. It starts aimed at the cube.
constexpr bool FREE_CAMERA = false;

// The light of the scene (my_lib/Lighting.hpp): the same as rubik_cube_004_lighting, one lamp and an ambient light.
constexpr int LAMP = 0;
Lighting lighting{
  .ambient = { .color = colors::white, .intensity = 0.2f },
  .lights = { Light{ .position = CUBE_CENTER + Vec3{ 2.5f, 3.5f, 4.0f }, .color = colors::white, .intensity = 1.0f } },
};
// How the plastic shines: the color and strength of the highlight, and its size (bigger shininess = smaller dot).
constexpr Material PLASTIC_MATERIAL{ .specular = colors::white, .specular_intensity = 0.5f, .shininess = 32.0f };


Lit_Programs *programs_ptr;
Rubik_Cube *rubik_ptr;
Cube_Camera *camera_ptr;
Shape *light_marker_ptr;// a small sphere where the light is

std::optional<Axis> locked_axis;// set by the keys x, y, z
bool title_changed = true;


void init()
{
  programs_ptr = new Lit_Programs{};
  rubik_ptr = new Rubik_Cube{ CUBE_CENTER };
  rubik_ptr->set_material(PLASTIC_MATERIAL);

  // The camera starts 8.5 units from the center of the cube, aimed at it (the offset is (4.2, 4.1, 6.2)).
  camera_ptr = new Cube_Camera{ FREE_CAMERA, CUBE_CENTER, CUBE_CENTER + Vec3{ 4.2f, 4.1f, 6.2f } };

  light_marker_ptr = new Shape{ sphere({ .radius = 0.08f, .sectors = 16, .stacks = 8, .colors = lighting.lights[LAMP].color }) };
  light_marker_ptr->lit = false;// nothing lights the light
  light_marker_ptr->show_border = false;

  glEnable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

// J L: the light goes around the cube (about the vertical line through its center). I K: up / down. Held keys.
void move_light(GLFWwindow *window, float dt)
{
  Vec3 &position = lighting.lights[LAMP].position;
  const float turn = radians(60.0f) * dt;// 60 degrees per second
  const float climb = 3.0f * dt;         // 3 units per second

  if (glfwGetKey(window, GLFW_KEY_J) == GLFW_PRESS) {
    position = CUBE_CENTER + transform_point(mat4_rotate_y(-turn), position - CUBE_CENTER);
  }
  if (glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS) {
    position = CUBE_CENTER + transform_point(mat4_rotate_y(turn), position - CUBE_CENTER);
  }
  if (glfwGetKey(window, GLFW_KEY_I) == GLFW_PRESS) { position.y += climb; }
  if (glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS) { position.y -= climb; }
}

void display(GLFWwindow *window)
{
  int width{}, height{};
  glfwGetFramebufferSize(window, &width, &height);
  glViewport(0, 0, width, height);
  const float aspect = (height > 0) ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;

  glClearColor(0.12f, 0.12f, 0.14f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  const Mat4 view_projection = camera_ptr->projection(aspect) * camera_ptr->view();
  const Program &program = programs_ptr->current();
  lighting.send_to(program, camera_ptr->position);// every frame: the camera and the light may have moved

  rubik_ptr->draw(program, view_projection);
  if (lighting.lights[LAMP].on) {
    light_marker_ptr->draw(program, view_projection, mat4_translate(lighting.lights[LAMP].position));
  }

  glfwSwapBuffers(window);
}

void key_callback(GLFWwindow *window, int key, int, int action, int)
{
  if (action != GLFW_PRESS) { return; }// ignore releases and key-repeat

  if (handle_lighting_key(key, lighting, *programs_ptr)) {// F1..F6, 1 (Shading.hpp)
    title_changed = true;
    return;
  }

  const Axis axis = locked_axis.value_or(Axis::X);// only the numpad keys use it, and they check locked_axis below
  Move move;

  switch (key) {
    case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window, GLFW_TRUE); return;

    case GLFW_KEY_X: locked_axis = Axis::X; return;
    case GLFW_KEY_Y: locked_axis = Axis::Y; return;
    case GLFW_KEY_Z: locked_axis = Axis::Z; return;

    case GLFW_KEY_SPACE:
    case GLFW_KEY_0: rubik_ptr->reset(); return;

    // The row 1 2 3 turns counter-clockwise, the row 7 8 9 clockwise. The columns are the negative, middle, positive layer.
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
  rubik_ptr->push(move);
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
  glfwWindowHint(GLFW_SAMPLES, 4);

  GLFWwindow *window = glfwCreateWindow({ .width = 900, .height = 900, .title = "standardized_rubik_cube" });
  if (window == nullptr) {
    std::cerr << "Failed to create window" << std::endl;
    glfwTerminate();
    return -1;
  }
  glfwMakeContextCurrent(window);
  if (gladLoadGL(glfwGetProcAddress) == 0) { return -1; }

  glfwSetKeyCallback(window, key_callback);
  try {
    init();
  } catch (const std::exception &error) {
    std::cerr << "Error: " << error.what() << std::endl;
    glfwTerminate();
    return -1;
  }

  glfwSwapInterval(1);
  std::cout << "x y z: lock an axis    numpad 1 2 3: counter-clockwise (negative, middle, positive layer)\n"
            << "                       numpad 7 8 9: clockwise         (negative, middle, positive layer)\n"
            << "Space or 0: reset   Esc: quit\n"
            << "J L: the light goes around the cube   I K: the light goes up / down\n"
            << "F1 F2 F3 F4: ambient diffuse specular emission   F5: flat / Gouraud / Phong   F6: highlight   1: light\n"
            << (FREE_CAMERA ? "Free camera: W A S D Shift Ctrl move, arrows turn the head"
                            : "Camera on the cube: arrows go around it, W S closer / away")
            << std::endl;

  double previous_time = glfwGetTime();
  while (not glfwWindowShouldClose(window)) {
    const double current_time = glfwGetTime();
    float dt = static_cast<float>(current_time - previous_time);
    previous_time = current_time;
    if (dt > 0.05f) { dt = 0.05f; }// after a long pause (window dragged...) do not skip the animation

    if (title_changed) {
      const std::string summary = lighting_summary(lighting, *programs_ptr);
      glfwSetWindowTitle(window, ("standardized_rubik_cube | " + summary).c_str());
      std::cout << summary << std::endl;
      title_changed = false;
    }

    camera_ptr->update(window, dt);
    move_light(window, dt);
    rubik_ptr->update(dt);
    display(window);
    glfwPollEvents();// key_callback() is invoked from HERE
  }

  delete light_marker_ptr;
  delete camera_ptr;
  delete rubik_ptr;
  delete programs_ptr;
  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}
