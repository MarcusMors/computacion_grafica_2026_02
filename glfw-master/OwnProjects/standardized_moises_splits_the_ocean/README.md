# standardized_moises_splits_the_ocean

`moises_splitting_the_ocean` (the newest copy, the one in `F:\LabCompiler`) rebuilt on the standardized library (see
`../standardized_shapes/README.md`). The game is the same: Space prays, faith drains, the sea follows it. The sea, the
waves, the prayer and the camera are the same code; `mesh_and_split_explained.md` and `report.md` of the original
project still explain them.

## What changed

| before | now |
|--------|-----|
| `simple_shapes.hpp` for Moises and the desert, and a hand-made VAO for the sea | everything is a `Shape` of `my_lib/Basic_Shapes.hpp`: the desert and Moises are **face meshes** (`add_face`, `cube()`), the sea is a **triangle mesh** (`add_vertex`, `add_triangle`) whose corners move every frame (`Shape::set_vertices`) |
| `SAND_MATERIAL.send_to(program)` before each group of draws | each Shape keeps its own material (`ground.material = SAND_MATERIAL`) and sends it when drawn |
| `u_unlit` set by hand for the halo | `halo.lit = false` |
| the sun: `.directional = true`; the halo: `.attenuation = 0.12` (`1 / (1 + 0.12 d²)`) | `.type = Light_Type::DIRECTIONAL`; `.quadratic_attenuation = 0.12f` (the same formula, the lecture's names) |
| one program | `Lit_Programs`: flat, Gouraud and Phong shading (`F5`) |
| | a **Rubik's cube on the beach**, at Moises's right, repeating R U R' U' |

## The Rubik's cube: one project's figure in another

The professor may ask to put a figure of one project into another. Because both projects share the library, the cube
of `standardized_rubik_cube` comes in as a single file, `rubik_cube.hpp`, copied unchanged, plus four lines in
`main.cpp`:

```cpp
#include "rubik_cube.hpp"
rubik_ptr = new Rubik_Cube{ RUBIK_CENTER, 0.5f };      // init(): where it stands, half size
rubik_ptr->update(dt);                                 // update(): it animates its own turns
rubik_ptr->draw(program, view_projection);             // display(): lit by the sun and the halo like the rest
```

`update()` queues R U R' U' whenever the cube is idle; six rounds bring it back to solved, so it loops forever.
`SHOW_RUBIK_CUBE = false` at the top of `main.cpp` takes it out of the picture.

## Keys

| key | does |
|-----|------|
| `Space` | pray (each new press; holding it does not count) |
| left / right arrows | turn Moises |
| `F1` ... `F4` | ambient, diffuse, specular, emission on / off |
| `F5` / `F6` | flat, Gouraud, Phong shading / Blinn-Phong or Phong highlight |
| `1` `2` | the sun, the halo on / off |
