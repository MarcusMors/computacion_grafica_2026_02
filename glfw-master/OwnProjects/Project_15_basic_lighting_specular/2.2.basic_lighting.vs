#version 330 core
// Vertex shader of the orange cube. It runs once per vertex (36 times per frame).
// Besides placing the vertex on the screen (gl_Position) it hands two values to the fragment shader, where the
// lighting happens:
//   FragPos  where this vertex is in the WORLD (the lighting is computed in world space, where lightPos lives)
//   Normal   the direction the face looks at
// Between the two shaders the GPU interpolates both values across the triangle, so every pixel gets its own.
layout (location = 0) in vec3 aPos;// attribute 0 of the VAO: x, y, z
layout (location = 1) in vec3 aNormal;// attribute 1 of the VAO: nx, ny, nz

out vec3 FragPos;
out vec3 Normal;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
  FragPos = vec3(model * vec4(aPos, 1.0));// object space -> world space

  // NEW in 2.2: the normal matrix (the chapter's section "One last thing"). Project_14 had Normal = aNormal, right
  // only while model neither rotates nor scales the cube. This line is right for any model:
  //   mat3(...)            the normal is a direction, not a point, so moving (translating) must not affect it:
  //                        keep only the 3x3 rotation/scale part of model
  //   transpose(inverse()) with a scale that differs per axis, model * aNormal would tilt the normal off the surface;
  //                        the inverse-transpose undoes that (for pure rotations it equals mat3(model) itself)
  // Here model is still the identity, so the result is exactly aNormal and the picture does not change.
  // (inverse() per vertex is slow; real programs compute this matrix once on the CPU and send it as a uniform.)
  Normal = mat3(transpose(inverse(model))) * aNormal;

  gl_Position = projection * view * vec4(FragPos, 1.0);
}
