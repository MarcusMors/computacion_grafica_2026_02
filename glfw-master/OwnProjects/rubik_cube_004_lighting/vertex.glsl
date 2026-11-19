#version 330 core

// location 0 connects to: vao.attribute(0, &Vertex::pos);
// location 1 connects to: vao.attribute(1, &Vertex::color);
// (location 2, the uv, is also sent by simple_shapes.hpp; this shader does not use it.)
// location 3 connects to: vao.attribute(3, &Vertex::normal);   NEW for the lighting
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec4 a_color; // r, g, b and ALPHA (0 = invisible, 1 = opaque)
layout(location = 3) in vec3 a_normal;// the direction the face looks at, in the shape's own coordinates

// Set by Shape::draw() (simple_shapes.hpp):
uniform mat4 u_mvp;  // projection * view * model: takes a corner all the way to the screen
uniform mat4 u_model;// model alone: takes a corner (and its normal) to the WORLD, where the light and the camera are

out vec4 v_color;         // the sticker color (the "surface color" of the lighting)
out vec3 v_world_position;// where this corner is in the world
out vec3 v_world_normal;  // the direction its face looks at, in the world
// The rasterizer interpolates the three across the triangle, so the fragment shader gets them for every pixel.

void main(void)
{
  v_color = a_color;
  v_world_position = vec3(u_model * vec4(a_pos, 1.0));

  // The normal is a direction, not a point: it must turn with the cubie but not move with it. The "normal matrix"
  // (LearnOpenGL, Basic Lighting) does that for any model matrix. Here the model only turns and moves the cubies, and
  // then this is the same as mat3(u_model); the long form keeps the lighting right if a project also scales them
  // (like rubik_cube_deformed). inverse() for each corner is slow in general, but here it is 26 small boxes.
  v_world_normal = mat3(transpose(inverse(u_model))) * a_normal;

  gl_Position = u_mvp * vec4(a_pos, 1.0);
}
