# Project_15_basic_lighting_specular

The LearnOpenGL example for the chapter [Basic Lighting](https://learnopengl.com/Lighting/Basic-Lighting), section
"Specular Lighting" (`src/2.lighting/2.2.basic_lighting_specular`), self-contained in one folder. It shows the same
orange cube and white lamp as Project_14, now with the full **Phong reflection model**:
ambient + diffuse + **specular**.

Original code © Joey de Vries, [learnopengl.com](https://learnopengl.com/About), license CC BY-NC 4.0.

## Build and run

- **Our LabCompiler:** it is already listed in `glfw-master/OwnProjects/CMakeLists.txt`. Run `_SET_PATHS_x64.bat`,
  then `glfw-master/_GENERATE_MINGW_x64.bat`.
- **The professor's LabCompiler:** copy this whole folder into `glfw-master/OwnProjects/`, add the line
  `add_subdirectory( Project_15_basic_lighting_specular )` to `glfw-master/OwnProjects/CMakeLists.txt`, and build
  the same way. It needs only GLFW, `glfw-master/deps/glad/gl.h` and `glfw-master/deps/glm/`. It does not use
  `my_lib` and builds as C++17. It does not need Project_14 either.

The build puts `Project_15_basic_lighting_specular.exe` in `glfw-master/bin/`, and the four shaders in
`glfw-master/bin/Project_15_basic_lighting_specular/`. The program reads them from there every time it starts, so you
can launch it from any folder. Every build copies the shaders again, even when only a shader changed.

**Keys:** W A S D move, the mouse looks around, the scroll wheel zooms, Esc quits.
**What to look for:** at the start you see only the edge of the highlight, in the top-right corner of the front face.
Its center is just past that corner. Hold **W** for a moment to move closer and it slides onto the face. Unlike the
rest of the shading, the highlight moves when you move.

## What is new compared with Project_14

Diff the two folders: apart from the file names `2.1.*` → `2.2.*` and the comments, the book changes exactly three
things. Each is marked `NEW in 2.2` in the code.

| file                    | change                                                     | why                                                                              |
|-------------------------|------------------------------------------------------------|----------------------------------------------------------------------------------|
| `main.cpp`              | `lightingShader.setVec3("viewPos", camera.Position);`      | the highlight depends on where the eye is, so the shader needs the camera position |
| `2.2.basic_lighting.fs` | `uniform vec3 viewPos;` and the four "specular" lines       | the third part of Phong                                                          |
| `2.2.basic_lighting.vs` | `Normal = mat3(transpose(inverse(model))) * aNormal;`      | the normal matrix: correct normals for any model matrix ([below](#the-normal-matrix)) |

`glad.cpp`, `learnopengl/shader_m.h`, `learnopengl/camera.h` and `CMakeLists.txt` are the same as in Project_14,
and so are the changes made to the book's code there: glad2, the shader folder next to the `.exe`, and the C++17
cleanups. Project_14's README lists them and explains ambient and diffuse in detail.

---

# Specular light, the third part of Phong

## Recap: the Phong reflection model

```mermaid
flowchart LR
  A["ambient = 0.1 * lightColor: constant, no direction"] --> SUM["ambient + diffuse + specular"]
  D["diffuse = max(dot(N, L), 0) * lightColor: depends on the light only"] --> SUM
  S["specular = 0.5 * pow(max(dot(V, R), 0), 32) * lightColor: depends on the light AND the camera"] --> SUM
  SUM --> RES["result = sum * objectColor"]
```

- **ambient** is a constant 10% so nothing is pure black.
- **diffuse** (Lambert) is `cos` of the angle between the normal `N` and the direction to the lamp `L`. A matte
  surface looks the same from everywhere.
- **specular** (new) is the shiny highlight.

## The idea

Look at a lamp reflected in a polished table. You see a bright spot exactly where the table works as a mirror
between the lamp and your eye. Move your head and the spot moves. A shiny surface is a blurry mirror: the specular
term measures how close the eye is to the exact **mirror direction** of the light.

```
              N
      L       ^       R          L  from the point towards the lamp     (lightDir)
       \      |      /           N  the normal                          (norm)
        \  θ  |  θ  /            R  the mirror reflection of the light  (reflectDir)
         \    |    /             V  from the point towards the camera   (viewDir)
          \   |   /       V
           \  |  /     .-'       The highlight is brightest when V lines up with R
            \ | /  .-'           (angle between them = 0), and fades fast as they separate.
  ___________\|/-'_____________  surface
           FragPos
```

## The code, line by line

```glsl
float specularStrength = 0.5;
vec3 viewDir = normalize(viewPos - FragPos);
vec3 reflectDir = reflect(-lightDir, norm);
float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32);
vec3 specular = specularStrength * spec * lightColor;

vec3 result = (ambient + diffuse + specular) * objectColor;
```

- `viewDir`: from this pixel **towards the camera**, length 1. This is why `main.cpp` must send `viewPos`.
- `reflect(I, N)` computes `I − 2·dot(N, I)·N`. `I` must be the direction the light **travels**, from the lamp to the
  pixel, which is `-lightDir` (`lightDir` points the other way). On a face with normal `(0, 0, 1)` the formula keeps
  x and y and flips z, like a mirror.
- `dot(viewDir, reflectDir)` is the cosine of the angle between "where the light bounces to" and "where the eye is".
  It is 1 when they coincide.
- `max(..., 0.0)`: when the eye is on the other side, the cosine is negative, and there is no highlight.
- `pow(..., 32)`: the **shininess** (see [the table](#shininess-the-exponent)).
- `specularStrength = 0.5`: the highlight adds at most half the light's intensity.

## Worked example 1: the exact center of the highlight

Where is the highlight brightest? Mirror the lamp `(1.2, 1.0, 2.0)` across the front face (the plane `z = 0.5`). That
gives a "lamp in the mirror" at `(1.2, 1.0, −1.0)`. The center of the highlight is where the line from your eye to that
mirrored lamp crosses the face, just like looking at a lamp in a real mirror.

- From the start position `(0, 0, 3)` that point is `(0.75, 0.625, 0.5)`, **off** the face (the face ends at 0.5).
  You only see the edge of the highlight.
- Move closer, to `(0, 0, 1.5)`, and it is `(0.48, 0.4, 0.5)`: on the face, near the corner.
- From `(−1, −1, 3)` (a little left and down) it is `P = (0.375, 0.25, 0.5)`, **on** the face. Here is the full
  calculation there:

| step                    | value                                                                         |
|-------------------------|-------------------------------------------------------------------------------|
| `lightPos − FragPos`    | `(1.2, 1.0, 2.0) − (0.375, 0.25, 0.5) = (0.825, 0.75, 1.5)`, length `√3.4931 = 1.869` |
| `lightDir`              | `(0.4414, 0.4013, 0.8026)`                                                    |
| `diff`                  | `dot((0, 0, 1), lightDir) = 0.8026`                                           |
| `reflectDir`            | `reflect(−lightDir, N)`: `(−0.4414, −0.4013, −0.8026)` → `(−0.4414, −0.4013, 0.8026)` (z flipped) |
| `viewPos − FragPos`     | `(−1, −1, 3) − (0.375, 0.25, 0.5) = (−1.375, −1.25, 2.5)`, length `√9.7031 = 3.115` |
| `viewDir`               | `(−0.4414, −0.4013, 0.8026)`: **exactly** `reflectDir`                        |
| `dot(viewDir, reflectDir)` | `1.0` (angle 0°)                                                           |
| `spec`                  | `pow(1.0, 32) = 1.0`                                                          |
| `specular`              | `0.5 · 1.0 · (1, 1, 1) = (0.5, 0.5, 0.5)`                                     |
| total light             | `0.1 + 0.8026 + 0.5 = 1.4026` per channel                                     |
| `result`                | `1.4026 · (1, 0.5, 0.31) = (1.4026, 0.7013, 0.4348)`                          |
| on screen               | red is above 1, so it is **clamped** to 1: **`(255, 179, 111)`**              |

## Worked example 2: the same face, different points and cameras

The column "GPU" is what a test program read back from the screen after drawing the cube with these exact shaders
(AMD Radeon, OpenGL 3.3 core). The ±1 differences are rounding.

| camera        | point on the cube          | `diff` | angle V–R | `0.5 · cos³²` | total light | expected RGB    | GPU             |
|---------------|----------------------------|--------|-----------|---------------|-------------|-----------------|-----------------|
| `(0, 0, 3)`   | `(0, 0, 0.5)` front center | 0.693  | 46°       | 0.000         | 0.793       | (202, 101, 63)  | (202, 101, 63)  |
| `(0, 0, 3)`   | `(0.3, 0.3, 0.5)`          | 0.796  | 28°       | 0.010         | 0.906       | (231, 116, 72)  | (231, 115, 72)  |
| `(0, 0, 3)`   | `(0.45, 0.45, 0.5)`        | 0.850  | 18°       | 0.104         | 1.054       | (255, 134, 83)  | (255, 134, 83)  |
| `(−1, −1, 3)` | `(0.375, 0.25, 0.5)` mirror point | 0.803 | 0° | 0.500         | 1.403       | (255, 179, 111) | (255, 179, 111) |
| `(−1, −1, 3)` | `(0.2, 0.1, 0.5)`          | 0.744  | 9°        | 0.342         | 1.186       | (255, 151, 94)  | (255, 151, 94)  |
| `(−1, −1, 3)` | `(0, 0, 0.5)` front center | 0.693  | 17°       | 0.121         | 0.913       | (233, 116, 72)  | (233, 116, 72)  |
| `(2, 1.5, 3)` | `(0.5, 0, 0)` right center | 0.299  | 90°+      | 0.000         | 0.399       | (102, 51, 32)   | (102, 51, 32)   |
| `(2, 1.5, 3)` | `(0, 0.5, 0)` top center   | 0.210  | 90°+      | 0.000         | 0.310       | (79, 39, 24)    | (79, 39, 24)    |

What the table shows:

- **Same point, different camera, different color.** The front center is 202 red from `(0, 0, 3)` and 233 from
  `(−1, −1, 3)`. Its `diff` is the same 0.693 in both rows: only the specular part changed. Project_14's colors never
  depended on the camera.
- **The highlight is small.** At 28° away from the mirror direction it adds only 0.010. At 18° it adds 0.104, and at
  0° it adds the full 0.5.
- **The right and top faces get no highlight from this camera:** the lamp's light bounces off them towards the back
  of the cube (`reflectDir` has a negative z), away from a camera in front. The angle is beyond 90°, so `max` gives 0.
  Fly behind the cube and look back at it to find their highlights.
- **Clamping:** the total light goes above 1.0, but a screen channel cannot go above 255, so red saturates first.
  That is why the highlight center looks pale orange rather than white.

## Shininess: the exponent

Raising a number below 1 to a high power crushes everything except values very close to 1:

| cos(angle V–R) | ^2   | ^8   | ^32 (this project) | ^256 |
|----------------|------|------|--------------------|------|
| 1.00 (0°)      | 1    | 1    | 1                  | 1    |
| 0.99 (8°)      | 0.98 | 0.92 | 0.73               | 0.08 |
| 0.95 (18°)     | 0.90 | 0.66 | 0.19               | 0    |
| 0.90 (26°)     | 0.81 | 0.43 | 0.03               | 0    |
| 0.69 (46°)     | 0.48 | 0.05 | 0                  | 0    |

A low exponent gives a wide, soft glow (rubber, skin). A high one gives a tiny, sharp spot (polished metal, glass).
From the start camera:

| shininess | front center (46° off) | point `(0.45, 0.45, 0.5)` (18° off) |
|-----------|------------------------|-------------------------------------|
| 2         | (255, 132, 82)         | (255, 179, 111)                     |
| 8         | (209, 104, 65)         | (255, 164, 102)                     |
| 32        | (202, 101, 63)         | (255, 134, 83)                      |
| 256       | (202, 101, 63)         | (242, 121, 75)                      |

## Why the highlight is orange

The book computes `(ambient + diffuse + specular) * objectColor`, so the highlight is tinted by the cube's color. On
real plastic the highlight has the **light's** color (white), because it is light that bounced off the surface
without entering it. The next chapter, [Materials](https://learnopengl.com/Lighting/Materials), fixes this by giving
ambient, diffuse and specular each their own color. You can preview it with the last experiment below.

## The normal matrix

New in this section's vertex shader:

```glsl
Normal = mat3(transpose(inverse(model))) * aNormal;
```

In this program `model` is still the identity, so this gives exactly `aNormal` and the picture is the same. It
matters as soon as `model` rotates or scales the object:

- `mat3(...)`: a normal is a **direction**, not a point, so moving the object must not change it. Keeping only the
  upper-left 3×3 part of `model` drops the translation.
- `transpose(inverse(...))`: needed when the scale differs per axis. Take a 45° slope whose normal is
  `(1, 1, 0)/√2` and stretch it twice as wide in x with `scale(2, 1, 1)`:
  - The surface direction `(1, −1, 0)` becomes `(2, −1, 0)`.
  - `model * N` gives `(2, 1, 0)`, but `dot((2, 1, 0), (2, −1, 0)) = 3 ≠ 0`: it is **not** perpendicular to the
    surface any more. The lighting would be wrong.
  - `transpose(inverse(model)) * N = (0.5, 1, 0)`, and `dot((0.5, 1, 0), (2, −1, 0)) = 0`: perpendicular, correct.
  - For a pure rotation the inverse-transpose is the rotation itself, so nothing changes.
- `inverse()` per vertex is slow. Real programs compute this matrix once per object on the CPU and send it as a
  uniform.

## Per pixel or per vertex (Phong vs Gouraud shading)

This program evaluates the whole formula in the **fragment** shader, once per pixel, with the normal interpolated:
that is Phong *shading*. The older Gouraud shading evaluates it in the **vertex** shader and interpolates the
resulting colors. On this cube each face has only 4 distinct corners. With Gouraud, a highlight whose center falls in
the middle of a face (like the mirror point above) would be lost or smeared, because no vertex is near it. That is
the chapter's exercise 3.

## Experiments (one change each, then build and run)

| change                                                                             | what you will see                                                                   |
|------------------------------------------------------------------------------------|-------------------------------------------------------------------------------------|
| walk with W A S D (hold W to move closer)                                          | the highlight slides across the front face; the rest of the shading stays           |
| `.fs`: `pow(..., 2)` / `pow(..., 8)` / `pow(..., 256)`                             | a wide glow, a medium spot, a tiny dot (numbers in the shininess table)             |
| `.fs`: `specularStrength = 1.0`                                                    | a stronger highlight; more of it saturates at 255                                   |
| `main.cpp`: send `viewPos` as `glm::vec3(0.0f, 0.0f, 3.0f)` instead of `camera.Position` | the highlight stays where it was at the start no matter where you walk: proof it depends on the eye |
| `.fs`: `vec3 result = (ambient + diffuse) * objectColor + specular;`               | a white highlight like real plastic. At the mirror point: `(255, 243, 199)` instead of `(255, 179, 111)` |
