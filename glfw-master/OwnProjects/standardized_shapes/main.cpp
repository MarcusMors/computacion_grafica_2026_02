// standardized_shapes: the home of the standardized library (my_lib/Basic_Shapes.hpp, Lighting.hpp, Shading.hpp,
// Route.hpp) and a scene that shows every piece of it. The other standardized_* projects carry a copy of my_lib/ and
// of the *.glsl files of this folder. README.md explains how to use each lighting case of lecture 7.
//
// THE SCENE (y is up)
//   the floor          a big square, lit by everything (Phong shading shows the pool of the flashlight on it)
//   the middle         control_2 of the course, redone with Route.hpp: a cubelet, two spheres and two pyramids at the
//                      same point. J plays it: they go out to their quadrants, the white lamp turns ONE full circle
//                      around them, they come back. K: repeat it forever.
//   the back row       one object per lighting case, from left to right:
//     pyramid            everything from every light (the default)
//     faceted sphere     everything EXCEPT the sun                              Receives::all_but(SUN)
//     white ball         ONLY the red bulb                                      Receives::only(RED_BULB)
//     cylinder           ambient of the scene, diffuse from the red bulb, specular from the blue bulb
//     gold ball          metal: its highlight is gold, not white                Material{ .metal = true }
//     disc, square, triangle (2D)   the disc glows by itself                   Material{ .emission = ... }
//   the lights         0 the sun (directional), 1 a red bulb going back and forth (a Route),
//                      2 a blue bulb going round the scene (an Orbit), 3 a flashlight from above (spot),
//                      4 the white lamp of control_2 (it moves only while J plays).
//                      Small spheres show where the bulbs are (they are not lit: they ARE the light).
//
// KEYS
//   arrows, W S        camera: around the scene, closer / away
//   F1 F2 F3 F4        ambient, diffuse, specular, emission on / off      F5  flat -> Gouraud -> Phong shading
//   F6                 highlight: Blinn-Phong (N.H) <-> Phong (R.E)        1 .. 5  light 0 .. 4 on / off
//   P                  the back row: the examples above <-> everything receives everything
//   L                  the flashlight in your hand (it follows the camera) <-> back on its pole
//   J                  play control_2 once         K  repeat it forever on / off
//   Esc                quit
// The window title shows the state of the lighting.

#define GLAD_GL_IMPLEMENTATION
#include "_cpp.hpp"
#include "Buffers.hpp"
#include "Assets.hpp"
#include "Basic_Shapes.hpp"
#include "Colors.hpp"
#include "Lighting.hpp"
#include "Mat4.hpp"
#include "Route.hpp"
#include "Shading.hpp"
#include "cube_camera.hpp"
#include <GLFW/glfw3.h>
#include <cmath>
#include <exception>
#include <iostream>
#include <string>


// ---------------------------------------------------------------------------------------------------------------
// The lights. Their numbers are their places in lighting.lights: give them names and use the names everywhere.
// ---------------------------------------------------------------------------------------------------------------
constexpr int SUN = 0;
constexpr int RED_BULB = 1;
constexpr int BLUE_BULB = 2;
constexpr int FLASHLIGHT = 3;
constexpr int CONTROL_2_LAMP = 4;

constexpr float FLOOR_Y = -1.5f;
constexpr Vec3 MIDDLE{ 0.0f, 1.2f, 2.5f };// where the control_2 group is (in front of the back row)
constexpr float BACK_ROW_Z = -6.0f;
constexpr Vec3 FLASHLIGHT_POLE{ 0.0f, 6.0f, BACK_ROW_Z };// where the flashlight hangs when it is not in your hand

Lighting lighting{
  .ambient = { .color = colors::white, .intensity = 0.15f },
  .lights = {
    // the sun: parallel rays from up, left and front. No position, no fading.
    Light{ .type = Light_Type::DIRECTIONAL, .position = { -0.5f, 1.0f, 0.6f }, .color = { 1.0f, 0.95f, 0.85f },
           .intensity = 0.35f },
    // two bulbs that fade with the distance (quadratic: like a real bulb). Their positions are set every frame.
    Light{ .color = colors::red, .intensity = 1.5f, .quadratic_attenuation = 0.03f },
    Light{ .color = { 0.3f, 0.5f, 1.0f }, .intensity = 1.5f, .quadratic_attenuation = 0.02f },
    // a flashlight above the back row, pointing down: a cone of 25 degrees, brighter at its center.
    Light{ .type = Light_Type::SPOT, .position = FLASHLIGHT_POLE, .color = colors::white, .intensity = 0.9f,
           .spot_direction = { 0.0f, -1.0f, 0.0f }, .spot_cutoff_degrees = 25.0f, .spot_exponent = 8.0f },
    // the lamp of control_2
    Light{ .position = MIDDLE + Vec3{ 2.6f, 0.0f, 0.0f }, .color = { 1.0f, 0.95f, 0.8f }, .intensity = 0.8f,
           .quadratic_attenuation = 0.05f },
  },
};

// The two bulbs move all the time, in a loop (Route.hpp): `time` grows by dt, their place is computed from it.
const Route red_bulb_route{ .points = { { -7.0f, 2.5f, -3.5f }, { 7.0f, 2.5f, -3.5f } }, .seconds_per_leg = 4.0f };// there and back
const Orbit blue_bulb_orbit{ .center = { 0.0f, 2.0f, -1.0f }, .radius = 8.0f, .seconds_per_turn = 12.0f, .axis = Axis::Y };

// control_2: three steps. The lamp's step lasts exactly one turn of its orbit, so "one full turn" needs no check.
constexpr int SPREAD = 0;
constexpr int LAMP_TURN = 1;
constexpr int COME_BACK = 2;
constexpr float SPREAD_DISTANCE = 1.6f;// how far each object goes along x and along y
Timeline control_2{ .step_seconds = { 1.5f, 4.0f, 1.5f } };
const Orbit control_2_lamp_orbit{ .center = MIDDLE, .radius = 2.6f, .seconds_per_turn = 4.0f, .axis = Axis::Z };


// ---------------------------------------------------------------------------------------------------------------
// The state of the program. Objects that own GPU objects are created with new in init() (the context must exist).
// ---------------------------------------------------------------------------------------------------------------
Lit_Programs *programs_ptr;
Cube_Camera *camera_ptr;

Shape *floor_ptr;
Shape *cubelet_ptr;
Shape *sphere_1_ptr, *sphere_2_ptr;
Shape *pyramid_1_ptr, *pyramid_2_ptr;

Shape *row_pyramid_ptr, *faceted_sphere_ptr, *white_ball_ptr, *cylinder_ptr, *gold_ball_ptr;
Shape *disc_ptr, *square_ptr, *triangle_ptr;

Shape *bulb_markers[MAX_LIGHTS] = {};// a small sphere in the color of each bulb (none for the sun)

float elapsed_time = 0.0f;   // seconds since the start: what moves the bulbs
bool examples_on = true;     // P
bool flashlight_in_hand = false;// L
bool title_changed = true;   // the window title is rewritten when the lighting changes


// The per-object lighting of the back row (P switches between this and "everything").
void set_back_row_receives(bool examples)
{
  if (not examples) {
    for (Shape *shape : { row_pyramid_ptr, faceted_sphere_ptr, white_ball_ptr, cylinder_ptr, gold_ball_ptr }) {
      shape->receives = Receives::everything();
    }
    return;
  }
  row_pyramid_ptr->receives = Receives::everything();
  faceted_sphere_ptr->receives = Receives::all_but(SUN);// "everything except this light"
  white_ball_ptr->receives = Receives::only(RED_BULB);  // "only this light"

  // "the ambient light, but the diffuse from this light and the specular from that other light"
  cylinder_ptr->receives = Receives::nothing();
  cylinder_ptr->receives.scene_ambient = 1.0f;
  cylinder_ptr->receives.from[RED_BULB].diffuse = 1.0f;
  cylinder_ptr->receives.from[BLUE_BULB].specular = 1.0f;

  gold_ball_ptr->receives = Receives::everything();
}


void init()
{
  programs_ptr = new Lit_Programs{};// reads lighting.glsl and the six shader files (see Shading.hpp)
  camera_ptr = new Cube_Camera{ false, Vec3{ 0.0f, 0.5f, -2.0f }, Vec3{ 0.0f, 7.0f, 14.0f } };
  camera_ptr->far_plane = 200.0f;

  floor_ptr = new Shape{ square_2d({ .side = 24.0f, .color = colors::grey }) };
  floor_ptr->show_border = false;
  floor_ptr->material = { .specular_intensity = 0.1f, .shininess = 16.0f };

  // control_2: one cubelet with stickers, two spheres and two pyramids, all at MIDDLE when they rest.
  cubelet_ptr = new Shape{ cube({ .colors = { colors::red, colors::orange, colors::white, colors::yellow, colors::green, colors::blue },
                                  .border_width = 3.0f }) };
  sphere_1_ptr = new Shape{ sphere({ .radius = 0.45f, .colors = colors::yellow, .smooth = true }) };
  sphere_2_ptr = new Shape{ sphere({ .radius = 0.45f, .colors = colors::yellow, .smooth = true }) };
  sphere_1_ptr->show_border = sphere_2_ptr->show_border = false;
  pyramid_1_ptr = new Shape{ pyramid({ .base = 5, .colors = { colors::red, colors::blue, colors::green }, .radius = 0.5f, .height = 0.9f }) };
  pyramid_2_ptr = new Shape{ pyramid({ .base = 5, .colors = { colors::red, colors::blue, colors::green }, .radius = 0.5f, .height = 0.9f }) };

  // The back row: one object per lighting case.
  row_pyramid_ptr = new Shape{ pyramid({ .base = 4, .colors = { colors::crimson, colors::royal_blue }, .radius = 0.9f, .height = 1.6f }) };
  faceted_sphere_ptr = new Shape{ sphere({ .radius = 0.9f, .sectors = 16, .stacks = 8, .colors = colors::sky_blue }) };
  white_ball_ptr = new Shape{ sphere({ .radius = 0.9f, .sectors = 48, .stacks = 24, .colors = colors::white, .smooth = true }) };
  white_ball_ptr->show_border = false;
  cylinder_ptr = new Shape{ cylinder({ .radius = 0.7f, .height = 1.8f, .sides = 40, .cap_color = colors::white, .colors = colors::white }) };
  cylinder_ptr->show_border = false;
  cylinder_ptr->material = { .specular_intensity = 1.0f, .shininess = 48.0f };
  gold_ball_ptr = new Shape{ sphere({ .radius = 0.9f, .sectors = 48, .stacks = 24, .colors = colors::gold, .smooth = true }) };
  gold_ball_ptr->show_border = false;
  gold_ball_ptr->material = { .specular_intensity = 1.0f, .shininess = 64.0f, .metal = true };

  disc_ptr = new Shape{ circle_2d({ .radius = 0.5f, .color = colors::dark_grey }) };
  disc_ptr->material = { .emission = { 0.95f, 0.45f, 0.05f } };// a dark grey disc that glows orange: F4 switches the glow off
  square_ptr = new Shape{ square_2d({ .side = 0.9f, .color = colors::teal }) };
  triangle_ptr = new Shape{ triangle_2d({ .base = 1.0f, .height = 0.9f, .color = colors::violet }) };

  set_back_row_receives(examples_on);

  for (int i : { RED_BULB, BLUE_BULB, FLASHLIGHT, CONTROL_2_LAMP }) {
    bulb_markers[i] = new Shape{ sphere({ .radius = 0.12f, .sectors = 12, .stacks = 6, .colors = lighting.lights[i].color }) };
    bulb_markers[i]->lit = false;// its plain color: nothing lights a light
    bulb_markers[i]->show_border = false;
  }

  glEnable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}


// Everything that moves, computed from the time (Route.hpp): no "++" per frame, no flags.
void update(float dt)
{
  elapsed_time += dt;
  control_2.update(dt);

  lighting.lights[RED_BULB].position = red_bulb_route.position_at(elapsed_time);
  lighting.lights[BLUE_BULB].position = blue_bulb_orbit.position_at(elapsed_time);

  // The lamp of control_2 turns only during its step; the step lasts one turn, so it ends where it started.
  lighting.lights[CONTROL_2_LAMP].position =
    control_2_lamp_orbit.position_at(control_2.step() == LAMP_TURN ? control_2.step_time() : 0.0f);

  // The flashlight: on its pole, or in your hand (a light "attached to the camera", lecture 7).
  Light &flashlight = lighting.lights[FLASHLIGHT];
  if (flashlight_in_hand) {
    flashlight.position = camera_ptr->position;
    flashlight.spot_direction = camera_ptr->front();
  } else {
    flashlight.position = FLASHLIGHT_POLE;
    flashlight.spot_direction = { 0.0f, -1.0f, 0.0f };
  }
}

// How far out the control_2 objects are: 0 = all at MIDDLE, 1 = each in its quadrant.
float control_2_spread()
{
  switch (control_2.step()) {
    case SPREAD: return control_2.progress();
    case LAMP_TURN: return 1.0f;
    case COME_BACK: return 1.0f - control_2.progress();
    default: return 0.0f;// not playing
  }
}

void display(GLFWwindow *window)
{
  int width{}, height{};
  glfwGetFramebufferSize(window, &width, &height);
  glViewport(0, 0, width, height);
  const float aspect = (height > 0) ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;

  glClearColor(0.05f, 0.05f, 0.08f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  const Mat4 view_projection = camera_ptr->projection(aspect) * camera_ptr->view();
  const Program &program = programs_ptr->current();// flat, Gouraud or Phong (F5)
  lighting.send_to(program, camera_ptr->position);

  floor_ptr->draw(program, view_projection, mat4_translate({ 0.0f, FLOOR_Y, 0.0f }) * mat4_rotate_x(radians(-90.0f)));

  // control_2 (in the plane z = MIDDLE.z): sphere 1 goes to -x +y, sphere 2 to +x -y, pyramid 1 to +x +y, pyramid 2 to -x -y.
  const float out = SPREAD_DISTANCE * control_2_spread();
  cubelet_ptr->draw(program, view_projection, mat4_translate(MIDDLE));
  sphere_1_ptr->draw(program, view_projection, mat4_translate(MIDDLE + Vec3{ -out, out, 0.0f }));
  sphere_2_ptr->draw(program, view_projection, mat4_translate(MIDDLE + Vec3{ out, -out, 0.0f }));
  pyramid_1_ptr->draw(program, view_projection, mat4_translate(MIDDLE + Vec3{ out, out, 0.0f }));
  pyramid_2_ptr->draw(program, view_projection, mat4_translate(MIDDLE + Vec3{ -out, -out, 0.0f }));

  // The back row, slowly turning so the light moves over their faces.
  const Mat4 spin = mat4_rotate_y(radians(20.0f * elapsed_time));
  auto row = [&](float x, float y = 0.0f) { return mat4_translate({ x, y, BACK_ROW_Z }); };
  row_pyramid_ptr->draw(program, view_projection, row(-7.2f) * spin);
  faceted_sphere_ptr->draw(program, view_projection, row(-4.8f) * spin);
  white_ball_ptr->draw(program, view_projection, row(-2.4f));
  cylinder_ptr->draw(program, view_projection, row(0.0f));
  gold_ball_ptr->draw(program, view_projection, row(2.4f));
  disc_ptr->draw(program, view_projection, row(4.8f, 1.2f));
  square_ptr->draw(program, view_projection, row(4.8f, 0.0f));
  triangle_ptr->draw(program, view_projection, row(4.8f, -1.1f));

  // Where the bulbs are: small spheres in their colors, not lit. (The sun has no place; the flashlight in your hand
  // would be inside the camera.)
  for (int i : { RED_BULB, BLUE_BULB, FLASHLIGHT, CONTROL_2_LAMP }) {
    const Light &light = lighting.lights[i];
    if (not light.on || (i == FLASHLIGHT && flashlight_in_hand)) { continue; }
    bulb_markers[i]->draw(program, view_projection, mat4_translate(light.position));
  }

  glfwSwapBuffers(window);
}

void key_callback(GLFWwindow *window, int key, int, int action, int)
{
  if (action != GLFW_PRESS) { return; }

  if (handle_lighting_key(key, lighting, *programs_ptr)) {// F1..F6, 1..8 (Shading.hpp)
    title_changed = true;
    return;
  }
  switch (key) {
    case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window, GLFW_TRUE); break;
    case GLFW_KEY_P:
      examples_on = not examples_on;
      set_back_row_receives(examples_on);
      std::cout << (examples_on ? "back row: the per-object examples" : "back row: everything receives everything") << std::endl;
      break;
    case GLFW_KEY_L: flashlight_in_hand = not flashlight_in_hand; break;
    case GLFW_KEY_J: control_2.start(); break;
    case GLFW_KEY_K:
      control_2.repeat = not control_2.repeat;
      if (control_2.repeat && not control_2.playing) { control_2.start(); }
      std::cout << "control_2 repeat: " << (control_2.repeat ? "on" : "off") << std::endl;
      break;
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
  glfwWindowHint(GLFW_SAMPLES, 4);

  GLFWwindow *window = glfwCreateWindow({ .width = 1280, .height = 760, .title = "standardized_shapes" });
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
  } catch (const std::exception &error) {// a shader file that is not found or does not compile: say which
    std::cerr << "Error: " << error.what() << std::endl;
    glfwTerminate();
    return -1;
  }

  glfwSwapInterval(1);
  std::cout << "arrows, W S: camera    F1 F2 F3 F4: ambient diffuse specular emission    F5: flat / Gouraud / Phong\n"
            << "F6: Blinn-Phong / Phong highlight    1..5: lights on / off (0 sun, 1 red, 2 blue, 3 flashlight, 4 lamp)\n"
            << "P: per-object examples on / off    L: flashlight in your hand    J: play control_2    K: repeat it\n"
            << "Back row, left to right: everything | all but the sun | only the red bulb |\n"
            << "  ambient + red diffuse + blue specular | gold metal | glowing disc (emission), square, triangle"
            << std::endl;

  double previous_time = glfwGetTime();
  while (not glfwWindowShouldClose(window)) {
    const double current_time = glfwGetTime();
    float dt = static_cast<float>(current_time - previous_time);
    previous_time = current_time;
    if (dt > 0.05f) { dt = 0.05f; }

    if (title_changed) {
      const std::string summary = lighting_summary(lighting, *programs_ptr);
      glfwSetWindowTitle(window, ("standardized_shapes | " + summary).c_str());
      std::cout << summary << std::endl;
      title_changed = false;
    }

    camera_ptr->update(window, dt);
    update(dt);
    display(window);
    glfwPollEvents();
  }

  for (Shape *marker : bulb_markers) { delete marker; }// delete of a nullptr does nothing
  delete triangle_ptr;
  delete square_ptr;
  delete disc_ptr;
  delete gold_ball_ptr;
  delete cylinder_ptr;
  delete white_ball_ptr;
  delete faceted_sphere_ptr;
  delete row_pyramid_ptr;
  delete pyramid_2_ptr;
  delete pyramid_1_ptr;
  delete sphere_2_ptr;
  delete sphere_1_ptr;
  delete cubelet_ptr;
  delete floor_ptr;
  delete camera_ptr;
  delete programs_ptr;
  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}
