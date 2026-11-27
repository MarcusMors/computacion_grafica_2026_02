# standardized_rubik_cube

`rubik_cube_004_lighting` rebuilt on the standardized library (see `../standardized_shapes/README.md`). Same cube, same
keys, same light and the same image: the three center stickers read `(0, 90, 0)`, `(152, 152, 152)` and `(99, 0, 0)` at
the start, the values `rubik_cube_004_lighting/README.md` works out by hand.

| file | what it is |
|------|------------|
| `rubik_cube.hpp` | the whole cube as one class, `Rubik_Cube` (cubies, moves, the queue and the turn animation). Copy it into any standardized project to have a cube there (`standardized_moises_splits_the_ocean` does). |
| `main.cpp` | the scene: the light, the camera, the keys |
| `cube_camera.hpp` | the camera of the template (around the cube, or free) |
| `my_lib/`, `*.glsl`, `glad/`, `CMakeLists.txt` | copies from `standardized_shapes` (refresh them with its `copy_library_to_projects.ps1`) |

## What changed from rubik_cube_004_lighting

| before | now |
|--------|-----|
| `simple_shapes.hpp` in the project | `my_lib/Basic_Shapes.hpp`, shared by every standardized project |
| `Lighting.hpp` with one light | the multi-light `Lighting.hpp`; the lamp is `lighting.lights[LAMP]` |
| the cube's classes and the move queue in `main.cpp` | `rubik_cube.hpp`: `Rubik_Cube{ center, size }` with `push(move)`, `update(dt)`, `draw()`, `reset()` |
| `u_unlit` set by hand around the light's marker | `marker.lit = false` |
| one program | `Lit_Programs`: flat, Gouraud and Phong shading (`F5`) |

`Rubik_Cube` can be anywhere and any size: `to_world()` is `translate(center) * scale(size)`, applied after the layer
turns about the cube's own center, exactly like `CUBE_CENTER` in the template.

## Keys

| key | does |
|-----|------|
| `x` `y` `z` | lock an axis |
| numpad `1` `2` `3` / `7` `8` `9` | negative, middle, positive layer, counter-clockwise / clockwise |
| `Space` or `0` | reset |
| arrows, `W` `S` | camera |
| `J` `L` / `I` `K` | the light around the cube / up and down |
| `F1` ... `F4` | ambient, diffuse, specular, emission on / off |
| `F5` / `F6` | flat, Gouraud, Phong shading / Blinn-Phong or Phong highlight |
| `1` | the light on / off |

## Using it in the course's LabCompiler

Copy the whole folder into `glfw-master/OwnProjects/`, add `add_subdirectory( standardized_rubik_cube )` to
`OwnProjects/CMakeLists.txt`, build as usual. It needs what the template needs: `glfw-master/deps/glad/gl.h`, a GCC with
C++20 and OpenGL 3.3.
