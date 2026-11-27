# standardized_shapes

The home of the **standardized library**: one set of files for shapes, lights and animations that every standardized
project shares, so a figure or a light written for one project works unchanged in another. The scene of this project
shows every piece of it.

| file | what it is |
|------|------------|
| `my_lib/Basic_Shapes.hpp` | `Shape`, `Mesh_Data`, `Vertex`, `Color`; `cube`, `pyramid`, `sphere`, `cylinder`, `triangle_2d`, `square_2d`, `circle_2d`, `load_obj` |
| `my_lib/Lighting.hpp` | `Lighting` (the scene), `Light`, `Ambient_Light`, `Terms`, `Material`, `Receives` |
| `my_lib/Shading.hpp` | `Lit_Programs` (flat, Gouraud and Phong shaders), the lighting keys, `lighting_summary` |
| `my_lib/Route.hpp` | `Route`, `Orbit`, `Timeline`: time-based movement and step-by-step animations |
| `lighting.glsl` | the lighting formula, written once |
| `flat_*.glsl`, `gouraud_*.glsl`, `phong_*.glsl` | the three shading models (where the formula runs) |
| `copy_library_to_projects.ps1` | copies `my_lib/` and the `.glsl` files into the other standardized projects |

The other `my_lib/` files (`_cpp`, `Buffers`, `Mat4`, `Camera`, `Colors`, `Assets`, `Texture`, `Shader*`) are the ones of
`rubik_cube_004_lighting`, unchanged.

Projects built on it: `standardized_rubik_cube`, `standardized_moises_splits_the_ocean`, `hw0_1_lighting`,
`hw0_2_lighting_basic_shapes`, `hw0_3_lighting_basic_shapes_teapot`. Each carries an identical copy of `my_lib/` and of
the shaders, so its folder can be zipped and built in any LabCompiler, including the course's. After changing the library
here, run (from `glfw-master/OwnProjects`):

```
powershell -ExecutionPolicy Bypass -File standardized_shapes\copy_library_to_projects.ps1
```

## Keys of this scene

| key | does |
|-----|------|
| arrows, `W` `S` | camera: around the scene, closer / away |
| `F1` `F2` `F3` `F4` | ambient, diffuse, specular, emission on / off (the whole scene) |
| `F5` | flat, then Gouraud, then Phong shading |
| `F6` | the highlight: Blinn-Phong (N·H) or Phong (R·E) |
| `1` ... `5` | light 0 ... 4 on / off: sun, red bulb, blue bulb, flashlight, control_2's lamp |
| `P` | the back row: the per-object examples, or everything receives everything |
| `L` | the flashlight in your hand (it follows the camera), or back on its pole |
| `J` | play control_2 once; `K` repeats it forever |

The window title always shows the state, for example `PHONG | Blinn-Phong | ambient diffuse specular emission | lights 0 1 -2 3 4`
(a minus sign: that light is off). `F1` ... `F6` and the number keys work the same in every standardized project
(`handle_lighting_key` in `Shading.hpp`).

The back row, from left to right, is one lighting case per object:

| object | case | code |
|--------|------|------|
| pyramid | everything from every light (the default) | nothing to write |
| faceted sphere | everything **except** the sun | `Receives::all_but(SUN)` |
| white ball | **only** the red bulb | `Receives::only(RED_BULB)` |
| cylinder | ambient of the scene, diffuse from the red bulb, specular from the blue bulb | see "Per object" below |
| gold ball | metal: the highlight is gold, not white | `.metal = true` |
| disc (2D) | glows by itself | `.emission = { 0.95f, 0.45f, 0.05f }` |

---

# Shapes

## One Shape for every mesh

`moises_splitting_the_ocean` and `rubik_cube_004_lighting` had two kinds of mesh. The Rubik's cube used a **face mesh**:
every face has its own corners, its own color and its own normal. The sea used a **triangle mesh**: corners shared by the
triangles around them, each with a curved normal, moving every frame. `Mesh_Data` builds both, and both end in the same
three arrays, so one class, `Shape`, draws both, lit by the same lights:

```mermaid
classDiagram
  class Mesh_Data {
    vertices : Vertex[]
    triangles : index[]
    lines : index[]
    add_face(corners, uvs, fill, border, normals)
    add_vertex(vertex) index
    add_triangle(a, b, c)
    compute_smooth_normals()
  }
  class Vertex {
    pos
    color
    uv
    normal
  }
  class Shape {
    material : Material
    receives : Receives
    lit : bool
    show_border : bool
    texture : GLuint
    draw(program, view_projection, model)
    set_face_color(face, color)
    set_vertices(vertices)
  }
  Mesh_Data --> Vertex : holds
  Shape ..> Mesh_Data : uploaded from
```

| | face mesh | triangle mesh |
|--|-----------|---------------|
| built with | `add_face(corners, ...)` | `add_vertex(...)` + `add_triangle(a, b, c)` |
| a corner shared by 3 faces | 3 vertices (one normal and one color each) | 1 vertex |
| normal | the face's (flat), or one per corner if you pass them | yours, or `compute_smooth_normals()` |
| border | yes, lines in the border color | none |
| examples | `cube`, `pyramid`, `sphere`, the stickers, Moises, the desert | the sea, `load_obj` (the teapot) |

A smooth sphere or cylinder (`.smooth = true`) is a face mesh whose corners got the curved normal instead of the face's.

```cpp
Shape box = cube({ .x_length = 2, .colors = { colors::red, colors::blue } });   // in init(): needs the context
Shape ball = sphere({ .radius = 1, .colors = colors::gold, .smooth = true });
Shape teapot{ load_obj(find_asset("teapot.obj"), Color{ 0.5f, 0.5f, 0.5f }) };
ball.draw(program, view_projection, model);                                     // every frame
```

## Adding a figure

Write a function that fills a `Mesh_Data` and returns `Shape{ mesh, border_width }`. Nothing else changes: the figure is
lit, takes a `Material` and a `Receives`, and works in every project that has the library. `cylinder()` in
`Basic_Shapes.hpp` is the worked example: a ring of corners at the bottom, the same ring at the top, a face between each
pair of neighbours, and two caps.

## Putting one project's figure into another

`standardized_rubik_cube` keeps its cube in one file, `rubik_cube.hpp` (class `Rubik_Cube`). Because both projects
share the library, `standardized_moises_splits_the_ocean` has a cube on the beach with exactly this:

```cpp
#include "rubik_cube.hpp"                                 // the file copied next to main.cpp
rubik_ptr = new Rubik_Cube{ RUBIK_CENTER, 0.5f };         // init(): where, and how big
rubik_ptr->update(dt);                                    // update()
rubik_ptr->draw(program, view_projection);                // display()
```

---

# Lighting: every case of lecture 7

## The formula

`lighting.glsl` computes, for every point of a surface (the course's `ComputeLight`, unchanged, does the diffuse and
specular part of each light):

```
color = emission
      + scene ambient · material.ambient · surface                                       · receives.scene_ambient
      + Σ over the lights that are on:
          attenuation · spot · ( light · light.ambient · material.ambient · surface        · receives.from[i].ambient
                               + light · material.diffuse · surface · max(N·L, 0)          · receives.from[i].diffuse
                               + light · specular · max(N·H, 0)^shininess                  · receives.from[i].specular )
```

`surface` is the color of the vertices (times the texture, if there is one). N is the normal, L points to the light,
E to the eye, H = normalize(L + E). Each `lighting.terms` switch removes one term from the whole scene.

## Where every value comes from

```mermaid
flowchart LR
  subgraph CPP["C++, every frame"]
    LIT["lighting.send_to(program, eye): ambient light, terms, highlight, u_lights[]"]
    DRAW["shape.draw(program, vp, model): u_mvp, u_model, u_material, u_receives[], u_unlit, texture"]
    PROG["programs.current(): FLAT, GOURAUD or PHONG"]
  end
  subgraph FILES["shader files"]
    GLSL["lighting.glsl: compute_lighting()"]
    STAGE["flat_vertex / gouraud_vertex / phong_fragment"]
  end
  GLSL -->|"pasted after the #version line"| STAGE
  STAGE --> PROG
  LIT --> PROG
  DRAW --> PROG
  PROG --> PIXEL["the pixel's color"]
```

The scene (`Lighting`) is sent once per frame. Each object (`Material`, `Receives`) is sent by `Shape::draw`, so one
object's settings never leak into the next one.

## Recipes

Give the lights names (their places in `lighting.lights`) and use the names everywhere:

```cpp
constexpr int SUN = 0, RED_LAMP = 1, BLUE_LAMP = 2;
```

| the professor asks for | write |
|------------------------|-------|
| a **point** light (a bulb) | `Light{ .position = { 0, 3, 0 }, .color = colors::white }` |
| a **directional** light (the sun, w = 0) | `Light{ .type = Light_Type::DIRECTIONAL, .position = { 1, 2, 1 } }` (`position` = the direction **towards** the sun) |
| a **spot** light (cutoff, exponent) | `Light{ .type = Light_Type::SPOT, .position = ..., .spot_direction = { 0, -1, 0 }, .spot_cutoff_degrees = 25, .spot_exponent = 8 }` |
| **attenuation** `1 / (kc + kl·d + kq·d²)` | `.constant_attenuation = 1, .linear_attenuation = 0.1f, .quadratic_attenuation = 0.05f` |
| only **ambient** (whole scene) | `lighting.terms = { .ambient = true, .diffuse = false, .specular = false };` |
| only **diffuse** | `lighting.terms = { .ambient = false, .diffuse = true, .specular = false };` |
| **ambient and specular** | `lighting.terms = { .ambient = true, .diffuse = false, .specular = true };` |
| **emission** (a glowing object) | `shape.material.emission = { 1, 0.5f, 0 };` |
| a **matte** / **shiny** surface | `shape.material = { .specular_intensity = 0 }` / `{ .specular_intensity = 1, .shininess = 128 }` |
| **metal** (highlight of the surface color) | `shape.material.metal = true;` |
| the original **Phong** highlight (R·E) | `lighting.highlight = Highlight::PHONG;` (default `BLINN_PHONG`, the course's N·H) |
| **flat**, **Gouraud** or **Phong shading** | `programs.shading = Shading::FLAT;` (or `GOURAUD`, `PHONG`) |
| a light **off** | `lighting.lights[RED_LAMP].on = false;` |
| a light that **moves** | change `lighting.lights[i].position` in `update()` (see the Route section) |
| a light **attached to the camera** | `light.position = camera.position; light.spot_direction = camera.front();` every frame |
| an object that is **not lit** (a bulb, a halo) | `shape.lit = false;` |

### Per object: which light, which term

`Receives` says what one object takes from each light (1 = all of that term, 0 = none of it, 0.5 = half):

```cpp
shape.receives = Receives::only(RED_LAMP);      // "this object only receives light from that lamp"
shape.receives = Receives::all_but(SUN);        // "everything, but not from that light"

// "ambient from the scene, but the diffuse comes from this light and the specular from that other one"
shape.receives = Receives::nothing();
shape.receives.scene_ambient = 1.0f;
shape.receives.from[RED_LAMP].diffuse = 1.0f;
shape.receives.from[BLUE_LAMP].specular = 1.0f;

// "specular, ambient and diffuse from these lights, but only the diffuse of that one"
shape.receives.from[SUN] = { .ambient = 0, .diffuse = 1, .specular = 0 };
```

`Receives::only` takes nothing else, not even the scene's ambient light, so the faces that look away from that light are
black. Add `.scene_ambient = 1.0f` to keep them visible. The per-light ambient (`receives.from[i].ambient`) only matters
for a light that has `.ambient` above 0 (old OpenGL's per-light ambient). The scene's ambient light is `lighting.ambient`.

## Shader permutations: which ones are files and why

You asked for permutations of the vertex and fragment shaders wherever the library cannot handle a case by itself:

- **The terms, the lights and the per-object choices need no extra shader.** Every case above is a uniform: a `bool`
  for each term in `u_terms`, a weight per light and term in `u_receives[]`, `u_lights[i].on`, `u_lights[i].type`. One
  shader covers every combination, and it can change while the program runs.
- **The shading models are files, because a uniform cannot switch them.** Flat shading needs the word `flat` on the
  output of the vertex shader, and Phong shading computes the light in the fragment shader instead of the vertex
  shader. So there are three pairs: `flat_*`, `gouraud_*` and `phong_*`. The formula is not copied three times: it lives
  in `lighting.glsl`, and `load_lit_shader()` pastes it right after the `#version` line of the shader that computes the
  light. The three pairs differ only in **where** `compute_lighting()` is called.

| model | where the light is computed | what you see |
|-------|-----------------------------|--------------|
| `FLAT` | at the corners; the triangle takes one corner's color | facets on spheres; the floor is two flat triangles |
| `GOURAUD` | at the corners; the colors are blended | smooth spheres, but a lamp's pool of light on a big floor disappears (no corner sees it) |
| `PHONG` | at every pixel, with the blended normal | the pool of light and small highlights appear where they belong |

In this scene, press `F5` and look at the floor under the flashlight: Phong shows the pool of light, Gouraud loses it,
and flat splits the floor into its two triangles.

---

# Animation along routes (`Route.hpp`): a proposal

The professor asks for objects that follow routes in a repeating loop. `control_2_tecleado` answers that with numbers
that change by a fixed amount **every frame** (`x_q1++`) and flags (`flaga = 1, 2, 3`), and gets stuck on "how do I know
the lamp has made a full turn?". Three problems come from the same root:

1. **The speed depends on the computer.** `x_q1++` per frame is twice as fast at 120 frames per second as at 60.
2. **"Has it finished?" becomes a guess.** The lamp turns by a little each frame, so its angle never lands exactly on 360
   degrees and the code compares with a nearby number (`a_turn >= 0.9`). A small change breaks it.
3. **The state is spread out.** Four pairs of `x_q`, `y_q` plus `flag` and `flaga`, changed in `move_light()` and in
   `display()`, with thresholds like `x_q1 >= 20` that only make sense together.

**The practice: keep the time, and compute the place from the time.** The time grows by `dt` (the seconds of the
frame), and a function gives the position for any time. Then a full turn is "`seconds_per_turn` have passed", a loop is
"the time wraps around", and nothing drifts. `Route.hpp` has three small pieces for this:

| piece | for | example |
|-------|-----|---------|
| `Route` | straight lines through points, in a loop (`closed = true`) or once | `Route{ .points = { A, B, C }, .seconds_per_leg = 1.5f }.position_at(time)` |
| `Orbit` | a circle around a center, about any axis | `Orbit{ .center = C, .radius = 3, .seconds_per_turn = 4, .axis = Axis::Z }.position_at(time)` |
| `Timeline` | steps that happen one after another | `Timeline{ .step_seconds = { 1.5f, 4.0f, 1.5f } }`, then `step()` and `progress()` |

control_2 redone with them (`J` in this scene, `display()` and `update()` of `main.cpp`):

```mermaid
stateDiagram-v2
  [*] --> Resting
  Resting --> SPREAD : J (timeline.start)
  SPREAD --> LAMP_TURN : after 1.5 s
  LAMP_TURN --> COME_BACK : after 4 s = exactly one turn
  COME_BACK --> Resting : after 1.5 s
  COME_BACK --> SPREAD : K (repeat forever)
```

```cpp
Timeline control_2{ .step_seconds = { 1.5f, 4.0f, 1.5f } };   // SPREAD, LAMP_TURN, COME_BACK
Orbit lamp_orbit{ .center = MIDDLE, .radius = 2.6f, .seconds_per_turn = 4.0f, .axis = Axis::Z };

// update(dt)
control_2.update(dt);
lamp.position = lamp_orbit.position_at(control_2.step() == LAMP_TURN ? control_2.step_time() : 0.0f);

// how far out the objects are: 0 = at the center, 1 = in their quadrants
float spread = 0;
switch (control_2.step()) {
  case SPREAD:    spread = control_2.progress(); break;          // 0 -> 1
  case LAMP_TURN: spread = 1; break;
  case COME_BACK: spread = 1 - control_2.progress(); break;      // 1 -> 0
}
sphere_1.draw(program, vp, mat4_translate(MIDDLE + Vec3{ -d * spread, d * spread, 0 }));
```

The lamp's step lasts exactly the time of one turn, so the turn is complete when the step ends: no angle is compared,
and the lamp ends where it started. In the scene the red bulb (a `Route` with two points, there and back) and the blue
bulb (an `Orbit`) run in a loop all the time, from `elapsed_time` alone.

**If the professor asks for more:** a different speed per leg is one more vector in `Route` (seconds per leg); a curve
instead of straight lines is another `position_at()`. Easing (slow at the start and end) is one function applied to
`progress()`. None of it is written yet, on purpose: ask when it is needed.

---

# Checked on this machine

Windows 11, MinGW GCC 16.2, OpenGL 3.3 core, `#version 330 core` shaders (the course's LabCompiler has glad for 3.3).
Built and run with each project's own `CMakeLists.txt`. The screenshots were taken from the running programs:

- **This scene:** the back row with each case. `F5` was pressed to check flat, Gouraud and Phong on the floor, and `J`
  for control_2 (spread, then the lamp's turn).
- **`standardized_rubik_cube`:** the three center stickers at the start read `(0, 89..91, 0)`, `(151, 151, 151)` and
  `(99, 0, 0)` on screen. These are the values `rubik_cube_004_lighting/README.md` works out by hand: the new
  `Lighting.hpp` gives the same image as the old one.
- **`standardized_moises_splits_the_ocean`:** the sea opens with Space, the halo lights the sand, and the cube on the
  beach turns.
- **The three `hw0_*`:** the same scene in each. Variations 1 and 2 look the same except for the lamp markers and the
  border lines of the pillars, so `load_obj()` + `Shape` give the same result as the code written by hand.

`clang-format` was not run (it is not installed on this machine); the code follows `.clang-format` by hand.
