#version 330 core
// PHONG SHADING (lecture 7), part 1 of 2: this shader only carries the data to the pixels. The light is computed in
// phong_fragment.glsl, once per pixel.
//
// The four inputs are the four fields of Vertex (my_lib/Basic_Shapes.hpp): Shape sets vao.attribute(0, &Vertex::pos) ...
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec4 a_color; // r, g, b and alpha (0 = invisible, 1 = opaque)
layout(location = 2) in vec2 a_uv;    // where this corner is in a picture (only used if the shape has a texture)
layout(location = 3) in vec3 a_normal;// the direction the surface looks at, in the shape's own coordinates

uniform mat4 u_mvp;  // projection * view * model: takes a corner all the way to the screen
uniform mat4 u_model;// model alone: takes a corner (and its normal) to the WORLD, where the lights and the camera are

out vec4 v_color;
out vec2 v_uv;
out vec3 v_world_position;
out vec3 v_world_normal;
// The rasterizer blends these between the corners of the triangle, so every pixel gets its own.

void main(void)
{
  v_color = a_color;
  v_uv = a_uv;
  v_world_position = vec3(u_model * vec4(a_pos, 1.0));

  // A normal is a direction, not a point: it turns with the object but does not move with it. The "normal matrix"
  // transpose(inverse(model)) keeps it perpendicular to the surface even if the model stretches the object.
  v_world_normal = mat3(transpose(inverse(u_model))) * a_normal;

  gl_Position = u_mvp * vec4(a_pos, 1.0);
}
