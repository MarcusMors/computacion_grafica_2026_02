// ============================================================================
// basic_rubik_cube
//
// From the library we use:
//
//   Program        compiles and links the shaders                      (_cpp.hpp)
//   Vertex_Array   a VAO: remembers how to read the vertex buffer      (Buffers.hpp)
//   Buffer         a VBO: the vertex data, in GPU memory               (Buffers.hpp)
//   Vec3           three floats: a position or a color                 (Buffers.hpp)
//
// 1) THE DATA STRUCTURE OF THE CUBE
//
//        Cubo ------ has 26 ------> Cubito
//                                     |- lx, ly, lz       logical position, each one in {-1, 0, 1}
//                                     |- coloresCara[6]   color of each face: +X -X +Y -Y +Z -Z
//                                     `- vao + vbo         its own 36 vertices, in the GPU
//
//    A face has color only if it looks OUTWARD from the big cube (x == 1 is the
//    right face, and so on); the faces that look inward are black.
//    The 27th position, (0, 0, 0), is the invisible core: it is not built.
//
// 2) HOW THE PROGRAM TALKS TO THE SHADERS
//
//    vertex.glsl + fragment.glsl --Program::attach()--> one shader program
//
//    per VERTEX (attributes; they travel VBO -> VAO -> vertex shader):
//        location 0   a_pos     <-  Vertex::pos
//        location 1   a_color   <-  Vertex::color
//    per DRAW CALL (uniform; one value for all the vertices of the call):
//        u_mvp = projection * view * model      see Cubito::dibujar()
//
// Controls: the four arrow keys orbit the camera around the cube. Esc quits.
// ============================================================================

#define GLAD_GL_IMPLEMENTATION
#include "_cpp.hpp"
#include "Buffers.hpp"
#include <GLFW/glfw3.h>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>


// ---------------------------------------------------------------------------
// 4x4 matrices. We keep the 16 floats in COLUMN-MAJOR order because that is
// the order OpenGL expects in glUniformMatrix4fv.
// ---------------------------------------------------------------------------

class Matriz4
{
public:
  float valores[16];

  // The identity matrix (1 on the diagonal): "do nothing".
  static Matriz4 identidad()
  {
    Matriz4 r;
    for (int i = 0; i < 16; ++i) r.valores[i] = 0.0f;
    r.valores[0] = 1.0f;
    r.valores[5] = 1.0f;
    r.valores[10] = 1.0f;
    r.valores[15] = 1.0f;
    return r;
  }

  // Classic 4x4 matrix product: first b is applied, then a.
  static Matriz4 multiplicar(const Matriz4 &a, const Matriz4 &b)
  {
    Matriz4 r;
    for (int col = 0; col < 4; ++col) {
      for (int fila = 0; fila < 4; ++fila) {
        float suma = 0.0f;
        for (int k = 0; k < 4; ++k) { suma += a.valores[k * 4 + fila] * b.valores[col * 4 + k]; }
        r.valores[col * 4 + fila] = suma;
      }
    }
    return r;
  }

  // Pure translation: moves an object to another position.
  static Matriz4 traslacion(float x, float y, float z)
  {
    Matriz4 r = identidad();
    r.valores[12] = x;
    r.valores[13] = y;
    r.valores[14] = z;
    return r;
  }

  // Perspective projection: what is far away looks smaller.
  static Matriz4 perspectiva(float fovRad, float aspecto, float cercano, float lejano)
  {
    Matriz4 r;
    for (int i = 0; i < 16; ++i) r.valores[i] = 0.0f;
    float f = 1.0f / std::tan(fovRad / 2.0f);
    r.valores[0] = f / aspecto;
    r.valores[5] = f;
    r.valores[10] = (lejano + cercano) / (cercano - lejano);
    r.valores[11] = -1.0f;
    r.valores[14] = (2.0f * lejano * cercano) / (cercano - lejano);
    return r;
  }

  // View matrix: puts the camera at (ex,ey,ez) looking at (cx,cy,cz).
  // We build the 3 camera axes (right, up, forward) from that direction.
  static Matriz4 LookAt(float ex, float ey, float ez, float cx, float cy, float cz)
  {
    float fx = cx - ex, fy = cy - ey, fz = cz - ez;
    float fl = std::sqrt(fx * fx + fy * fy + fz * fz);
    fx /= fl;
    fy /= fl;
    fz /= fl;

    // right = forward x up   (the world's up is (0, 1, 0))
    float rx = fy * 0.0f - fz * 1.0f;
    float ry = fz * 0.0f - fx * 0.0f;
    float rz = fx * 1.0f - fy * 0.0f;
    float rl = std::sqrt(rx * rx + ry * ry + rz * rz);
    rx /= rl;
    ry /= rl;
    rz /= rl;

    // the true up, recomputed = right x forward
    float ux = ry * fz - rz * fy;
    float uy = rz * fx - rx * fz;
    float uz = rx * fy - ry * fx;

    Matriz4 r = identidad();
    r.valores[0] = rx;
    r.valores[4] = ry;
    r.valores[8] = rz;
    r.valores[1] = ux;
    r.valores[5] = uy;
    r.valores[9] = uz;
    r.valores[2] = -fx;
    r.valores[6] = -fy;
    r.valores[10] = -fz;
    r.valores[12] = -(rx * ex + ry * ey + rz * ez);
    r.valores[13] = -(ux * ex + uy * ey + uz * ez);
    r.valores[14] = (fx * ex + fy * ey + fz * ez);
    return r;
  }
};


// ---------------------------------------------------------------------------
// Orbit camera: it always looks at the origin (the center of the cube). It is
// described by two angles (yaw, pitch) and a distance.
// ---------------------------------------------------------------------------
class Camara
{
public:
  float yaw = 0.6f;
  float pitch = 0.5f;
  float distancia = 8.5f;

  float velocidadGiro = 0.03f;// radians per frame while an arrow is held
  float pitchMin = -1.5f;// limits, so the camera never flips over
  float pitchMax = 1.5f;

  // Reads the arrow keys (polling: "is this key down RIGHT NOW?") and turns.
  void actualizar(GLFWwindow *ventana)
  {
    if (glfwGetKey(ventana, GLFW_KEY_LEFT) == GLFW_PRESS) yaw += velocidadGiro;
    if (glfwGetKey(ventana, GLFW_KEY_RIGHT) == GLFW_PRESS) yaw -= velocidadGiro;
    if (glfwGetKey(ventana, GLFW_KEY_UP) == GLFW_PRESS) pitch += velocidadGiro;
    if (glfwGetKey(ventana, GLFW_KEY_DOWN) == GLFW_PRESS) pitch -= velocidadGiro;
    if (pitch < pitchMin) pitch = pitchMin;
    if (pitch > pitchMax) pitch = pitchMax;
  }

  Matriz4 obtenerVista() const
  {
    float ex = distancia * std::cos(pitch) * std::sin(yaw);
    float ey = distancia * std::sin(pitch);
    float ez = distancia * std::cos(pitch) * std::cos(yaw);
    return Matriz4::LookAt(ex, ey, ez, 0.0f, 0.0f, 0.0f);
  }
};


// What we send to the GPU for each corner of a face: where it is and its color.
// The VAO "attribute" calls below read this struct (see Cubito::construirGeometria).
struct Vertex
{
  Vec3 pos;
  Vec3 color;
};


// ---------------------------------------------------------------------------
// A Cubito is one of the 26 visible pieces of the Rubik's cube.
//   - lx, ly, lz:   its logical position, each coordinate in {-1, 0, 1}
//   - coloresCara:  the colors of its 6 faces, in the order +X -X +Y -Y +Z -Z
//   - vao, vbo:     its geometry in the GPU (library classes: they create the
//                   OpenGL objects in their constructor and delete them in
//                   their destructor, so we never call glGen*/glDelete* here)
// Its geometry is a small cube of side TAMANIO centered on its own origin; the
// logical position is applied later, as a translation (the model matrix).
// ---------------------------------------------------------------------------
class Cubito
{
public:
  int lx, ly, lz;
  Vec3 coloresCara[6];

  // A bit smaller than 1, to leave a thin gap between the pieces.
  static constexpr float TAMANIO = 0.95f;

  // 6 faces x 2 triangles x 3 vertices
  static constexpr GLsizei CANTIDAD_VERTICES = 36;

  Cubito(int x,
    int y,
    int z,
    const Vec3 &derecha,
    const Vec3 &izquierda,
    const Vec3 &arriba,
    const Vec3 &abajo,
    const Vec3 &frente,
    const Vec3 &atras)
    : lx(x), ly(y), lz(z), coloresCara{ derecha, izquierda, arriba, abajo, frente, atras }
  { construirGeometria(); }

  // Draws this piece. THIS is where the program talks to the vertex shader:
  //   1. build u_mvp = projection * view * model   (model = move to (lx,ly,lz))
  //   2. upload it to the uniform:  glUniformMatrix4fv(location, ...)
  //   3. draw: the VAO feeds the attributes (a_pos, a_color) vertex by vertex
  // The shader program must already be in use (display() calls use() once).
  void dibujar(GLint ubicacion_mvp, const Matriz4 &vistaProyeccion) const
  {
    const Matriz4 modelo = Matriz4::traslacion((float)lx, (float)ly, (float)lz);
    const Matriz4 mvp = Matriz4::multiplicar(vistaProyeccion, modelo);

    glUniformMatrix4fv(ubicacion_mvp, 1, GL_FALSE, mvp.valores);

    vao.draw_arrays(GL_Draw::TRIANGLES, CANTIDAD_VERTICES, 0);
  }

private:
  Vertex_Array vao;// knows how to read the vbo (which attribute is where)
  Buffer vbo;// the vertices themselves

  // Builds the 36 vertices of the piece and sends them to the GPU.
  void construirGeometria()
  {
    std::vector<Vertex> vertices;
    vertices.reserve(CANTIDAD_VERTICES);
    const float h = TAMANIO * 0.5f;

    // A face is a square: 4 corners (a, b, c, d) = 2 triangles (a,b,c) and
    // (a,c,d). Every vertex of the face gets the SAME color, so the face is
    // one plain color.
    auto agregarCara = [&](const Vec3 &a, const Vec3 &b, const Vec3 &c, const Vec3 &d, const Vec3 &color) {
      for (const Vec3 &p : { a, b, c, a, c, d }) { vertices.push_back({ p, color }); }
    };

    // The 6 faces in the order +X, -X, +Y, -Y, +Z, -Z. The 4 corners of
    // each face go counter-clockwise seen from outside.
    agregarCara({ h, -h, -h }, { h, h, -h }, { h, h, h }, { h, -h, h }, coloresCara[0]);
    agregarCara({ -h, -h, h }, { -h, h, h }, { -h, h, -h }, { -h, -h, -h }, coloresCara[1]);
    agregarCara({ -h, h, h }, { h, h, h }, { h, h, -h }, { -h, h, -h }, coloresCara[2]);
    agregarCara({ -h, -h, -h }, { h, -h, -h }, { h, -h, h }, { -h, -h, h }, coloresCara[3]);
    agregarCara({ -h, -h, h }, { h, -h, h }, { h, h, h }, { -h, h, h }, coloresCara[4]);
    agregarCara({ h, -h, -h }, { -h, -h, -h }, { -h, h, -h }, { h, h, -h }, coloresCara[5]);

    // Send the vertices to the GPU (into the vbo) ...
    vao.attach_vertices(vbo, vertices);
    // ... and tell the VAO how to read them: attribute LOCATION N connects
    // to "layout(location = N)" in vertex.glsl.
    vao.attribute(0, &Vertex::pos);
    vao.attribute(1, &Vertex::color);
  }
};


// ---------------------------------------------------------------------------
// The Cubo holds the 26 cubitos and knows how to build them with the right
// colors. The rule is simple: the face of a cubito has color only if it looks
// OUTWARD from the big cube. If it looks inward it is black (never visible).
// ---------------------------------------------------------------------------
class Cubo
{
public:
  std::vector<Cubito *> cubitos;

  Cubo() { construir(); }
  ~Cubo()
  {
    for (auto *c : cubitos) delete c;
    cubitos.clear();
  }

  void dibujar(GLint ubicacion_mvp, const Matriz4 &vistaProyeccion) const
  {
    for (auto *c : cubitos) c->dibujar(ubicacion_mvp, vistaProyeccion);
  }

private:
  // Standard Rubik colors, RGB in 0..1
  static constexpr Vec3 BLANCO{ 0.95f, 0.95f, 0.95f };
  static constexpr Vec3 AMARILLO{ 0.95f, 0.85f, 0.10f };
  static constexpr Vec3 VERDE{ 0.10f, 0.65f, 0.20f };
  static constexpr Vec3 AZUL{ 0.10f, 0.30f, 0.85f };
  static constexpr Vec3 ROJO{ 0.85f, 0.10f, 0.10f };
  static constexpr Vec3 NARANJA{ 0.95f, 0.50f, 0.10f };
  static constexpr Vec3 NEGRO{ 0.05f, 0.05f, 0.05f };

  // Visits the 27 positions (x, y, z in {-1, 0, 1}), skips the central one
  // (the invisible core) and creates the other 26 cubitos.
  void construir()
  {
    cubitos.reserve(26);
    for (int x = -1; x <= 1; ++x)
      for (int y = -1; y <= 1; ++y)
        for (int z = -1; z <= 1; ++z) {
          if (x == 0 && y == 0 && z == 0) continue;

          // If the coordinate is 1 or -1 on that axis, the matching
          // face looks outward and gets a color.
          const Vec3 &derecha = (x == 1) ? ROJO : NEGRO;
          const Vec3 &izquierda = (x == -1) ? NARANJA : NEGRO;
          const Vec3 &arriba = (y == 1) ? BLANCO : NEGRO;
          const Vec3 &abajo = (y == -1) ? AMARILLO : NEGRO;
          const Vec3 &frente = (z == 1) ? VERDE : NEGRO;
          const Vec3 &atras = (z == -1) ? AZUL : NEGRO;

          cubitos.push_back(new Cubito(x, y, z, derecha, izquierda, arriba, abajo, frente, atras));
        }
  }
};


// Objects are created with new/delete (not as plain globals) because their
// constructors call glGen*, which needs an active OpenGL context.
Program *programa_ptr;// the shader program: vertex.glsl + fragment.glsl
Cubo *cubo_ptr;
Camara camara;
GLint ubicacion_mvp;// where the uniform "u_mvp" lives inside the program

void init()
{
  // ---- 1. the shaders: embed the two .glsl files, compile, link -------------
  programa_ptr = new Program{};
  programa_ptr->attach({
    .vertex ={
#embed "vertex.glsl"
   }, .fragment = {
#embed "fragment.glsl"
  } });

  // ---- 2. find the uniform ONCE (asking OpenGL every frame would be a waste) ----
  // The old, manual way: Program::id is the OpenGL name of the program.
  ubicacion_mvp = glGetUniformLocation(programa_ptr->id, "u_mvp");
  if (ubicacion_mvp == -1) {
    std::cerr << "warning: uniform \"u_mvp\" not found (typo, or the shader does not use it)" << std::endl;
  }

  // ---- 3. the cube: its 26 cubitos create their own VAO + VBO -----------------
  cubo_ptr = new Cubo{};

  // Without the depth test, a piece drawn later would paint over a nearer one.
  glEnable(GL_DEPTH_TEST);
}

void display(GLFWwindow *window)
{
  // Keep the viewport and the aspect ratio right even after a resize.
  int width{}, height{};
  glfwGetFramebufferSize(window, &width, &height);
  glViewport(0, 0, width, height);
  const float aspecto = (height > 0) ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;

  glClearColor(0.12f, 0.12f, 0.14f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  camara.actualizar(window);

  const Matriz4 proyeccion = Matriz4::perspectiva(45.0f * 3.14159265f / 180.0f, aspecto, 0.1f, 100.0f);
  const Matriz4 vistaProyeccion = Matriz4::multiplicar(proyeccion, camara.obtenerVista());

  // glUniform* sends the value to the program that is IN USE right now, so we
  // activate ours once, before the 26 cubitos.
  programa_ptr->use();
  cubo_ptr->dibujar(ubicacion_mvp, vistaProyeccion);

  glfwSwapBuffers(window);// present the rendered frame
}

int main()
{
  // a. initialize GLFW library,
  if (glfwInit() == 0) {
    std::cerr << "Failed to initialize GLFW" << std::endl;
    return -1;
  }

  request_opengl_version();// 4.3 core profile

  // b. instantiates a GLFWwindow,
  GLFWwindow *window = glfwCreateWindow({ .width = 900, .height = 900, .title = "basic_rubik_cube" });
  if (window == nullptr) {
    std::cerr << "Failed to create window" << std::endl;
    glfwTerminate();
    return -1;
  }

  glfwMakeContextCurrent(window);

  // c. load OpenGL function pointers (glad2)
  if (gladLoadGL(glfwGetProcAddress) == 0) { exit(EXIT_FAILURE); }

  // d. calls once "init()": put here app specific tasks.
  init();

  glfwSwapInterval(1);// enable vsync

  // Main loop
  while (not glfwWindowShouldClose(window)) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) { glfwSetWindowShouldClose(window, GLFW_TRUE); }

    // e. repeatedly calls "display()": draws code into GLFWwindow.
    display(window);
    glfwPollEvents();
  }

  // Clean up: GPU objects first (they need the OpenGL context), then the window.
  delete cubo_ptr;
  delete programa_ptr;
  glfwDestroyWindow(window);
  glfwTerminate();

  return 0;
}
