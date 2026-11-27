#version 330 core
// FLAT SHADING (lecture 7), part 2 of 2: the one color of the triangle, lit at one corner (flat_vertex.glsl).

flat in vec4 v_lit_color;// `flat` here too: the same word on both sides, or the program does not link
in vec2 v_uv;

uniform bool u_textured;
uniform sampler2D u_texture;

out vec4 color;

void main(void)
{
  color = u_textured ? v_lit_color * texture(u_texture, v_uv) : v_lit_color;
}
