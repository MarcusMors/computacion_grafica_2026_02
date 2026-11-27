#version 330 core
// FLAT SHADING (lecture 7), part 1 of 2: exactly gouraud_vertex.glsl, except one word: `flat`. A flat output is NOT
// blended: the whole triangle takes the color of one of its corners (the last one, OpenGL's "provoking vertex").
// So every triangle is one plain color, the old glShadeModel(GL_FLAT). On a sphere you see its facets.
// compute_lighting() and the light uniforms are in lighting.glsl, which the program pastes right after the line above.

layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec4 a_color;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in vec3 a_normal;

uniform mat4 u_mvp;
uniform mat4 u_model;

flat out vec4 v_lit_color;// NOT blended (the fragment shader must say `flat in` too)
out vec2 v_uv;

void main(void)
{
  vec3 world_position = vec3(u_model * vec4(a_pos, 1.0));
  vec3 world_normal = normalize(mat3(transpose(inverse(u_model))) * a_normal);

  v_lit_color = compute_lighting(world_position, world_normal, a_color);
  v_uv = a_uv;
  gl_Position = u_mvp * vec4(a_pos, 1.0);
}
