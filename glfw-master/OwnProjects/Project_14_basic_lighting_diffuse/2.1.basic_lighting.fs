#version 330 core
// Fragment shader of the orange cube. It runs once per pixel ("fragment") of the cube and decides its color.
// Lighting = ambient + diffuse (Lambert). Phong adds a third part, specular, in the next section of the chapter.
// README.md works through these lines with numbers.
out vec4 FragColor;

in vec3 Normal;// direction the surface looks at, here (interpolated from the vertices)
in vec3 FragPos;// position of this pixel in the world (interpolated from the vertices)

uniform vec3 lightPos;// where the lamp is, world coordinates
uniform vec3 lightColor;// (1, 1, 1) = white light
uniform vec3 objectColor;// (1, 0.5, 0.31) = the fraction of red, green and blue the cube reflects: orange

void main()
{
  // ambient: a small constant amount of light, so the faces the lamp cannot reach are not pure black.
  // It stands in for the light that bounces around a room (computing that for real is global illumination).
  float ambientStrength = 0.1;
  vec3 ambient = ambientStrength * lightColor;

  // diffuse (Lambert's cosine law): the more directly a surface faces the light, the more light it receives.
  //   dot(norm, lightDir) = |norm| * |lightDir| * cos(angle) = cos(angle), because both vectors have length 1
  //   facing the lamp: angle 0 -> 1 (full light)   edge-on: 90 degrees -> 0   facing away: negative -> max() makes it 0
  vec3 norm = normalize(Normal);// interpolation can shorten it: make it length 1 again
  vec3 lightDir = normalize(lightPos - FragPos);// from this pixel TOWARDS the lamp
  float diff = max(dot(norm, lightDir), 0.0);
  vec3 diffuse = diff * lightColor;

  // the light that arrives (ambient + diffuse), times what the cube reflects, channel by channel (r*r, g*g, b*b)
  vec3 result = (ambient + diffuse) * objectColor;
  FragColor = vec4(result, 1.0);
}
