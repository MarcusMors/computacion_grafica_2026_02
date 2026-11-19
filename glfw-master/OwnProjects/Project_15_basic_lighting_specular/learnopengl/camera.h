// ============================================================
// learnopengl/camera.h - from LearnOpenGL (includes/learnopengl/camera.h)
//   (c) Joey de Vries, https://learnopengl.com - CC BY-NC 4.0
//
// A "fly" camera: a position plus two angles, yaw (turn left / right) and pitch (look up / down). From the angles it
// computes where it looks (Front) and from that the view matrix. Explained in
// https://learnopengl.com/Getting-started/Camera
//
// Changes from the original:
//   - enum class Camera_Movement: written Camera_Movement::FORWARD, so FORWARD / LEFT / ... do not become global names
//   - constexpr default values, GetViewMatrix() is const, std::clamp for the limits, std::cos / std::sin
//   - no glad include (nothing here calls OpenGL), so the GLboolean parameter became a plain bool
// ============================================================
#ifndef CAMERA_H
#define CAMERA_H

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

// Defines several possible options for camera movement. Used as abstraction to stay away from window-system specific
// input methods
enum class Camera_Movement { FORWARD, BACKWARD, LEFT, RIGHT };

// Default camera values
constexpr float YAW = -90.0f;// -90 degrees: the camera starts looking down -z, towards the origin
constexpr float PITCH = 0.0f;
constexpr float SPEED = 2.5f;// world units per second
constexpr float SENSITIVITY = 0.1f;// degrees per pixel of mouse movement
constexpr float ZOOM = 45.0f;// vertical field of view, in degrees


// An abstract camera class that processes input and calculates the corresponding Euler Angles, Vectors and Matrices
// for use in OpenGL
class Camera
{
public:
  // camera Attributes
  glm::vec3 Position;
  glm::vec3 Front;
  glm::vec3 Up;
  glm::vec3 Right;
  glm::vec3 WorldUp;
  // euler Angles
  float Yaw;
  float Pitch;
  // camera options
  float MovementSpeed;
  float MouseSensitivity;
  float Zoom;

  // constructor with vectors
  Camera(glm::vec3 position = glm::vec3(0.0f, 0.0f, 0.0f),
    glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f),
    float yaw = YAW,
    float pitch = PITCH)
    : Position(position)
    , Front(glm::vec3(0.0f, 0.0f, -1.0f))
    , WorldUp(up)
    , Yaw(yaw)
    , Pitch(pitch)
    , MovementSpeed(SPEED)
    , MouseSensitivity(SENSITIVITY)
    , Zoom(ZOOM)
  {
    updateCameraVectors();
  }
  // constructor with scalar values
  Camera(float posX, float posY, float posZ, float upX, float upY, float upZ, float yaw, float pitch)
    : Camera(glm::vec3(posX, posY, posZ), glm::vec3(upX, upY, upZ), yaw, pitch)
  {}

  // returns the view matrix calculated using Euler Angles and the LookAt Matrix
  glm::mat4 GetViewMatrix() const { return glm::lookAt(Position, Position + Front, Up); }

  // processes input received from any keyboard-like input system. Accepts input parameter in the form of camera
  // defined ENUM (to abstract it from windowing systems)
  void ProcessKeyboard(Camera_Movement direction, float deltaTime)
  {
    const float velocity = MovementSpeed * deltaTime;
    if (direction == Camera_Movement::FORWARD) { Position += Front * velocity; }
    if (direction == Camera_Movement::BACKWARD) { Position -= Front * velocity; }
    if (direction == Camera_Movement::LEFT) { Position -= Right * velocity; }
    if (direction == Camera_Movement::RIGHT) { Position += Right * velocity; }
  }

  // processes input received from a mouse input system. Expects the offset value in both the x and y direction.
  void ProcessMouseMovement(float xoffset, float yoffset, bool constrainPitch = true)
  {
    xoffset *= MouseSensitivity;
    yoffset *= MouseSensitivity;

    Yaw += xoffset;
    Pitch += yoffset;

    // make sure that when pitch is out of bounds, screen doesn't get flipped
    if (constrainPitch) { Pitch = std::clamp(Pitch, -89.0f, 89.0f); }

    // update Front, Right and Up Vectors using the updated Euler angles
    updateCameraVectors();
  }

  // processes input received from a mouse scroll-wheel event. Only requires input on the vertical wheel-axis
  void ProcessMouseScroll(float yoffset)
  {
    Zoom -= yoffset;
    Zoom = std::clamp(Zoom, 1.0f, 45.0f);
  }

private:
  // calculates the front vector from the Camera's (updated) Euler Angles
  void updateCameraVectors()
  {
    // calculate the new Front vector
    const glm::vec3 front(std::cos(glm::radians(Yaw)) * std::cos(glm::radians(Pitch)),
      std::sin(glm::radians(Pitch)),
      std::sin(glm::radians(Yaw)) * std::cos(glm::radians(Pitch)));
    Front = glm::normalize(front);
    // also re-calculate the Right and Up vector
    // normalize the vectors, because their length gets closer to 0 the more you look up or down which results in
    // slower movement.
    Right = glm::normalize(glm::cross(Front, WorldUp));
    Up = glm::normalize(glm::cross(Right, Front));
  }
};
#endif
