// lighting.glsl — the lighting model of the course (lecture 7), written ONCE for the three shading models.
//
// This file has no #version line: the program pastes it right after the #version line of the shader that computes
// the light (Shading.hpp, load_lit_shader()):
//   FLAT     flat_vertex.glsl      computes it at the corners, the triangle takes the color of ONE corner
//   GOURAUD  gouraud_vertex.glsl   computes it at the corners, the rasterizer blends the colors across the triangle
//   PHONG    phong_fragment.glsl   computes it at every pixel, with the blended normal (the most accurate)
// (A compile error says "1:<line>" for a line of this file and "0:<line>" for a line of the shader file.)
//
// The values come from C++, with these names (my_lib/Lighting.hpp; MAX_LIGHTS must be the same number there):
//   Lighting::send_to()   u_eye_position, u_ambient_light, u_terms, u_mirror_highlight, u_light_count, u_lights[]
//   Shape::draw()         u_material, u_receives_scene_ambient, u_receives[], u_unlit       (one object at a time)
// Every position and normal here is in WORLD coordinates, where the lights and the camera are.

const int MAX_LIGHTS = 8;

const int POINT = 0;      // the numbers of Light_Type in Lighting.hpp
const int DIRECTIONAL = 1;
const int SPOT = 2;

struct Light
{
  bool on;
  int type;                   // POINT, DIRECTIONAL or SPOT
  vec3 position;              // POINT, SPOT: where it is.   DIRECTIONAL: the direction TOWARDS the light
  vec3 color;                 // color * intensity
  float ambient;              // the part of this light that comes from everywhere
  float constant_attenuation; // the light is divided by  constant + linear * d + quadratic * d * d
  float linear_attenuation;
  float quadratic_attenuation;
  vec3 spot_direction;        // SPOT: where the cone points (from the light outwards)
  float spot_cos_cutoff;      // SPOT: cos(half the opening of the cone)
  float spot_exponent;        // SPOT: cos(angle) ^ spot_exponent gathers the light to the center of the cone
};

struct Terms   // the switches of the whole scene (Lighting::terms)
{
  bool ambient;
  bool diffuse;
  bool specular;
  bool emission;
};

struct Material// the object being drawn (Shape::material)
{
  float ambient;  // how much ambient light it sends back (times its color)
  float diffuse;  // how much diffuse light it sends back (times its color)
  vec3 specular;  // the color of its highlight * its intensity
  float shininess;// the size of the highlight (bigger = smaller and sharper)
  bool metal;     // the highlight also takes the color of the surface
  vec3 emission;  // its own light
};

struct From_Light// what the object being drawn takes from one light: 1 = all, 0 = nothing (Shape::receives)
{
  float ambient;
  float diffuse;
  float specular;
};

uniform vec3 u_eye_position;  // where the camera is
uniform vec3 u_ambient_light; // the ambient light of the scene: color * intensity
uniform Terms u_terms;
uniform bool u_mirror_highlight;// false: Blinn-Phong, N.H (the course).  true: Phong, R.E
uniform int u_light_count;      // how many of u_lights are used
uniform Light u_lights[MAX_LIGHTS];

uniform Material u_material;
uniform float u_receives_scene_ambient;
uniform From_Light u_receives[MAX_LIGHTS];
uniform bool u_unlit;// true: no light at all, the plain color (a lamp's bulb, a halo). Never set = false = lit.


// The function of the course, as the lecture writes it. For one light:
//   lambert (diffuse)  = the surface color (mydiffuse) * the light * cos(angle between the normal and L)
//   phong   (specular) = the highlight color (myspecular) * the light * cos(angle between the normal and H) ^ shininess
// All vectors have length 1, so each dot() is the cosine of the angle between the two.
vec4 ComputeLight(const in vec3 direction, const in vec4 lightcolor, const in vec3 normal, const in vec3 halfvec,
                  const in vec4 mydiffuse, const in vec4 myspecular, const in float myshininess)
{
  float nDotL = dot(normal, direction);
  vec4 lambert = mydiffuse * lightcolor * max(nDotL, 0.0);

  float nDotH = dot(normal, halfvec);
  vec4 phong = myspecular * lightcolor * pow(max(nDotH, 0.0), myshininess);

  vec4 retval = lambert + phong;
  return retval;
}

// The same, with the ORIGINAL Phong highlight of the lecture: R = -L + 2 (L.N) N is the mirror of L about the normal,
// and the highlight is cos(angle between R and the eye) ^ shininess. Only the second half changes.
vec4 ComputeLightMirror(const in vec3 direction, const in vec4 lightcolor, const in vec3 normal, const in vec3 eyedirn,
                        const in vec4 mydiffuse, const in vec4 myspecular, const in float myshininess)
{
  float nDotL = dot(normal, direction);
  vec4 lambert = mydiffuse * lightcolor * max(nDotL, 0.0);

  vec3 reflected = -direction + 2.0 * dot(direction, normal) * normal;// R (GLSL also has reflect(-direction, normal))
  float rDotE = dot(reflected, eyedirn);
  vec4 phong = myspecular * lightcolor * pow(max(rDotE, 0.0), myshininess);

  // No highlight on a face that looks away from the light (the mirror of L could still point at the eye).
  if (nDotL <= 0.0) { phong = vec4(0.0); }

  return lambert + phong;
}


// The ambient + diffuse + specular that light number i sends to a point of the surface.
vec3 light_contribution(int i, vec3 position, vec3 normal, vec3 eyedirn, vec3 surface)
{
  Light light = u_lights[i];
  From_Light takes = u_receives[i];

  // L (from the point towards the light) and how much of the light arrives (attenuation and spot)
  vec3 direction;
  float arrives = 1.0;
  if (light.type == DIRECTIONAL) {
    direction = normalize(light.position);// the same for every point: parallel rays, no fading
  } else {
    vec3 to_light = light.position - position;
    float d = length(to_light);
    direction = to_light / d;
    arrives = 1.0 / (light.constant_attenuation + light.linear_attenuation * d + light.quadratic_attenuation * d * d);

    if (light.type == SPOT) {
      // cos of the angle between the axis of the cone and the line light -> point. Bigger cos = closer to the axis.
      float spot_cos = dot(-direction, normalize(light.spot_direction));
      arrives *= (spot_cos < light.spot_cos_cutoff) ? 0.0 : pow(spot_cos, light.spot_exponent);
    }
  }
  vec3 light_color = light.color * arrives;

  // The scene switches and what THIS object takes from THIS light scale the colors given to ComputeLight.
  float use_ambient = (u_terms.ambient ? 1.0 : 0.0) * takes.ambient;
  float use_diffuse = (u_terms.diffuse ? 1.0 : 0.0) * takes.diffuse;
  float use_specular = (u_terms.specular ? 1.0 : 0.0) * takes.specular;

  vec3 ambient = light_color * light.ambient * u_material.ambient * surface * use_ambient;

  vec3 mydiffuse = surface * u_material.diffuse * use_diffuse;
  vec3 myspecular = u_material.specular * use_specular;
  if (u_material.metal) { myspecular *= surface; }// metal: the highlight takes the color of the surface

  vec4 lit;
  if (u_mirror_highlight) {
    lit = ComputeLightMirror(direction, vec4(light_color, 1.0), normal, eyedirn, vec4(mydiffuse, 1.0),
                             vec4(myspecular, 1.0), u_material.shininess);
  } else {
    vec3 halfvec = normalize(direction + eyedirn);// H: halfway between L and E
    lit = ComputeLight(direction, vec4(light_color, 1.0), normal, halfvec, vec4(mydiffuse, 1.0),
                       vec4(myspecular, 1.0), u_material.shininess);
  }
  return ambient + lit.rgb;
}


// The color of one point of a surface: emission + scene ambient + every light.
//   position  where the point is (world)        normal   where the surface looks there (world, length 1)
//   surface   the color of the surface there, with its alpha (the alpha is kept as it is: light does not change it)
vec4 compute_lighting(vec3 position, vec3 normal, vec4 surface)
{
  if (u_unlit) { return surface; }

  vec3 eyedirn = normalize(u_eye_position - position);// E: from the point towards the eye

  vec3 color = vec3(0.0);
  if (u_terms.emission) { color += u_material.emission; }
  if (u_terms.ambient) { color += u_ambient_light * u_material.ambient * surface.rgb * u_receives_scene_ambient; }

  for (int i = 0; i < u_light_count; ++i) {
    if (u_lights[i].on) { color += light_contribution(i, position, normal, eyedirn, surface.rgb); }
  }
  return vec4(color, surface.a);
}
