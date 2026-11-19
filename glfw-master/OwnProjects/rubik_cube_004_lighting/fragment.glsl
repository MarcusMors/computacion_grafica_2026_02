#version 330 core

// Lighting, once per pixel:   color = ambient + lambert + phong      (README.md works it out with numbers)
// The light values come from Lighting::send_to() (my_lib/Lighting.hpp); the names below must match the ones there.

in vec4 v_color;         // the color of the face (the sticker) or of the border, with its alpha
in vec3 v_world_position;// where this pixel is in the world
in vec3 v_world_normal;  // the direction its face looks at (interpolated: normalize it again)

uniform vec3 u_ambient_light; // ambient color * intensity
uniform vec3 u_light_position;// where the light is (world)
uniform vec3 u_light_color;   // light color * intensity
uniform vec3 u_specular;      // highlight color * intensity (the material)
uniform float u_shininess;    // how small the highlight is (the material)
uniform vec3 u_eye_position;  // where the camera is (world)

// true: draw the plain color, no lighting (the small sphere that shows where the light is). A uniform that is never set
// is 0, so by default everything IS lit.
uniform bool u_unlit;

out vec4 color;


// The function of the course, as it is. For one light:
//   lambert = (diffuse) the surface color, times the light, times cos(angle between the normal and the light)
//   phong   = (specular) the highlight color, times the light, times cos(angle between the normal and H) ^ shininess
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


void main(void)
{
  if (u_unlit) {// the light itself: nothing lights it, it IS the light
    color = v_color;
    return;
  }

  vec3 normal = normalize(v_world_normal);
  vec3 direction = normalize(u_light_position - v_world_position);// L: from this pixel TOWARDS the light
  vec3 eyedirn = normalize(u_eye_position - v_world_position);    // V: from this pixel TOWARDS the eye
  vec3 halfvec = normalize(direction + eyedirn);                  // H: halfway between L and V

  vec4 mydiffuse = v_color;// the surface color: the sticker (or the black border, or the grey plastic)

  // ambient: the same small amount of light everywhere, tinted by the surface (a red sticker stays red in the dark)
  vec4 ambient = vec4(u_ambient_light, 1.0) * mydiffuse;

  vec4 lit = ambient + ComputeLight(direction, vec4(u_light_color, 1.0), normal, halfvec,
                                    mydiffuse, vec4(u_specular, 1.0), u_shininess);

  // ComputeLight multiplies whole vec4s, so it also multiplies the alpha by the cosine. The see-through part of a color
  // must not depend on the light: keep the alpha of the surface as it is.
  color = vec4(lit.rgb, v_color.a);
}
