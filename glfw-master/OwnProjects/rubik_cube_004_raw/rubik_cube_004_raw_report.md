# rubik_cube_004_raw - how the cube remembers which sticker is which

> This is the report of `rubik_cube_003` as it was when `rubik_cube_004_raw` was copied from it. This project keeps the
> solver (sections 6 and 9 talk about it). `rubik_cube_003` no longer has it, and its report was cut to match.

Written for the group: strong in data structures, new to the graphics side. It uses the words of
[`docs/rubik/GLOSSARY.md`](../../../docs/rubik/GLOSSARY.md) (cube, cubie, sticker, face, layer, move, state, orientation,
permutation). The code is [`main.cpp`](main.cpp) in this folder; I name functions instead of line numbers because lines move.

The question this document answers:

> After a layer turns, **which sticker is which**? How does the program know that the white sticker that was on top is
> now on the back, and what would it cost to store this in another way?

Everything below was checked against the real code (section 9 says how).

---

## 1. The short answer

**Colors are never moved. Cubies are.**

- Every cubie is created once with its stickers glued on (`Cubie::stickers`, 6 colors). They never change.
- A move changes only two things in each of the 9 cubies of the layer: *where* the cubie is (`x, y, z`, three integers)
  and *how it is turned* (`orientation`, a rotation matrix of 0, 1 and -1).
- When somebody asks "what color looks UP at position (1, 1, 0)?", the program (1) finds the cubie that is at that
  position and (2) asks its orientation **which of the cubie's own faces points UP now**. The sticker on that own face is
  the answer (`Cubie::sticker_looking`).
- The drawing uses the same two things, so what you see and what the solver is told cannot disagree.

```mermaid
flowchart LR
    cubie["Cubie"]
    subgraph changes["A move changes"]
        pos["x, y, z<br/>the permutation"]
        ori["orientation<br/>how it is turned"]
    end
    subgraph fixed["A move never changes"]
        col["stickers[6]<br/>the colors"]
        home["home_x, home_y, home_z<br/>where it started"]
        mesh["the mesh on the GPU<br/>24 vertices"]
    end
    cubie --> changes
    cubie --> fixed
```

---

## 2. Words used here

From the glossary: **cube**, **cubie**, **sticker** (facelet), **face**, **layer**, **move**, **state**, **orientation**,
**permutation**, **turn animation**. Not in the glossary yet (suggested additions; I did not edit it):

| term | meaning in this document |
|------|--------------------------|
| **own axes** | the three axes glued to a cubie (own X, own Y, own Z). They turn with the cubie. |
| **world axes** | the axes of the room: +X right, +Y up, +Z towards the viewer. They never turn. |
| **own face** | one of the six faces of a cubie, named by its own axes: own +X is the face that looked RIGHT when the cubie was at home. |
| **position** | `(x, y, z)`, each in {-1, 0, 1}. 26 are used; (0, 0, 0) is the invisible core. |
| **home** | the position (and the "not turned" orientation) a cubie has in the solved state. |
| **rotation matrix** | a matrix that turns vectors without stretching them. Ours hold only 0, 1 and -1, so each is one of the 24 ways to put a cube on a table. |
| **pose** | position + orientation: everything about where a rigid piece is. |
| **quarter turn** | 90 degrees. A half turn (`R2`) is two moves in this program. |

---

## 3. The data

### 3.1 What is stored

```mermaid
classDiagram
    class Cube {
        -cubies_ 26 unique_ptr of Cubie
        +apply(move)
        +reset()
        +cubie_at(x, y, z) Cubie
        +to_facelets() string
        +is_solved() bool
        +draw(...)
    }
    class Cubie {
        +int x
        +int y
        +int z
        +Mat4 orientation
        +int home_x
        +int home_y
        +int home_z
        +stickers 6 colors
        -vao_ vbo_ ebo_
        +sticker_looking(world_face) Vec3
        +is_in_layer(move) bool
        +go_home()
        +draw(...)
    }
    Cube "1" *-- "26" Cubie : owns
```

| field of `Cubie` | what it is | changes with a move? |
|------------------|-----------|----------------------|
| `x, y, z` | WHERE the cubie is, each in {-1, 0, 1} | **yes** |
| `orientation` | HOW it is turned, a matrix of 0, 1, -1 | **yes** |
| `home_x, home_y, home_z` | where it began (for `reset`) | no |
| `stickers` | WHICH COLORS, 6 `Vec3` (`const std::array<Vec3, 6>`) | no |
| `vao_`, `vbo_`, `ebo_` | the mesh, colors baked in | no |

The **state** (glossary) is only `x, y, z` and `orientation` of the 26 cubies. `stickers` and the mesh are constants of a
cubie, like its serial number.

Why `unique_ptr`? Only for *ownership*: a `Cubie` owns GPU objects (RAII), so it can be neither copied nor moved, and a
`std::vector<Cubie>` would need both. The pointers carry no structure. `cubie_at()` hands out raw non-owning pointers.

### 3.2 The six faces, and "own" faces

Every array of six in `main.cpp` uses one order, `namespace face`:

| index | `face::` | glossary | direction it looks (`NORMAL`) | sticker color |
|-------|----------|----------|-------------------------------|---------------|
| 0 | `RIGHT` | R | +X = ( 1, 0, 0) | red |
| 1 | `LEFT`  | L | -X = (-1, 0, 0) | orange |
| 2 | `UP`    | U | +Y = ( 0, 1, 0) | white |
| 3 | `DOWN`  | D | -Y = ( 0,-1, 0) | yellow |
| 4 | `FRONT` | F | +Z = ( 0, 0, 1) | green |
| 5 | `BACK`  | B | -Z = ( 0, 0,-1) | blue |

The order is chosen so that faces `2k` and `2k+1` are the two ends of axis `k`. That lets `sticker_looking` turn "own axis k,
pointing + or -" into an index with `2*k` or `2*k+1`.

`Cubie::stickers[i]` uses **the same six names, but in the cubie's own axes**. `stickers[face::UP]` is the color of the face
that looked up *when the cubie was at home*. After the cubie has been turned, that face may look anywhere.

Each arrow reads "own axis -> the world face it looks at". Drawn for the corner cubie at (1, 1, 1), which has all three colors,
before and after `R` (a quarter turn about +X, clockwise seen from the right): its own axes go along with it.

```mermaid
flowchart LR
    subgraph before["Corner at home"]
        hx["own +X"] --> hr["looks RIGHT: red"]
        hy["own +Y"] --> hu["looks UP: white"]
        hz["own +Z"] --> hf["looks FRONT: green"]
    end
    subgraph after["After R"]
        ax["own +X"] --> ar["looks RIGHT: red"]
        ay["own +Y"] --> ab["looks BACK: white"]
        az["own +Z"] --> au["looks UP: green"]
    end
    before -- "turn R" --> after
```

### 3.3 Which stickers a cubie gets

A face gets a sticker **only if it looks out of the cube**, i.e. the cubie is on the outer side of that axis (`Cube::Cube`).
Faces that look inside are `PLASTIC`.

| cubie kind | how many | stickers | example (position) | stickers it carries |
|------------|----------|----------|--------------------|---------------------|
| corner | 8 | 3 | ( 1, 1, 1) | RIGHT red, UP white, FRONT green |
| edge | 12 | 2 | ( 1, 1, 0) | RIGHT red, UP white |
| center | 6 | 1 | ( 0, 0, 1) | FRONT green |
| core | 1 | - | ( 0, 0, 0) | there is no cubie |

8 x 3 + 12 x 2 + 6 x 1 = **54 stickers**, the number in the glossary.

### 3.4 Why integers and 0/1/-1 matrices

A float position or a float rotation would drift: `cos(90 degrees)` is stored as `-0.0000000437`, not `0`, and after hundreds of turns
the error shows. So:

- `x, y, z` are `int`. A layer is "all cubies with the same integer on one axis" (`Cubie::is_in_layer`): no tolerance.
- `quarter_turn()` builds the matrix with `mat4_rotate()` from `my_lib` and **rounds every entry**. The exact answer is an integer,
  so rounding removes the error instead of hiding it. The product of two such matrices is again made of 0, 1 and -1.
- Checked: after **50,000 random moves** every orientation entry is still exactly 0, 1 or -1.

The three counter-clockwise quarter-turn matrices (clockwise is the transpose, which is also the inverse):

```
  about X                about Y                about Z
  [ 1  0  0 ]            [ 0  0  1 ]            [ 0 -1  0 ]
  [ 0  0 -1 ]            [ 0  1  0 ]            [ 1  0  0 ]
  [ 0  1  0 ]            [-1  0  0 ]            [ 0  0  1 ]
  (x,y,z)->(x,-z,y)      (x,y,z)->(z,y,-x)      (x,y,z)->(-y,x,z)
```

---

## 4. What a move does

### 4.1 Which cubies

A move is `{ axis, layer, direction }` (`struct Move`). The layer is the coordinate: `NEGATIVE` = -1, `MIDDLE` = 0,
`POSITIVE` = 1. The cubies of the layer are the ones with `cubie->coordinate(axis) == layer`: 9 cubies out of 26. (For
`xpc`, "axis x, positive layer, clockwise", those are the cubies with `x == 1`.)

### 4.2 The two assignments (`Cube::apply`)

```cpp
const Mat4 turn = quarter_turn(move.axis, move.direction);      // exact: 0, 1, -1
for each cubie in the layer:
    position    = turn * position        // WHERE   (rounded back to ints, exact)
    orientation = turn * orientation     // HOW     (the same matrix, on the LEFT)
```

The same matrix does both jobs. There is no table of "where corner 3 goes", and no separate formula for position that could
disagree with the one for orientation.

### 4.3 Why `turn * orientation` and not `orientation * turn`

`orientation` carries *own axes -> world axes*. A move is a turn **of the world**: it happens after, and about world axes.
"After" is on the left: `turn * orientation`. Writing `orientation * turn` would turn the cubie about its **own** axes, which is
a different physical motion.

The difference is visible with the example of section 5. Edge cubie, first `xpc`, then `ymc`:

```
   T  = turn of xpc   [ 1  0  0 ]          T2 = turn of ymc   [ 0  0 -1 ]
                      [ 0  0  1 ]                             [ 0  1  0 ]
                      [ 0 -1  0 ]                             [ 1  0  0 ]

   correct   T2 * T  = [ 0  1  0 ]      wrong   T * T2 = [ 0  0 -1 ]
                       [ 0  0  1 ]                       [ 1  0  0 ]
                       [ 1  0  0 ]                       [ 0 -1  0 ]
```

With the correct one the white sticker (own Y, column 1) points to world (1, 0, 0) = RIGHT. With the wrong one it would point to
(0, 0, -1) = BACK, where it was before the second move.

### 4.4 The animation, and why nothing jumps when it ends

While a layer turns, the **data does not change at all**. Only the drawing does (`Cubie::draw`):

```
model = layer_rotation * translate(position) * orientation      (a product is read right to left, as GLSL does)
```

```mermaid
flowchart LR
    v["a corner of the cubie<br/>in its own axes"] --> o["1. orientation<br/>turn in place"]
    o --> t["2. translate(position)<br/>carry to its place in the cube"]
    t --> l["3. layer_rotation<br/>swing with the layer"]
    l --> w["place in the world"]
```

`layer_rotation` is `mat4_rotate(axis, angle)`, with the angle growing linearly from 0 to +-90 degrees
(`Turn_Animation::layer_rotation`), and it is applied to the 9 cubies of the layer only.

When the animation reaches 90 degrees, `update()` calls `Cube::apply` **in the same frame**. For that to be invisible, the new
model matrix must equal the old one at 90 degrees. It does, because `G` is a rotation about the origin and
`G * translate(p) = translate(G p) * G`:

```mermaid
flowchart TB
    before["Before the commit<br/>animation finished, data untouched<br/>G · translate(p) · O"]
    after["After the commit<br/>data: position G·p, orientation G·O<br/>translate(G·p) · (G·O)"]
    before -- "equal, because G · translate(p) = translate(G·p) · G" --> after
```

For the edge cubie `p = (1, 1, 0)` and `G` = the turn of `xpc`: `G p = (1, 0, -1)`, which is the new position in section 5.
Checked by rendering both frames for 7 different moves (middle layers and negative layers included): **0 pixels differ**.
A 3% earlier frame differs in 22,000 to 63,000 values, so the test would have noticed.

---

## 5. Which sticker is which: a worked example

### 5.1 The lookup (`Cubie::sticker_looking`)

Question: *what color is the sticker of this cubie that looks towards world direction n?*

`orientation` (call it O) sends each own axis to the world: **column k of O is where own axis k points.** So

- `dot(column k, n) = +1`: own axis k points along n, so the sticker is on own face `2k` (the + end of axis k).
- `dot(column k, n) = -1`: own axis k points against n, so the sticker is on own face `2k+1`.
- `0`: own axis k is perpendicular to n; try the next k. Exactly one k gives +-1.

This is "write n in the cubie's own axes", i.e. multiply n by the inverse of O, and for a rotation the inverse is the
transpose. That is why the code takes dot products with the **columns**.

```mermaid
flowchart LR
    q["Which color looks UP<br/>at position (1, 1, 0)?"] --> find["cubie_at(1, 1, 0)<br/>the cubie that is there"]
    find --> cols["its orientation: where does<br/>each own axis point?<br/>(the columns)"]
    cols --> own["the own axis that points along UP<br/>tells which own face looks UP"]
    own --> color["stickers[that own face]<br/>is the color"]
```

### 5.2 One edge cubie through two moves

The edge cubie whose home is (1, 1, 0): red on its own +X, white on its own +Y, the rest plastic. Numbers printed by the real code:

| after | position | orientation O (rows) | column 0 (own X) | column 1 (own Y) | column 2 (own Z) |
|-------|----------|----------------------|------------------|------------------|------------------|
| solved | (1, 1, 0) | [1 0 0] [0 1 0] [0 0 1] | (1, 0, 0) | (0, 1, 0) | (0, 0, 1) |
| `xpc` (R) | (1, 0, -1) | [1 0 0] [0 0 1] [0 -1 0] | (1, 0, 0) | (0, 0, -1) | (0, 1, 0) |
| then `ymc` (E') | (1, 0, 1) | [0 1 0] [0 0 1] [1 0 0] | (0, 0, 1) | (1, 0, 0) | (0, 1, 0) |

And what each state answers (only the two faces that have a sticker are listed; all others answer PLASTIC):

| state | RIGHT | UP | FRONT | BACK |
|-------|-------|----|-------|------|
| solved | **red** | **white** | plastic | plastic |
| after `xpc` | **red** | plastic | plastic | **white** |
| after `xpc`, `ymc` | **white** | plastic | **red** | plastic |

Spelled out for the middle row, "what looks BACK, n = (0, 0, -1)?" with the columns of `xpc`:

```
  own X: dot((1, 0, 0), n)  =  0      (perpendicular, try the next)
  own Y: dot((0, 0,-1), n)  = +1      own Y points along n  ->  own face 2*1 = UP  ->  stickers[UP] = white
```

Physical check: the white sticker was on top of the right-hand edge. `R` swings the top of the right layer to the back, so white
now looks BACK. Then `E'` (the middle layer, clockwise seen from above) carries what is at the back-right to the front-right,
and what looked BACK now looks RIGHT: white looks RIGHT, and red, which looked RIGHT, now looks FRONT. The table says exactly that.

```mermaid
flowchart LR
    s0["solved<br/>at (1, 1, 0)<br/>white looks UP<br/>red looks RIGHT"] -- "xpc (R)" --> s1["after xpc<br/>at (1, 0, -1)<br/>white looks BACK<br/>red looks RIGHT"]
    s1 -- "ymc (E')" --> s2["after xpc, ymc<br/>at (1, 0, 1)<br/>white looks RIGHT<br/>red looks FRONT"]
```

Nobody copied a color. Two integers and a matrix changed.

### 5.3 A corner, and a center

Corner (1, 1, 1): RIGHT red, UP white, FRONT green. After `xpc` it is at (1, 1, -1) with the same orientation as the edge above,
and it answers RIGHT red, **UP green**, **BACK white**. That is the R move: the front goes up, the top goes back.

A center has one sticker, and when its own face turns, its orientation changes but the sticker keeps looking the same way. So
a cubie being "not turned" (identity orientation) is **not** the test for a solved cube, and neither is "every cubie at home":
middle-layer moves carry the centers around and the cube is still solved if each face has one color. `Cube::is_solved()` tests
exactly that, with the 54 letters.

---

## 6. From the state to the 54 letters (the solver)

### 6.1 `Cube::to_facelets`

The solver wants 54 letters in the order **U R F D L B**, nine per face, row by row as in ckociemba's picture. For each
(face, row, col) the program needs the cubie at one position and then asks it `sticker_looking(face)`, exactly as in section 5:

| face | position of sticker (row, col) |
|------|--------------------------------|
| UP | ( -1+col, 1, -1+row ) |
| RIGHT | ( 1, 1-row, 1-col ) |
| FRONT | ( -1+col, 1-row, 1 ) |
| DOWN | ( -1+col, -1, 1-row ) |
| LEFT | ( -1, 1-row, -1+col ) |
| BACK | ( 1-col, 1-row, -1 ) |

### 6.2 The letter is "the face whose center has this color"

A color is turned into a letter by comparing it with the **current** centers. Reason: `M`, `E` and `S` move the centers. After
one `xmcc` (M) the UP center is blue, the FRONT center white, the DOWN center green and the BACK center yellow, and the 54 letters are

| row | UP | RIGHT | FRONT | DOWN | LEFT | BACK |
|-----|-----|-------|-------|------|------|------|
| 1 | FUF | RRR | DFD | BDB | LLL | UBU |
| 2 | FUF | RRR | DFD | BDB | LLL | UBU |
| 3 | FUF | RRR | DFD | BDB | LLL | UBU |

(white stickers are now called F because white is the color of the FRONT center, blue is called U, and so on). The solver
therefore always sees centers U, R, F, D, L, B and solves the cube *as it is held now*; the moves it answers (`R`, `U2`, ...)
are about positions, so they apply as they are. Test: 25 random scrambles with middle layers, solved 25 of 25.

### 6.3 Letters back to moves (`move_of_face_letter`)

| letter | move | reason |
|--------|------|--------|
| `R` | x, positive, clockwise | R is seen from +X, so clockwise there is clockwise here |
| `U` | y, positive, clockwise | seen from +Y |
| `F` | z, positive, clockwise | seen from +Z |
| `L` | x, negative, **counter**-clockwise | L is seen from -X; clockwise from there is counter-clockwise from +X |
| `D` | y, negative, **counter**-clockwise | same reason |
| `B` | z, negative, **counter**-clockwise | same reason |

`M`, `E`, `S` are not in this table: the solver never writes them. The key table of the group reaches them directly
(`xmcc` = M, `ymcc` = E, `zmc` = S).

---

## 7. How the drawing uses the same data

- Each cubie builds its mesh **once**: 6 faces x 4 corners = 24 vertices, each vertex holding one color, plus one index buffer
  with 36 triangle indices followed by 48 line indices (the same trick as `Project_10_pyramid`). The colors are in the VBO from then on.
- Per frame, for each of the 26 cubies the program uploads one matrix (`u_mvp`) and issues two draw calls (faces, outline).
  Colors are never re-uploaded: a cubie that moved is the same buffer with a different matrix.
- So the GPU does not know there is a "state". It only gets, for every cubie, `projection * view * layer_rotation * translate(position)
  * orientation`.

Who writes the state and who reads it, in one frame loop:

```mermaid
flowchart TD
    keys["key_callback<br/>x y z + numpad, Enter, Space"] --> queue["pending_moves<br/>queue of Move"]
    queue --> anim["Turn_Animation<br/>one move, progress 0 to 1"]
    anim -- "while it turns" --> draw["Cube::draw<br/>layer_rotation on the 9 cubies"]
    anim -- "progress reaches 1" --> apply["Cube::apply<br/>position + orientation of the 9 cubies"]
    apply --> state[("state<br/>26 cubies: x, y, z + orientation")]
    state --> draw
    state --> facelets["Cube::to_facelets<br/>54 letters"]
    facelets --> solver["ckociemba solution()"]
    solver -- "text of face letters" --> parse["parse_sequence<br/>letters to Move"]
    parse --> queue
```

Cost of the operations (26 cubies, so everything is tiny):

| operation | work |
|-----------|------|
| `apply` a move | 26 coordinate tests, 9 pose updates |
| `cubie_at` | up to 26 comparisons (linear search) |
| `to_facelets` | 54 x (search + 3 dot products) + 54 x 6 color comparisons, a few thousand operations |
| draw | 52 draw calls |

---

## 8. Alternatives

### 8.1 What any structure has to do

1. apply a move (and keep exact),
2. give the drawing a pose for every cubie (or a quad for every sticker),
3. animate one layer while the data stays still,
4. answer "which color at (face, row, col)" for the solver and for printing,
5. reset,
6. be explainable in a presentation.

The one in this project is **A**. The rest are what we could have done.

### A. Pose per cubie (our choice)

`x, y, z` + exact orientation matrix + fixed stickers. Described in sections 3 to 7.

- (+) The same data drives logic and drawing. A move is geometry, with no tables.
- (+) Animation is free: only the layer rotation is drawn, the data waits.
- (+) Exact, and it supports every layer, middle ones too, with no extra code.
- (-) A sticker's color is *derived* (position -> cubie -> own face -> color): two lookups to read one letter.
- (-) `cubie_at` is a linear search (irrelevant at 26, but it is there).

### B. Orientation as one small integer (0..23) instead of a matrix

A signed permutation matrix is one of 24 rotations. Number them 0..23 and keep a table `compose[24][24]`.

- (+) Smaller, hashable, printable ("orientation 17"); product is a table lookup; trivially exact.
- (-) The table must be generated or typed, and then nobody sees the rotation any more; the linear algebra that the course teaches
  disappears into an array. Converting back to a matrix is needed for drawing.
- Verdict: a fine optimisation, not worth the extra concept now.

### C. Float matrices only (the tutorial approach)

Each cubie has one `Mat4 model`; a move multiplies it by the rotation. Position is whatever the last column says.

- (+) Shortest code; nothing to keep in sync.
- (-) **Drift**: the matrix is never exactly 0 and 1, and after many moves the cubies slowly shear or slide.
- (-) To pick the layer you must round the position and compare, i.e. a tolerance to tune and eventually get wrong.
- Verdict: our `Mat4` is the same thing, but kept exact with integers on the side.

### D. A grid of pointers: `Cubie *grid[3][3][3]`

The position is the **index**, not a field. A move builds the new grid: `new_grid[turn * p] = grid[p]`
(the 4 corners and 4 edges of the layer go round in 4-cycles; the center of the layer stays).

```mermaid
flowchart LR
    subgraph corners["corners of x = 1, xpc"]
        c1["(1, 1, 1)"] --> c2["(1, 1, -1)"] --> c3["(1, -1, -1)"] --> c4["(1, -1, 1)"] --> c1
    end
    subgraph edges["edges of x = 1, xpc"]
        e1["(1, 1, 0)"] --> e2["(1, 0, -1)"] --> e3["(1, -1, 0)"] --> e4["(1, 0, 1)"] --> e1
    end
```

- (+) `cubie_at(x, y, z)` is one array access. Position has a single source of truth (the index).
- (+) Taking a layer is a slice of the grid, no testing of 26 coordinates.
- (-) The orientation must still be updated per cubie, so this removes only the integers `x, y, z`, not the matrix.
- (-) Drawing needs the position back: loop over the grid and use the index as the translation.
- (-) With raw pointers it is easy to leave a dangling or duplicated pointer in the grid during the shuffle. Use indices into the
  `unique_ptr` vector, and build the new grid in a second array so a move never reads a slot it has already overwritten.
- Verdict: the best small upgrade if `cubie_at` ever matters (it does not at 26). Keep it in mind for the render side.

### E. A map keyed by position: `std::map<Position, Cubie>` (or `unordered_map`)

- (+) Natural if some positions are empty (a puzzle that is not a full cube) and if the size is not fixed.
- (+) `find(position)` reads like the question.
- (-) Keys are `const`. A move must **re-key** 9 entries: `extract` the node, change `node.key()`, `insert` it again (C++17 node
  handles; without them you copy a `Cubie`, which owns GPU objects and cannot be copied).
- (-) The re-keying is **two-phase**: extract all 9 first, then insert. Inserting one at a time can hit a key that belongs to a cubie
  of the same layer that has not moved yet, and `insert` then silently does nothing.
- (-) The key type needs `operator<` or a hash. More code for no gain at 26 elements.
- Verdict: only if the shape of the puzzle becomes variable. The brief for this project says to assume a cube centered at the
  origin, so not now.

### F. One record per sticker: 54 x `{ position, normal, color }`

A move rotates `position` **and** `normal` of every sticker whose position is in the layer. Nothing else.

- (+) The shortest to explain: no orientation matrix, no own faces. "Which color is at (face, row, col)" is a direct search for
  `position == p && normal == n`.
- (+) Exact with integers only (hand-written rotations of three coordinates).
- (-) The cubie disappears. To draw or animate you must regroup the stickers by cubie anyway (or draw 54 separate quads and lose the
  plastic body that shows while a layer turns).
- (-) A cubie's stickers always move together; this stores that fact 2 or 3 times and repeats the rotation for each.
- Verdict: **this is the independent model used by the tests** (section 9): it shares nothing with the orientation matrices.
  It agrees with A after every one of 8,411 random moves.

### G. A facelet array with permutation tables: `std::array<Color, 54>` (Q-002, option A)

Every move is a list of cycles of indices; applying it permutes colors.

- (+) The simplest to print and to give to the solver; no graphics math at all; very fast.
- (-) The tables are long and are where the bugs live. 18 outer moves and 9 middle ones; the middle ones cannot be borrowed from a solver library.
- (-) No cubie identity: to animate a layer you need a mapping from facelet to cubie to mesh, i.e. you rebuild A.
- Verdict: good as an *export* (and that is what `to_facelets` produces), poor as the state of a program that must animate.

### H. The solver's representation: 8 corners and 12 edges (position + twist 0..2 / flip 0..1)

- (+) Compact; one can check legality; it is what real solvers use.
- (-) **Centers do not exist in it.** It cannot represent `M`, `E`, `S`: they would be written as a whole-cube turn plus two outer turns
  (`M = x' R L'`, these three turn about the same axis so they commute) and the whole-cube turn must then be tracked next to the state.
- (-) Colors come from lookup tables; the hardest to explain.
- Verdict: convert to it at the boundary (the solver already does) and do not store it.

### I. A scene graph with a pivot (parents and children)

Standard engine technique: to turn a layer, re-parent its 9 cubies under a temporary node, rotate the node, then bake the node's
transform into each cubie and re-parent them back. This is the "pointers" solution people reach for first.

- (+) Drawing needs no "layer rotation" special case: the engine multiplies parent matrices.
- (-) `my_lib` has no node tree; it would have to be written (parent pointers, traversal, ownership).
- (-) The bake step multiplies floats, so it drifts unless you snap, which brings back the exact matrix of A.
- Verdict: the same effect as our `layer_rotation *` on the left, with more machinery.

### J. Linked stickers: each sticker points to its neighbours

A move rewires about 20 `next` pointers.

- (+) No coordinates and no matrices.
- (-) A wrong pointer corrupts the cube silently and is very hard to debug; you still need geometry to draw it; stickers lose cubie identity.
- Verdict: elegant on paper, miserable to debug. No.

### 8.2 Side by side

| | state stored | a move is | color at (face, row, col) | keeps the cubie (animation) | exact | middle layers | explain it in a talk |
|---|---|---|---|---|---|---|---|
| **A pose per cubie (ours)** | int position + exact matrix | 9 pose updates | search + dot products | yes | yes | yes | medium |
| B orientation index | int position + 0..23 | 9 updates + table | search + table | yes | yes | yes | medium, less linear algebra |
| C float matrices | one `Mat4` | 9 products | round, then as A | yes | **no** | yes | easy, but wrong in the long run |
| D grid of pointers | `Cubie*[3][3][3]` + matrix | permute 8 pointers + 9 matrices | array access + dot products | yes | yes | yes | medium |
| E map by position | `map<Position, Cubie>` + matrix | re-key 9 nodes, two-phase | `find` + dot products | yes | yes | yes | longer |
| F per-sticker records | 54 x (pos, normal, color) | rotate 2 vectors in 27 stickers | direct search | no | yes | yes | **easiest** |
| G facelet array | 54 colors | permutation tables | index | no | yes | needs more tables | easy, tables are long |
| H solver form | 8 + 12 (perm, twist) | table lookups | tables | partly | yes | **no** | hardest |
| I scene graph | node tree | re-parent, rotate, bake | as A | yes | no unless snapped | yes | needs a tree library |
| J linked stickers | pointers between stickers | rewire ~20 pointers | follow pointers | no | yes | yes | hard to debug |

### 8.3 Recommendation

Keep **A**. It is the only one where the structure that is drawn, animated, tested and sent to the solver is the same one.
Two cheap improvements, none needed today:

1. If a lookup ever matters, add a `grid` of **indices** next to the vector (alternative D) and update it inside `apply`. Keep one
   owner of the position, do not let `x, y, z` and `grid` both be writable.
2. Give each color an integer id (0..5, "which face's center it matched at home") instead of comparing `Vec3` values for equality.
   Today `to_facelets` relies on the six face colors and `PLASTIC` being different RGB values, which holds because they are the same
   constants copied around, but a change of palette that makes two of them equal would break it without a warning.

### 8.4 Known weak points of A (so nobody is surprised)

- **Illegal states are representable** (twist one corner by editing `orientation`). Only `apply` and `reset` change the data, so the
  program cannot reach one; and if one were reached, the solver returns `NULL` and `solve()` answers "no solution" (tested: a
  corner twisted in place).
- `cubie_at` returns `nullptr` if a position is empty. A move only permutes the 26 positions, so it never is; `to_facelets`
  relies on that and does not check.
- The model is a 3x3x3 centered at the origin on purpose (the brief). `{-1, 0, 1}` does not extend to other sizes.

---

## 9. How this was verified

A test program (not in the repo) included `main.cpp`, opened a hidden window and checked:

| check | result |
|-------|--------|
| the 18 (axis key, numpad key) pairs queue the move of their name (`xncc` ... `zpc`) | 18 of 18 |
| absolute anchors derived by hand from the glossary: `xpc` (R), `ypc` (U), `zpc` (F), `xncc` (L), `xmcc` (M) on the solved cube give the known 54 letters | 5 of 5 |
| `xpc xmc xnc`, `ypc ymc ync`, `zpc zmc znc` (whole-cube turns): still solved, centers moved to where the glossary says | 3 of 3 |
| move then inverse = solved; four times = solved; `(R U R' U')^6` and `(R U)^105` = solved | pass |
| **independent sticker model** (alternative F) vs the cubie model: 400 random sequences, 8,411 moves, compared after every move | identical |
| 50,000 random moves: all orientation entries exactly 0, 1 or -1, all 26 positions occupied | pass |
| no visible jump when a move is committed (7 moves, middle and negative layers included) | 0 pixels differ |
| the camera aims at the center (it projects to (0.007, 0.000) in screen units) and all 8 outer corners are on screen | pass |
| solver: 25 random scrambles with middle layers solved by applying its moves | 25 of 25 |
| solver: a corner twisted in place (an illegal state) gives "no solution", no crash; `parse_sequence` reads `R U2 F' D L' B2` as `xpc ypc ypc zpcc yncc xnc zncc zncc` | pass |
| Enter on a scrambled cube animates the solution; Enter on a solved cube says so and queues nothing; Enter during a turn waits | pass |

50 of 50 checks. Run on Windows 11 with the portable MinGW of the repository. The real `.exe` starts and shows its fixed title (the list of keys, since the title no longer changes); I could not
send real key presses to its window from the tool, so the keys are tested by calling the same `key_callback` GLFW calls.

---

## 10. Decisions taken that you may want to confirm

The group's key table left these open. Each is one line in `main.cpp`, so changing one is cheap.

| decision | what I did | why |
|----------|-----------|-----|
| what "clockwise around axis x" means | seen from the **positive end** of the axis, towards the center. Counter-clockwise = +90 degrees (the right-hand rule written in `Mat4.hpp`) | one convention for the three layers of an axis; for R, U and F it is the standard clockwise |
| the `z` rows of the table | they follow `x` and `y`: `zncc` = B, `zmcc` = S', `zpcc` = F', `znc` = B', `zmc` = S, `zpc` = F | the table had "..." there |
| "lock x axis" | pressing `x`, `y` or `z` locks that axis **until another is pressed**; it does not need to be held | holding also works |
| animation | linear, 0.35 s per quarter turn, no easing | the structure is Q-005 option B (flat cubies + layer rotation). The handout had `smoothstep`; one function less to read, one line to add back |
| Enter on a solved cube | says "already solved" | the handout meant to, but the solver returns a non-empty sequence of net zero |
| colors | `colors::red, orange, white, yellow, green, blue` from `my_lib`; plastic `dark_grey` | `CLAUDE.md`: colors through `colors::name` |
| the glossary | `docs/rubik/GLOSSARY.md` on `main` is older than the one pasted in the request (no slice moves, no whole-cube turns). I did not touch it | not my file to change |
