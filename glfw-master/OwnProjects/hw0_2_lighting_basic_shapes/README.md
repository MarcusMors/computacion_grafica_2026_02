# hw0_2_lighting_basic_shapes

The course's **hw0** (`hw0-glfw`: a wooden floor, four colored pillars and a teapot, CSE 167) rebuilt on my_lib with the
lighting of lecture 7, in three variations. **This folder is variation 2.**

| | project | what it adds |
|-|---------|--------------|
| 1 | `hw0_1_lighting` | my_lib (`Program`, `Vertex_Array`, `Mat4`, `Texture`) and the lighting (`Lighting.hpp`, `Shading.hpp`). The geometry is hw0's numbers, written by hand. |
| 2 | `hw0_2_lighting_basic_shapes` | the same scene, every object a `Shape` of `Basic_Shapes.hpp`: `square_2d` floor, `cube` pillars, `load_obj` teapot |
| 3 | `hw0_3_lighting_basic_shapes_teapot` | variation 2, with the illumination of the teapot fixed |

## The light: the four pillars are the lamps

hw0 lights only the teapot. Its floor and its pillars are plain colors. Here **the four pillars are the lights**: each
one is a box lamp. A point light of the pillar's color (red, green, blue, yellow) sits inside it, at its middle, and the
box around it is drawn unlit in that color, so it glows (`pillar.lit = false`: nothing lights a lamp). The lamps are
fixed in place, fade with the distance (`1 / (1 + 2 d²)`, intensity 2) and light the floor, with the same formula and
the same shaders as every standardized project.

Nothing in this lighting model casts shadows, so the light goes through the walls of its own box: the box is only the
visible body of the lamp. Switch a lamp off (`1` ... `4`) and its pillar becomes an ordinary box, lit by the other three.

```mermaid
flowchart LR
  LAMPS["4 box lamps: the pillars, red, green, blue, yellow (fixed)"]
  HW0["hw0's 2 lights: orange sun from +x, blue bulb at (0, -0.5, 0)"]
  FLOOR["floor (wood)"]
  TEAPOT["teapot"]
  LAMPS --> FLOOR
  HW0 -->|"variations 1 and 2"| TEAPOT
  LAMPS -->|"variation 3: the fix"| TEAPOT
```

**The teapot's illumination, and its fix.** In hw0 the teapot has two lights of its own, written inside `display()`
for the teapot alone: an orange directional light and a blue point light. Variations 1 and 2 keep them, with
`Receives` (the floor receives only the four lamps; the teapot only hw0's two lights). So the teapot ignores
the four lamps right next to it: the floor around it turns red and green, and the teapot stays orange and blue.
Variation 3 removes hw0's two lights and leaves the teapot's `Receives` at its default (everything). Every object is now
lit by the same four lamps, in the same world coordinates. Press `p` and the teapot slides past the pillars, taking each
pillar's color and a highlight of that color.

hw0 also computes its lights in eye coordinates: it multiplies them by the view matrix itself (`transformvec`).
`lighting.glsl` works in world coordinates, so the lights are written where they are in the world, and the camera's
position goes to the shader (`lighting.send_to(program, eye)`).

## What else changed from hw0

| hw0 | here |
|-----|------|
| glm, `initshaders`, raw `glGen*` / `glBufferData` | `Mat4.hpp`, `Program`, `Vertex_Array` / `Buffer` / `Index_Buffer` |
| the PPM reader in `geometry3.h` | `Texture` (stb_image reads PPM) |
| a cube of 8 corners, a plain color | a box lamp: unlit while its light is on. It still has 24 corners with one normal per face, because it is lit like any box when its lamp is off (a corner of a box belongs to 3 faces that look 3 ways, and a vertex holds one normal) |
| the animation adds a fixed amount per **frame** | per **second** (`dt`): 0.15 units and 15 degrees per second, the same speed on any computer |
| `mousedrag()` was never connected | left drag zooms, right click resets |
| `o` saves a screenshot | not ported (it needed `stb_image_write.h`) |

## Files of hw0

The teapot (`models/teapot.obj`) and the wood (`textures/wood.ppm`) belong to the course, so they are not copied here
(and `.obj` files are ignored by git). The program looks for them next to itself (`bin/models`, `bin/textures`, where
hw0-glfw's CMake copies them) and in `../hw0-glfw/`. Keep the course's `hw0-glfw` folder next to this one.

## Keys

| key | does |
|-----|------|
| `h` | help |
| `i` | the teapot to hw0's screenshot position |
| `p` | teapot animation on / off |
| `t` | the wood texture on / off |
| `s` | the lighting on / off |
| `r` `g` `b` | the background's red, green, blue on / off |
| left mouse drag / right click | closer or away / reset |
| `F1` ... `F4` | ambient, diffuse, specular, emission on / off |
| `F5` / `F6` | flat, Gouraud, Phong shading / Blinn-Phong or Phong highlight |
| `1` `2` `3` `4` | the red, green, blue, yellow lamp on / off |
| `5` `6` | hw0's light 0 (orange, directional) and light 1 (blue, point) on / off |

With `F5` look at the floor: Phong shading shows the four pools of light. Gouraud loses them: the floor is two
triangles, the light is computed only at its four corners (hidden under the pillars), and the visible floor is a blend
of those four colors. Flat shading paints each triangle in one color.

The library (`my_lib/`, `*.glsl`) is a copy of `standardized_shapes`; see its README for every lighting case.
