#version 330 core
// PHONG SHADING (lecture 7), part 2 of 2: the light is computed HERE, for every pixel, with the normal blended between
// the corners. The most accurate of the three: a highlight in the middle of a big triangle is still seen.
// compute_lighting() and the light uniforms are in lighting.glsl, which the program pastes right after the line above.

in vec4 v_color;
in vec2 v_uv;
in vec3 v_world_position;
in vec3 v_world_normal;

uniform bool u_textured;    // the shape has a picture (Shape::texture)
uniform sampler2D u_texture;// texture unit 0

out vec4 color;

void main(void)
{
  // The blended normal is a little shorter than 1 between the corners: normalize it again.
  vec4 lit = compute_lighting(v_world_position, normalize(v_world_normal), v_color);

  // A picture multiplies the lit color (old OpenGL's GL_MODULATE), the same in the three shading models.
  color = u_textured ? lit * texture(u_texture, v_uv) : lit;
}
