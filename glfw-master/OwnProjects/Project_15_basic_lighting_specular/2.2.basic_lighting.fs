#version 330 core
// Fragment shader of the orange cube. It runs once per pixel ("fragment") of the cube and decides its color.
// Lighting = the Phong reflection model: ambient + diffuse (Lambert) + specular. Compared with Project_14 the new
// lines are the viewPos uniform and the "specular" block (look for "NEW in 2.2").
// README.md works through the specular lines with numbers.
out vec4 FragColor;

in vec3 Normal;// direction the surface looks at, here (interpolated from the vertices)
in vec3 FragPos;// position of this pixel in the world (interpolated from the vertices)

uniform vec3 lightPos;// where the lamp is, world coordinates
uniform vec3 viewPos;// NEW in 2.2: where the camera is, world coordinates (camera.Position)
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

  // NEW in 2.2 - specular: the shiny highlight, the light's mirror reflection seen by the eye.
  //   reflectDir  where the light bounces to. reflect(I, N) wants I = the direction the light TRAVELS (lamp -> pixel),
  //               which is -lightDir. It mirrors I about the normal: I - 2 * dot(N, I) * N
  //   dot(viewDir, reflectDir) = cos(angle between "where the light bounces" and "where the eye is"): 1 when aligned
  //   pow(..., 32): the shininess. A cosine below 1 raised to 32 falls fast, so only the pixels where the two
  //               directions almost line up get a highlight: a small spot. Lower numbers (2, 8) give a wide glow,
  //               higher numbers a tiny dot.
  //   Unlike diffuse, this depends on the camera: walk around and the highlight moves.
  float specularStrength = 0.5;// the highlight adds at most 50% of the light
  vec3 viewDir = normalize(viewPos - FragPos);// from this pixel TOWARDS the camera
  vec3 reflectDir = reflect(-lightDir, norm);
  float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32);
  vec3 specular = specularStrength * spec * lightColor;

  // the light that arrives (ambient + diffuse + specular), times what the cube reflects, channel by channel.
  // As in the book the highlight is multiplied by objectColor too, so it is orange, not white; the next chapter
  // (Materials) gives each part its own color.
  vec3 result = (ambient + diffuse + specular) * objectColor;
  FragColor = vec4(result, 1.0);
}
