# rubik_cube_004_lighting

`rubik_cube_template` plus **light**: the cube is lit by one light (a lamp) and an ambient light, with the model of the
course, the function `ComputeLight`:

```
color = ambient + lambert + phong
```

Everything else (cubies, moves, animation, camera, keys) is the template's. Like the other permutations, the folder is
self-contained: copy it into the `OwnProjects/` of any LabCompiler (see [the last section](#using-it-in-the-courses-labcompiler)).

## Keys

| key | does |
|-----|------|
| `x` `y` `z` | lock an axis |
| numpad `1` `2` `3` | the negative, middle, positive layer of that axis, counter-clockwise |
| numpad `7` `8` `9` | the same layers, clockwise |
| `Space` or `0` | reset |
| arrows, `W` `S` | camera (as in the template) |
| **`J` `L`** | **the light goes around the cube** (about the vertical line through its center, 60 degrees per second) |
| **`I` `K`** | **the light goes up / down** (3 units per second) |
| `Esc` | quit |

A small white sphere shows where the light is. It is drawn with its plain color, not lit: it *is* the light.

## The new piece of my_lib: `Lighting.hpp`

The whole light of the scene is one object, written with the same designated initializers as the shapes:

```cpp
Lighting lighting{
  .ambient  = { .color = colors::white, .intensity = 0.2f },
  .light    = { .position = CUBE_CENTER + Vec3{ 2.5f, 3.5f, 4.0f }, .color = colors::white, .intensity = 1.0f },
  .material = { .specular = colors::white, .specular_intensity = 0.5f, .shininess = 32.0f },
};

lighting.send_to(program, camera.position);   // every frame, before drawing
lighting.light.position = { 0, 5, 0 };        // change anything at any time
```

`Light{ .position = ..., .color = ..., .intensity = ... }` is the "`create_light`" you described: a function that only
returns its argument would add nothing, so the class is written directly. Leave out any field you do not need (they all
have defaults), but keep the order of the table.

| class | field | default | meaning |
|-------|-------|---------|---------|
| `Ambient_Light` | `color`, `intensity` | white, 0.2 | the light that is everywhere; 0 = what the light does not reach is black |
| `Light` | `position` | (3, 3, 5) | where the lamp is, world coordinates |
| | `color`, `intensity` | white, 1 | 0 = off, 2 = twice as bright |
| `Material` | `specular`, `specular_intensity` | white, 0.5 | the color and strength of the highlight; 0 = matte |
| | `shininess` | 32 | the size of the highlight: 4..8 a wide glow, 32..64 plastic, 256 a tiny dot |

The surface's own color (the "diffuse" color) is **not** in `Material`: it is the color of the vertices, the sticker.
So one `Material` serves the stickers of every color.

`send_to()` sets six uniforms. They are the contract between `Lighting.hpp` and the fragment shader, so the names
must match:

| uniform | value |
|---------|-------|
| `vec3 u_ambient_light` | `ambient.color * ambient.intensity` |
| `vec3 u_light_position` | `light.position` |
| `vec3 u_light_color` | `light.color * light.intensity` |
| `vec3 u_specular` | `material.specular * material.specular_intensity` |
| `float u_shininess` | `material.shininess` |
| `vec3 u_eye_position` | the camera position |

`Lighting` owns no GPU objects, so it can be a global created before the window, like here.

## What changed from the template

| file | change |
|------|--------|
| `my_lib/Lighting.hpp` | new (also added to `LabCompiler/my_lib`) |
| `main.cpp` | `lighting` at the top; `display()` calls `lighting.send_to()` and draws the light's sphere; `move_light()` (J L I K); `Cubie::draw()` passes the model matrix on its own |
| `simple_shapes.hpp` | `Vertex::normal` (attribute 3), computed for each face in `add_face()`; `Shape::draw(program, view_projection, model)` sets `u_mvp` **and** `u_model`; `struct` written as `class ... public:` |
| `vertex.glsl` | sends the world position and the world normal of every corner to the fragment shader |
| `fragment.glsl` | `ComputeLight` of the course, plus the ambient light |

Everything else is untouched, and `CMakeLists.txt`, `glad/gl.h` and the rest of `my_lib/` are the template's.

---

# The lighting, step by step

## The model of the course

The fragment shader runs once per pixel. For each pixel it uses four directions, all of length 1:

| vector | from the pixel towards | in the shader |
|--------|------------------------|---------------|
| **N** | out of the surface (the normal) | `normal` |
| **L** | the light | `direction` |
| **V** | the eye (the camera) | `eyedirn` |
| **H** | halfway between L and V: `normalize(L + V)` | `halfvec` |

and computes

| term | formula | depends on |
|------|---------|-----------|
| ambient | `ambient light × surface color` | nothing: the same everywhere |
| lambert | `light color × surface color × max(N·L, 0)` | the light (not the camera) |
| phong | `light color × specular × max(N·H, 0)^shininess` | the light **and** the camera |

The surface color is the sticker. For two vectors of length 1, `dot(a, b)` is the cosine of the angle between them:
1 when they point the same way, 0 at 90 degrees, negative beyond.

```glsl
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
```

That function is in `fragment.glsl` exactly as the course writes it. Around it, `main()` computes the four vectors, adds
the ambient term, and keeps the alpha of the sticker (`ComputeLight` multiplies whole `vec4`s, which would also
multiply the alpha by the cosine).

## Where the data travels

```mermaid
flowchart LR
  subgraph CPU["main.cpp, every frame"]
    LIT["lighting.send_to(program, camera position): the six u_ uniforms"]
    DRAW["Shape::draw: u_mvp and u_model"]
    VBO["each vertex: position, color, uv, normal"]
  end
  subgraph GPU["GPU"]
    VS["vertex.glsl: world position = u_model * a_pos, world normal = normal matrix * a_normal"]
    RAS["rasterizer: interpolates both for every pixel"]
    FS["fragment.glsl: ambient + ComputeLight"]
  end
  VBO --> VS
  DRAW --> VS
  LIT --> FS
  VS --> RAS --> FS --> PIX["the pixel's color"]
```

**Where the normals come from.** In `add_face()` the corners of a face go counter-clockwise seen from outside, so
`cross(corner1 − corner0, corner2 − corner0)` is perpendicular to the face and points out (right-hand rule). The faces
are flat, so all the vertices of a face share that normal. The black border of a face gets it too, so the edges of the
cube catch the highlight like real black plastic.

**Why world coordinates.** The light and the camera have world positions, so the pixel's position and normal must be
in the world too. That is why `Shape::draw()` now sends the model matrix on its own (`u_model`), not only inside
`projection × view × model`. The normal goes through the *normal matrix* `mat3(transpose(inverse(u_model)))`, as in
LearnOpenGL's Basic Lighting chapter. Here the model only turns and moves the cubies, so it equals `mat3(u_model)`,
but the long form stays right if a project also scales them (like `rubik_cube_deformed`).

## Worked example 1: the start, Lambert only

Camera at `(4.2, 4.1, 6.2)`, light at `(2.5, 3.5, 4.0)`, cube at the origin. The center sticker of the front face
(green, `(0, 128, 0)` = `(0, 0.502, 0)`) is at `P = (0, 0, 1.475)`: the cubie at z = 1 plus half a cubie (0.95 / 2).

| step | value |
|------|-------|
| N | `(0, 0, 1)` |
| light − P | `(2.5, 3.5, 2.525)`, length 4.988 |
| L | `(0.501, 0.702, 0.506)` |
| N·L | **0.506** (59.6 degrees) |
| ambient | `0.2 × (0, 0.502, 0) = (0, 0.100, 0)` |
| lambert | `1 × (0, 0.502, 0) × 0.506 = (0, 0.254, 0)` |
| eye − P | `(4.2, 4.1, 4.725)`, length 7.535, V = `(0.557, 0.544, 0.627)` |
| H = normalize(L + V) | `(0.532, 0.626, 0.570)` |
| N·H | 0.570, and 0.570³² = 0.00000002 |
| phong | `0.5 × 0.00000002 ≈ 0` |
| total | `(0, 0.355, 0)` → **`(0, 90, 0)`** on screen |

The three faces you see at the start get three different amounts of light. That difference is Lambert:

| sticker (center) | color | N·L | ambient + lambert | on screen |
|------------------|-------|-----|-------------------|-----------|
| front (green) | `(0, 0.502, 0)` | 0.506 | 0.706 × color | `(0, 90, 0)` |
| top (white) | `(1, 1, 1)` | 0.395 | 0.595 × color | `(152, 152, 152)` |
| right (red) | `(1, 0, 0)` | 0.189 | 0.389 × color | `(99, 0, 0)` |

Turn the camera with the arrows and these colors do not change: Lambert does not depend on the camera. Turn a layer,
and each sticker gets brighter or darker as its face turns towards or away from the light.

## Worked example 2: where is the highlight?

At the start there is **no highlight** anywhere (N·H = 0.570 above, and 0.570³² is practically 0). That is not a bug.
A flat face shows the highlight only where H lines up with N, which means the light must be where the face would
show it **as a mirror**. With the light next to the camera, H points diagonally, between the faces, and no face has
N ≈ H. (A search over a grid of light positions around the cube, from this camera, found none that gives a highlight
while keeping all three faces lit: when one face mirrors the light towards the eye, the other two face away from it.)

To see it, put the light where the front face mirrors it into the camera:
**hold `J` about 1 second** (the light goes around to the left) **and then `K` about 2 seconds** (down to y ≈ −2).
The highlight sits on the center of the green face, and the top and the right faces go dark (only ambient).

The exact mirror position, light at `(−3.344, −3.265, 5.237)`, worked out at the same sticker:

| step | value |
|------|-------|
| L | `(−0.557, −0.544, 0.627)`: V with x and y flipped, the mirror of V about N |
| V | `(0.557, 0.544, 0.627)` |
| H = normalize(L + V) | `(0, 0, 1)` = N exactly |
| N·H | 1, and 1³² = 1 |
| phong | `0.5 × (1, 1, 1) × 1 = (0.5, 0.5, 0.5)`: **white**, the material's specular color |
| lambert | `0.627 × (0, 0.502, 0) = (0, 0.315, 0)` |
| total | `(0.5, 0.915, 0.5)` → **`(128, 233, 128)`** on screen |
| top and right stickers | N·L < 0: no lambert, no phong, only ambient: `(51, 51, 51)` and `(51, 0, 0)` |

## Compared with LearnOpenGL (Project_15)

| | the course's `ComputeLight` (this project) | LearnOpenGL 2.2 (Project_15) |
|--|---------------------------------------------|------------------------------|
| highlight angle | N·H, with H = normalize(L + V) (Blinn-Phong) | V·R, with R = reflect(−L, N) (Phong) |
| same shininess | a wider highlight (the angle N–H is about half the angle V–R) | a smaller highlight |
| highlight color | `myspecular` (white): it does **not** take the sticker's color | multiplied by `objectColor`, so orange on an orange cube |
| ambient | ambient light × sticker color | `0.1 × lightColor × objectColor` (the same idea) |

## Checked on the GPU

The real `main.cpp` (its `init()` and `display()`) was rendered into an off-screen image on an AMD Radeon (OpenGL 3.3
core), and the pixels at the three center stickers were read back. Every value is the one computed by hand above:

| case | front | top | right |
|------|-------|-----|-------|
| start (light at (2.5, 3.5, 4)) | `(0, 90, 0)` | `(152, 152, 152)` | `(99, 0, 0)` |
| light at the mirror position | `(128, 233, 128)` | `(51, 51, 51)` | `(51, 0, 0)` |

## Experiments (change, build, run)

| change in `main.cpp` (`lighting` at the top) | what you will see |
|----------------------------------------------|-------------------|
| `.ambient = { .intensity = 0.0f }` | the faces the light does not reach turn black |
| `.light = { ..., .color = colors::red }` | white stickers turn red; green ones keep only the dim ambient light (the lamp sends no green) |
| `.material = { .specular_intensity = 0.0f }` | no highlight at all: matte plastic (Lambert only) |
| `.material = { .shininess = 4.0f }` | the highlight gets so wide that every face takes a little of it, even at the start |
| `.material = { .shininess = 256.0f }` | a tiny, sharp highlight (hold J and K to find it) |

## Using it in the course's LabCompiler

The same as every permutation of the template: copy the **whole folder** into `glfw-master/OwnProjects/` of that
LabCompiler, add `add_subdirectory( rubik_cube_004_lighting )` to its `OwnProjects/CMakeLists.txt`, and build as usual.
`my_lib/` inside the folder already has `Lighting.hpp`. It relies on the same things the template does:
`glfw-master/deps/glad/gl.h`, a GCC with C++20 (14.2 is enough), and OpenGL 3.3. The shaders are `#version 330 core`;
`inverse()` exists in GLSL since 1.40.

When `LabCompiler/my_lib` changes, `_copy_my_lib_into_projects.ps1` refreshes the copies. For it to include this
project, add `'rubik_cube_004_lighting'` to its `$projects` list and `'Lighting.hpp'` to its `$files` list.
