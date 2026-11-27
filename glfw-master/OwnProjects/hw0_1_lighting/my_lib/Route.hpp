#ifndef __ROUTE_HPP__
#define __ROUTE_HPP__

// ============================================================================
// Route.hpp — things that move along a path again and again, and animations made of steps one after another.
//
// THE IDEA: do not move an object by adding a little every frame (x_q1++ in display()). Keep the TIME, and compute
// where the object is FROM the time:
//
//     position = route.position_at(time);
//
// Then:
//   - the speed is in units per second, the same on a fast and a slow computer (time grows by dt, the seconds of
//     the frame; one "++" per frame is faster on a faster computer);
//   - "has it finished?" is a comparison of two numbers: time >= duration. A full turn of a lamp is
//     "seconds_per_turn have passed", not a check of where the lamp is;
//   - looping, pausing, restarting, playing backwards are changes to ONE number;
//   - nothing drifts: after 1000 loops the object is exactly on its route (adding 0.01 a million times is not).
//
// THE THREE PIECES
//   Route     straight lines through points, at a constant speed:  route.position_at(time)
//   Orbit     a circle around a center (a lamp going round):        orbit.position_at(time)
//   Timeline  steps one after another (a choreography):             timeline.step(), timeline.progress()
//
//     Route patrol{ .points = { { 0, 0, 0 }, { 2, 0, 0 }, { 2, 2, 0 } }, .seconds_per_leg = 1.5f };
//     Orbit lamp_path{ .center = { 0, 0, 0 }, .radius = 3.0f, .seconds_per_turn = 4.0f, .axis = Axis::Z };
//     Timeline show{ .step_seconds = { 1.0f, 4.0f, 1.0f } };      // go out, the lamp turns once, come back
//
//     float time = 0.0f;                         // in update(dt):  time += dt;  show.update(dt);
//     Vec3 a = patrol.position_at(time);         // loops forever: 0 -> 1 -> 2 -> 0 -> 1 ...
//     Vec3 b = lamp_path.position_at(time);      // round and round
//     if (show.step() == 1) { lamp = lamp_path.position_at(show.step_time()); }   // exactly one turn
//
// Nothing here owns GPU objects: they can be globals or constants.
// ============================================================================

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include "Mat4.hpp"// Vec3, Axis, mat4_rotate, transform_point, radians


// The point a fraction `t` of the way from a to b: t = 0 gives a, t = 1 gives b, t = 0.5 the middle.
// (GLSL calls it mix(), std::lerp does the same for one number.)
inline Vec3 mix(const Vec3 &a, const Vec3 &b, float t) { return a + (b - a) * t; }


// Straight lines through `points`, one after another, each leg (from one point to the next) in `seconds_per_leg`.
// To stay still for a while, repeat a point: { A, A, B } waits at A during one leg, then goes to B.
class Route
{
public:
  std::vector<Vec3> points;    // the stops, in order
  float seconds_per_leg = 1.0f;// how long each leg takes
  bool closed = true;          // true: after the last point it goes back to the first one, and round again (a loop).
                               //       Two points, closed: there and back, there and back...
                               // false: it goes once to the last point and stays there.

  int leg_count() const
  {
    const int n = static_cast<int>(points.size());
    return n < 2 ? 0 : (closed ? n : n - 1);
  }

  float duration() const { return static_cast<float>(leg_count()) * seconds_per_leg; }// one whole round

  // Where it is `time` seconds after it started at points[0].
  Vec3 position_at(float time) const
  {
    if (points.empty()) { return { 0.0f, 0.0f, 0.0f }; }
    if (leg_count() == 0 || seconds_per_leg <= 0.0f) { return points.front(); }

    float t;
    if (closed) {
      t = std::fmod(time, duration());// the time inside the current round
      if (t < 0.0f) { t += duration(); }
    } else {
      t = std::clamp(time, 0.0f, duration());
    }

    const int leg = std::min(static_cast<int>(t / seconds_per_leg), leg_count() - 1);
    const float progress = (t - static_cast<float>(leg) * seconds_per_leg) / seconds_per_leg;// 0 .. 1 inside the leg
    const Vec3 &from = points[leg];
    const Vec3 &to = points[(leg + 1) % points.size()];
    return mix(from, to, progress);
  }
};


// A circle around `center`, in the plane perpendicular to `axis`, one turn every `seconds_per_turn`.
// Counter-clockwise seen from the positive end of the axis (the right-hand rule of Mat4.hpp); a negative
// seconds_per_turn turns the other way.
class Orbit
{
public:
  Vec3 center{ 0.0f, 0.0f, 0.0f };
  float radius = 1.0f;
  float seconds_per_turn = 4.0f;
  Axis axis = Axis::Y;       // Axis::Y: around the vertical (in the floor's plane); Axis::Z: in the plane z = center.z
  float start_degrees = 0.0f;// where it is at time 0 (0 = on +X for the Y and Z axes, on +Y for the X axis)

  // The angle turned at `time`, in radians (it keeps growing: 2 pi = one turn, 4 pi = two turns...).
  float angle_at(float time) const
  {
    return radians(start_degrees) + 2.0f * std::numbers::pi_v<float> * time / seconds_per_turn;
  }

  Vec3 position_at(float time) const
  {
    const Vec3 start = (axis == Axis::X) ? Vec3{ 0.0f, radius, 0.0f } : Vec3{ radius, 0.0f, 0.0f };
    return center + transform_point(mat4_rotate(axis, angle_at(time)), start);
  }

  // How many whole turns are done at `time`.
  int turns_done(float time) const { return static_cast<int>(std::floor(time / std::abs(seconds_per_turn))); }
};


// Steps that happen one after another, each one for a number of seconds: a choreography.
//
//     Timeline show{ .step_seconds = { 1.0f, 4.0f, 1.0f } };
//     show.start();              // a key
//     show.update(dt);           // every frame
//     switch (show.step()) {     // -1 when it is not playing
//       case 0: offset = show.progress() * 2.0f; break;             // 0 -> 2 during the first second
//       case 1: lamp = orbit.position_at(show.step_time()); break;  // one whole turn in 4 seconds
//       case 2: offset = (1.0f - show.progress()) * 2.0f; break;    // 2 -> 0
//     }
// Give the steps names, so the switch reads well:  constexpr int SPREAD = 0, LAMP_TURN = 1, COME_BACK = 2;
class Timeline
{
public:
  std::vector<float> step_seconds;// how long each step lasts, in order
  bool repeat = false;            // true: after the last step, start again from the first (forever)

  float time = 0.0f;   // seconds since start()
  bool playing = false;

  void start()
  {
    time = 0.0f;
    playing = true;
  }
  void stop() { playing = false; }

  // Call once per frame. When the last step ends it stops (or starts again, with repeat).
  void update(float dt)
  {
    if (not playing) { return; }
    time += dt;
    if (time >= duration()) {
      if (repeat && duration() > 0.0f) {
        time = std::fmod(time, duration());
      } else {
        time = duration();
        playing = false;
      }
    }
  }

  float duration() const
  {
    float total = 0.0f;
    for (float seconds : step_seconds) { total += seconds; }
    return total;
  }

  // The step happening now: 0, 1, 2... or -1 if the timeline is not playing (not started yet, or finished).
  int step() const
  {
    if (not playing) { return -1; }
    float begin = 0.0f;
    for (int i = 0; i < static_cast<int>(step_seconds.size()); ++i) {
      if (time < begin + step_seconds[i]) { return i; }
      begin += step_seconds[i];
    }
    return -1;
  }

  // Seconds since the current step began (0 when not playing).
  float step_time() const
  {
    const int current = step();
    if (current < 0) { return 0.0f; }
    float begin = 0.0f;
    for (int i = 0; i < current; ++i) { begin += step_seconds[i]; }
    return time - begin;
  }

  // How far into the current step, 0 .. 1 (0 when not playing).
  float progress() const
  {
    const int current = step();
    if (current < 0 || step_seconds[current] <= 0.0f) { return 0.0f; }
    return step_time() / step_seconds[current];
  }
};

#endif// __ROUTE_HPP__
