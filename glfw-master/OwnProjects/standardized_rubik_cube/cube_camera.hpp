#ifndef __CUBE_CAMERA_HPP__
#define __CUBE_CAMERA_HPP__

// ============================================================================
// cube_camera.hpp — my_lib's Camera with ONE extra choice: free or fixed on the cube.
//
//     Cube_Camera camera{ false, cube_center, cube_center + Vec3{ 4, 4, 6 } };   // fixed: always looks at the cube
//     Cube_Camera camera{ true,  cube_center, cube_center + Vec3{ 4, 4, 6 } };   // free: a fly camera
//
//     camera.update(window, dt);                                  // once per frame
//     Mat4 vp = camera.projection(aspect) * camera.view();        // as always
//
//   free_camera = false   The camera ALWAYS looks at `target` and keeps its distance. The arrow keys go around the
//                         target, W / S come closer / go away. The target does not have to be the origin.
//   free_camera = true    Exactly my_lib's Camera::process_keyboard: W A S D move, Shift / Ctrl up / down, arrows turn
//                         the head. The camera starts aimed at the target and from then on it is free.
//
// free_camera is a plain public bool: change it whenever you like (for example from a key).
// Everything else (position, yaw_deg, pitch_deg, fov_y_deg, view(), projection()...) is inherited unchanged.
// ============================================================================

#include <algorithm>
#include <cmath>

#include "Camera.hpp"

class Cube_Camera : public Camera
{
public:
  bool free_camera;
  Vec3 target;// the point it looks at when it is not free (the center of the cube)

  Cube_Camera(bool free_camera, Vec3 target, Vec3 start_position) : free_camera{ free_camera }, target{ target }
  {
    position = start_position;
    far_plane = 1000.0f;// the cube may be far from the origin
    look_at(target);
  }

  // Turn the camera (without moving it) so that it looks at `point`. Yaw and pitch are what Camera::front() uses.
  void look_at(const Vec3 &point)
  {
    const Vec3 d = normalize(point - position);
    yaw_deg = degrees(std::atan2(d.z, d.x));
    pitch_deg = degrees(std::asin(d.y));
  }

  void update(GLFWwindow *window, float dt)
  {
    if (free_camera) {
      process_keyboard(window, dt);
      return;
    }

    float distance = length(position - target);
    const float turn = turn_speed_deg * dt;

    // The arrows turn the view direction; the camera is then put back at the same distance, in front of the target.
    if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) { yaw_deg -= turn; }
    if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) { yaw_deg += turn; }
    if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) { pitch_deg += turn; }
    if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) { pitch_deg -= turn; }
    pitch_deg = std::clamp(pitch_deg, -MAX_PITCH_DEG, MAX_PITCH_DEG);

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) { distance -= move_speed * dt; }
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) { distance += move_speed * dt; }
    distance = std::max(distance, 1.0f);

    position = target - front() * distance;
  }
};

#endif// __CUBE_CAMERA_HPP__
