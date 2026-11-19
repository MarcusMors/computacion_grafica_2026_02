# Project_14_basic_lighting_diffuse

The LearnOpenGL example for the chapter [Basic Lighting](https://learnopengl.com/Lighting/Basic-Lighting), section
"Calculating the diffuse color" (`src/2.lighting/2.1.basic_lighting_diffuse`), self-contained in one folder. It shows
an orange cube lit by a small white lamp.

Original code © Joey de Vries, [learnopengl.com](https://learnopengl.com/About), license CC BY-NC 4.0.

## Build and run

- **Our LabCompiler:** it is already listed in `glfw-master/OwnProjects/CMakeLists.txt`. Run `_SET_PATHS_x64.bat`,
  then `glfw-master/_GENERATE_MINGW_x64.bat`.
- **The professor's LabCompiler:** copy this whole folder into `glfw-master/OwnProjects/`, add the line
  `add_subdirectory( Project_14_basic_lighting_diffuse )` to `glfw-master/OwnProjects/CMakeLists.txt`, and build
  the same way. The project needs only GLFW, `glfw-master/deps/glad/gl.h` and `glfw-master/deps/glm/`, and that
  LabCompiler already has all three. It does not use `my_lib`. It builds as C++17 whatever the rest of the tree uses.

The build makes two things in `glfw-master/bin/`:

| output                                  | what it is                                                        |
|-----------------------------------------|-------------------------------------------------------------------|
| `Project_14_basic_lighting_diffuse.exe` | the program                                                       |
| `Project_14_basic_lighting_diffuse/`    | the four shader files, which the program reads every time it starts |

The program finds that folder next to the `.exe`, so you can start it from any folder. If it cannot find a shader,
the console prints the full path it tried.

**Keys:** W A S D move, the mouse looks around, the scroll wheel zooms, Esc quits.

**Editing a shader:** edit the file in this project folder and build again. Every build copies the shaders again, even
when no C++ changed. To try something quickly you can also edit the copy in `bin/Project_14_basic_lighting_diffuse/`
and restart the program, but the next build overwrites that copy.

## Files

| file                     | what it does                                                                         |
|--------------------------|--------------------------------------------------------------------------------------|
| `main.cpp`               | window, the cube's 36 vertices, the lamp, the render loop (the book's `basic_lighting_diffuse.cpp`) |
| `glad.cpp`               | compiles glad's OpenGL loader in exactly one place                                   |
| `learnopengl/shader_m.h` | `Shader`: reads two shader files, compiles and links them, sets uniforms             |
| `learnopengl/camera.h`   | `Camera`: the fly camera from the Camera chapter                                     |
| `2.1.basic_lighting.vs`  | vertex shader of the orange cube: world position and normal for every vertex         |
| `2.1.basic_lighting.fs`  | fragment shader of the orange cube: **the lighting** (ambient + diffuse)             |
| `2.1.light_cube.vs/.fs`  | shaders of the lamp: a plain white cube                                              |

## What changed from the book's code

| change                                                                                    | why                                                                                                                                                            |
|-------------------------------------------------------------------------------------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `#include <glad/gl.h>` and `gladLoadGL(glfwGetProcAddress)`                               | LabCompiler ships glad2. The book uses glad1 (`<glad/glad.h>`, `gladLoadGLLoader`), which LabCompiler does not have.                                               |
| new file `glad.cpp` defines `GLAD_GL_IMPLEMENTATION`                                      | The loader must be compiled once. The professor's `gl.h` has no "only once" guard, so defining it in `main.cpp` and then including `gl.h` again from `shader_m.h` stops the build with "redefinition" errors (checked). |
| the shaders are read from `bin/<project name>/`, a path built from the `.exe`'s location     | The book relies on the IDE's working folder. Here double-clicking the `.exe`, or starting it from another folder, also works.                               |
| `shader_m.h` says which file it could not read                                            | When the shaders are missing, the book's message does not say which path it tried.                                                                                 |
| `#include <learnopengl/filesystem.h>` removed                                             | The example never used it.                                                                                                                            |
| C++17: `constexpr`, `nullptr`, `static_cast`, `enum class Camera_Movement`, `std::clamp`, `GetViewMatrix() const` | Safer and clearer. `Camera_Movement::FORWARD` stops `FORWARD` / `LEFT` from being global names.                                                       |
| `glfwInit()` is checked, the two shader programs are deleted at the end                    | The book checks the window but not the initialization, and frees the buffers but not the programs.                                                       |
| comments added on the vertex data, the attributes and every line of the shaders            | For learning. The code and the shader math are the book's.                                                                                     |

Kept as in the book: the names (`lightingShader`, `lightPos`, `diff`, ...) so you can follow the chapter line by line,
the global variables (GLFW's C callbacks cannot see `main`'s variables), and `#version 330 core` with an OpenGL 3.3
context. 3.3 is below the 4.1 that macOS allows, so ADR-0003 still holds.

---

# Lighting explained: Lambert and Phong

## The two "Phong"s

The name Phong (Bui Tuong Phong, 1975) is used for two different things. Keeping them apart avoids most of the
confusion:

| name                       | what it is                                                                                                       |
|----------------------------|------------------------------------------------------------------------------------------------------------------|
| **Phong reflection model** | a formula for the color of a surface point: `ambient + diffuse + specular`                                       |
| **Phong shading**          | *where* that formula is evaluated: once per **pixel**, with the normal interpolated across the triangle (the alternative, Gouraud shading, evaluates it once per **vertex** and interpolates the colors) |

The **diffuse** part of the model is **Lambert's** law (Johann Heinrich Lambert, 1760). So this project is Phong
*shading* (the lighting is in the fragment shader, per pixel) using two of the three parts of the Phong *model*,
ambient + diffuse. The third part, specular, is the next section of the chapter (2.2). It is explained
[below](#the-third-part-specular-full-phong).

## Where the data travels

```mermaid
flowchart LR
  subgraph CPU["main.cpp, every frame"]
    VBO["VBO: 36 vertices, each a position and a normal"]
    UNI["uniforms: model, view, projection, lightPos, lightColor, objectColor"]
  end
  subgraph GPU["GPU"]
    VS["2.1.basic_lighting.vs, once per vertex: FragPos = model * aPos, Normal = aNormal"]
    RAS["rasterizer: interpolates FragPos and Normal for every pixel inside each triangle"]
    FS["2.1.basic_lighting.fs, once per pixel: ambient + diffuse"]
  end
  VBO --> VS
  UNI --> VS
  UNI --> FS
  VS --> RAS
  RAS --> FS
  FS --> PIX["the pixel's color"]
```

A **normal** is a vector of length 1 perpendicular to the surface, pointing out of the object: the direction the
surface faces. Each of the cube's faces has one (`(0, 0, 1)` for the front face, `(1, 0, 0)` for the right face,
...). That is why the cube has 36 vertices and not 8: one corner touches three faces, so it needs three normals, which
means three separate vertices.

All the lighting math happens in **world space**, the coordinate system where `lightPos = (1.2, 1.0, 2.0)` lives.
That is why the vertex shader sends `FragPos = model * aPos` (world) and not the screen position.

## Colors multiply

A color is a vector `(r, g, b)` with each part between 0 and 1. The light and the object play different roles:

- `lightColor = (1, 1, 1)`: how much red, green and blue light **arrives** (white = all of it).
- `objectColor = (1, 0.5, 0.31)`: the **fraction** of each that the surface **reflects**. It reflects all the red,
  half the green and 31% of the blue, which our eyes see as orange.

What you see is the product, **component by component** (not a dot product):
`(1, 1, 1) * (1, 0.5, 0.31) = (1, 0.5, 0.31)`. Under a green light `(0, 1, 0)` the same cube gives
`(0, 0.5, 0)`, a dark green. Red and blue are gone, because no red or blue light reaches it.

## Part 1: ambient

```glsl
float ambientStrength = 0.1;
vec3 ambient = ambientStrength * lightColor;   // (0.1, 0.1, 0.1)
```

In a real room light bounces off walls, so even the side of an object facing away from the lamp is not completely
black. Computing those bounces is called global illumination, and it is expensive. Ambient fakes it with a small
**constant**: every pixel gets 10% of the light, whatever direction it faces. Its weakness is that it is flat. It has
no direction, so it shows no shape.

## Part 2: diffuse, Lambert's cosine law

### The idea

Shine a flashlight straight down at a table: you get a small, bright circle. Tilt the flashlight: the same light
spreads over a longer ellipse, so each square centimetre gets less of it, and it looks dimmer. If the beam's cross-section
has area `A`, it covers `A / cos θ` on a surface tilted by `θ`, so the light per unit of area is multiplied by
`cos θ`. Here `θ` is the angle between the surface's normal and the direction towards the light.

| angle θ  | 0°  | 30°   | 45°   | 60° | 80°   | 90° (edge-on) | 120° (facing away) |
|----------|-----|-------|-------|-----|-------|---------------|--------------------|
| cos θ    | 1   | 0.866 | 0.707 | 0.5 | 0.174 | 0             | −0.5 → clamped to 0 |

A Lambertian (matte) surface also looks **equally bright from every viewing direction**. The camera position appears
nowhere in the diffuse formula. Move with W A S D and the front face keeps exactly the same color.

### The code, line by line

```glsl
vec3 norm = normalize(Normal);
vec3 lightDir = normalize(lightPos - FragPos);
float diff = max(dot(norm, lightDir), 0.0);
vec3 diffuse = diff * lightColor;
```

- `lightPos - FragPos` is the vector **from this pixel to the lamp**. Its length is the distance to the lamp, so it
  must be normalized to length 1.
- For two unit vectors, `dot(a, b) = |a| |b| cos θ = cos θ`. The dot product is how a shader computes the cosine,
  with 3 multiplications and 2 additions and no trigonometry.
- `max(..., 0.0)`: a negative cosine means the light hits the face from behind. A surface cannot receive negative
  light, so it is clamped to 0.
- `normalize(Normal)`: interpolating between unit vectors can produce a shorter vector. On this cube every vertex of a
  face has the same normal, so nothing changes here, but on a curved mesh (a sphere) it would.

### Worked example: the center of the front face

The camera starts at `(0, 0, 3)` looking at the origin, so the pixel in the middle of the window is the center of the
front face.

| step              | value                                                                  |
|-------------------|------------------------------------------------------------------------|
| `FragPos`         | `(0, 0, 0.5)`                                                          |
| `norm`            | `(0, 0, 1)`                                                            |
| `lightPos − FragPos` | `(1.2, 1.0, 2.0) − (0, 0, 0.5) = (1.2, 1.0, 1.5)`                   |
| its length        | `√(1.44 + 1.00 + 2.25) = √4.69 = 2.1656`                               |
| `lightDir`        | `(1.2, 1.0, 1.5) / 2.1656 = (0.5541, 0.4618, 0.6926)`                  |
| `dot(norm, lightDir)` | `0·0.5541 + 0·0.4618 + 1·0.6926 = 0.6926` (the angle is 46.2°)     |
| `diff`            | `max(0.6926, 0) = 0.6926`                                              |
| `ambient + diffuse` | `0.1 + 0.6926 = 0.7926` on each channel (white light)                |
| `result`          | `0.7926 · (1, 0.5, 0.31) = (0.7926, 0.3963, 0.2457)`                   |
| on screen (×255)  | **`(202, 101, 63)`**                                                   |

### The same calculation at other points, checked on the GPU

The column "GPU" is what a test program read back from the screen after drawing the cube with these exact shaders
(an AMD Radeon, OpenGL 3.3 core). The ±1 differences are rounding.

| point (world)                  | face   | `diff` | ambient + diffuse | expected RGB      | GPU             |
|--------------------------------|--------|--------|-------------------|-------------------|-----------------|
| `(0, 0, 0.5)` center           | front  | 0.6926 | 0.7926            | (202, 101, 63)    | (202, 101, 63)  |
| `(0.4, 0.4, 0.5)` top-right    | front  | 0.8321 | 0.9321            | (238, 119, 74)    | (237, 119, 74)  |
| `(−0.4, −0.4, 0.5)` bottom-left | front  | 0.5765 | 0.6765            | (173, 86, 53)     | (173, 86, 53)   |
| `(0.5, 0, 0)` center           | right  | 0.2988 | 0.3988            | (102, 51, 32)     | (102, 51, 32)   |
| `(0, 0.5, 0)` center           | top    | 0.2096 | 0.3096            | (79, 39, 24)      | (79, 39, 24)    |
| `(0, 0, −0.5)` center          | back   | 0 (dot was negative) | 0.1 (ambient only) | (26, 13, 8) | (25, 13, 8) |

Two things to notice:

- **One flat face is not one flat color.** The normal is the same on the whole front face, but `lightDir` is
  not. The lamp is up, to the right and in front, so the top-right corner faces it more directly (0.83) than the
  bottom-left corner (0.58). That gradient comes from computing per pixel (Phong shading).
- The right and top faces are darker than the front because the lamp is mostly **in front** of the cube
  (`z = 2.0` is its largest coordinate), so the light reaches them at a grazing angle.

### The whole fragment shader as a picture

```mermaid
flowchart LR
  N["norm = normalize(Normal)"] --> D["diff = max(dot(norm, lightDir), 0)"]
  L["lightDir = normalize(lightPos - FragPos)"] --> D
  D --> DIF["diffuse = diff * lightColor"]
  A["ambient = 0.1 * lightColor"] --> S["ambient + diffuse"]
  DIF --> S
  S --> R["result = (ambient + diffuse) * objectColor"]
  R --> F["FragColor = vec4(result, 1.0)"]
```

## The third part: specular (full Phong)

Diffuse makes a surface look matte, like chalk. Shiny things (plastic, metal, a wet apple) also show a bright
**highlight**: a small, bright spot where the light's mirror reflection points at your eye. Unlike diffuse, it
**depends on where the camera is**: walk around a shiny object and the highlight moves.

**Project_15_basic_lighting_specular** is this step, ready to run, with the specular part explained in more depth
(the exact center of the highlight worked out step by step, colors checked on the GPU, the normal matrix).

```
              N
      L       ^       R          L  from the point towards the lamp     (lightDir)
       \      |      /           N  the normal                          (norm)
        \  θ  |  θ  /            R  the mirror reflection of the light  (reflect(-lightDir, norm))
         \    |    /             V  from the point towards the camera   (viewDir)
          \   |   /       V
           \  |  /     .-'       The highlight is brightest when V lines up with R
            \ | /  .-'           (angle between them = 0), and fades fast as they separate.
  ___________\|/-'_____________  surface
           FragPos
```

The code that section 2.2 adds to the fragment shader (it also needs a new uniform `viewPos`, the camera position,
set in `main.cpp` with `lightingShader.setVec3("viewPos", camera.Position);`):

```glsl
uniform vec3 viewPos;
// ...
float specularStrength = 0.5;
vec3 viewDir = normalize(viewPos - FragPos);          // from this pixel towards the camera
vec3 reflectDir = reflect(-lightDir, norm);           // reflect() wants the direction the light TRAVELS: lamp -> pixel
float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32);
vec3 specular = specularStrength * spec * lightColor;

vec3 result = (ambient + diffuse + specular) * objectColor;
```

- `reflect(I, N) = I − 2·dot(N, I)·N` mirrors the incoming direction `I` about the normal. At the front-face center,
  `-lightDir = (−0.5541, −0.4618, −0.6926)` becomes `R = (−0.5541, −0.4618, 0.6926)`. The part along the normal (z)
  flips sign, the part along the surface (x, y) stays.
- `dot(viewDir, reflectDir)` is again a cosine, this time of the angle between "where the light bounces" and "where
  the camera is".
- `pow(..., 32)`: **shininess**. Raising a number below 1 to a high power crushes everything except values very close
  to 1, so the highlight becomes a small spot:

| cos(angle V, R) | ^2   | ^8   | ^32  | ^256 |
|-----------------|------|------|------|------|
| 1.00 (exact)    | 1    | 1    | 1    | 1    |
| 0.99 (8°)       | 0.98 | 0.92 | 0.73 | 0.08 |
| 0.95 (18°)      | 0.90 | 0.66 | 0.19 | 0    |
| 0.90 (26°)      | 0.81 | 0.43 | 0.03 | 0    |
| 0.69 (46°)      | 0.48 | 0.05 | 0    | 0    |

  Low shininess (2, 8) gives a wide, soft glow (rubber). High shininess (256) gives a tiny, sharp dot (polished metal).

### Worked numbers: where the highlight lands on the front face (camera at the start position)

| point on the front face | `diff` | angle V–R | `0.5 · cos³²` | total light | RGB (clamped at 255) |
|-------------------------|--------|-----------|---------------|-------------|----------------------|
| `(0, 0, 0.5)` center    | 0.693  | 46°       | 0.000         | 0.793       | (202, 101, 63)       |
| `(0.3, 0.3, 0.5)`       | 0.796  | 28°       | 0.010         | 0.906       | (231, 116, 72)       |
| `(0.45, 0.45, 0.5)`     | 0.850  | 18°       | 0.104         | 1.054       | (255, 134, 83)       |
| `(0.5, 0.5, 0.5)` corner | 0.868 | 15°       | 0.178         | 1.146       | (255, 146, 91)       |

At the center the highlight adds nothing. Toward the top-right corner it grows fast, and the red channel passes 1.0
and **saturates** at 255. The exact mirror point (where V = R) is `(0.75, 0.625, 0.5)`, just off the face, so from
the start position you only see the edge of the highlight. Move closer (W) and it slides onto the face: from
`(0, 0, 1.5)` its center is at `(0.48, 0.4, 0.5)`.

### The full Phong model as a picture

```mermaid
flowchart LR
  A["ambient: constant, no direction"] --> SUM["ambient + diffuse + specular"]
  D["diffuse: max(dot(N, L), 0), depends on the light only"] --> SUM
  SP["specular: pow(max(dot(V, R), 0), shininess), depends on the light AND the camera"] --> SUM
  SUM --> RES["times objectColor = the pixel's color"]
```

(A later chapter, Advanced Lighting, replaces `dot(V, R)` with the cheaper and better-behaved Blinn-Phong
`dot(N, H)`, where `H = normalize(L + V)`.)

## A caveat: the normal matrix

`Normal = aNormal;` in the vertex shader is correct only because the `model` matrix of the cube is the identity: the
cube is not moved, rotated or scaled. If the cube were rotated, the normals would have to rotate with it. If it were
scaled differently per axis (say twice as wide), `model * aNormal` would also tilt them the wrong way. The fix, from
the last section of the chapter, is

```glsl
Normal = mat3(transpose(inverse(model))) * aNormal;
```

(computing `inverse` per vertex is slow; real programs compute that matrix once on the CPU and send it as a uniform).

## Experiments (one change each, then build and run)

| change                                                                  | what you will see                                                                                     |
|-------------------------------------------------------------------------|-------------------------------------------------------------------------------------------------------|
| walk around with W A S D                                                | each face keeps its color: diffuse does not depend on the camera                                      |
| `.fs`: `ambientStrength = 0.0`                                          | the back, left and bottom faces turn pure black (their `diff` is 0)                                   |
| `.fs`: `vec3 lightDir = lightPos - FragPos;` (no `normalize`)           | far too bright: at the front center `dot` = 1.5 instead of 0.69, color (255, 204, 126)                |
| `.fs`: `abs(dot(norm, lightDir))` instead of `max(..., 0.0)`            | faces turned away from the lamp light up as if lit from behind: wrong for a closed object             |
| `main.cpp`: `setVec3("lightColor", 0.0f, 1.0f, 0.0f)`                   | a dark green cube: red and blue light never arrive, so the orange cannot reflect them                  |
| `main.cpp`, in the render loop right after `lastFrame = currentFrame;`: `lightPos.x = 1.0f + std::sin(currentFrame) * 2.0f;` (and `#include <cmath>`) | the lamp swings left and right and the shading follows it (like exercise 1 of the chapter) |
| add the specular code of the section above (or run Project_15)           | a highlight appears near the top-right corner and moves when you walk                                 |
