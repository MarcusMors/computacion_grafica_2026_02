#version 330 core
// Vertex shader of the lamp: the same cube, made small and moved to lightPos by the model matrix.
// It needs no normal: the lamp is not lit, it IS the light.
layout (location = 0) in vec3 aPos;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
  gl_Position = projection * view * model * vec4(aPos, 1.0);
}
