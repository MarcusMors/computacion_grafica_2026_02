#version 330 core
// GOURAUD SHADING (lecture 7), part 2 of 2: nothing to compute, the color was lit at the corners (gouraud_vertex.glsl)
// and arrives here already blended.

in vec4 v_lit_color;
in vec2 v_uv;

uniform bool u_textured;
uniform sampler2D u_texture;

out vec4 color;

void main(void)
{
  color = u_textured ? v_lit_color * texture(u_texture, v_uv) : v_lit_color;
}
