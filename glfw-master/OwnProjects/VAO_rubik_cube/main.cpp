#define GLAD_GL_IMPLEMENTATION
#include "_cpp.hpp"
#include "Buffers.hpp"
#include "Mat4.hpp"
#include <GLFW/glfw3.h>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <vector>

#include <utility>

template <typename To, typename From>
[[nodiscard]] constexpr To as(From&& from)
    noexcept(noexcept(static_cast<To>(std::forward<From>(from))))
{
    return static_cast<To>(std::forward<From>(from));
}

using namespace std;

class Camara
{
public:
  float yaw = 0.6f;
  float pitch = 0.5f;
  float distancia = 8.5f;

  float velocidadGiro = 0.03f;// radians per frame
  float pitchMin = -1.5f;
  float pitchMax = 1.5f;

  void actualizar(GLFWwindow *ventana)
  {
    if (glfwGetKey(ventana, GLFW_KEY_LEFT) == GLFW_PRESS) { yaw += velocidadGiro; }
    if (glfwGetKey(ventana, GLFW_KEY_RIGHT) == GLFW_PRESS) { yaw -= velocidadGiro; }
    if (glfwGetKey(ventana, GLFW_KEY_UP) == GLFW_PRESS) { pitch += velocidadGiro; }
    if (glfwGetKey(ventana, GLFW_KEY_DOWN) == GLFW_PRESS) { pitch -= velocidadGiro; }
    if (pitch < pitchMin) { pitch = pitchMin; }
    if (pitch > pitchMax) { pitch = pitchMax; }
  }

  Mat4 obtenerVista() const
  {
    const Vec3 ojo{ distancia * cos(pitch) * sin(yaw),
      distancia * sin(pitch),
      distancia * cos(pitch) * cos(yaw) };
    return mat4_look_at(ojo, Vec3{ 0.0f, 0.0f, 0.0f }, Vec3{ 0.0f, 1.0f, 0.0f });
  }
};


// to be sent to GPU for each corner of a face.
// VAO "attribute" calls read this struct in Cubito::construirGeometria.
class Vertex
{
public:
  Vec3 pos;
  Vec3 color;
};


// ---------------------------------------------------------------------------
//   - coloresCara: order +X -X +Y -Y +Z -Z
//   A vertex holds ONE color, so a corner shared by faces of different colors
//   must exist once PER FACE: 6 faces x 4 corners = 24 vertices
//       [ 36 triangle indices (12 triangles) | 48 outline indices (24 segments) ]
//   and each list is drawn with its own primitive mode:
//       draw_elements(TRIANGLES, 36, 0)    the filled faces
//       draw_elements(LINES,     48, 36)   the outline
// ---------------------------------------------------------------------------
class Cubito
{
public:
  int lx, ly, lz;
  Vec3 coloresCara[6];

  static constexpr float SIZE = 0.95f;

  static constexpr GLsizei INDICES_TRIANGULOS = 36;// 6 faces x 2 triangles x 3
  static constexpr GLsizei INDICES_ARISTAS = 48;// 6 faces x 4 edges x 2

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
  //   - coloresCara: order +X -X +Y -Y +Z -Z


  void dibujar(const Program &programa, const Program &programa_borde, const Mat4 &vistaProyeccion) const
  {
    const Mat4 modelo = mat4_translate(Vec3{ as<float>(lx), as<float>(ly), as<float>(lz) });
    const Mat4 mvp = vistaProyeccion * modelo; // projection * view * model

    // 1) the filled faces
    programa.set_uniform("u_mvp", mvp);
    vao.draw_elements(GL_Draw::TRIANGLES, INDICES_TRIANGULOS, 0);

    // 2) the outline: same vertices, same matrix, other program + LINES.
    programa_borde.set_uniform("u_mvp", mvp);
    programa_borde.set_uniform("u_color", COLOR_BORDE);
    vao.draw_elements(GL_Draw::LINES, INDICES_ARISTAS, INDICES_TRIANGULOS);
  }

private:
  static constexpr Vec3 COLOR_BORDE{ 0.0f, 0.0f, 0.0f };

  Vertex_Array vao;// handles/reads VBO and knows which EBO to use
  Buffer vbo;// the vertices
  Index_Buffer<uint32_t> ebo;// the indices

  // Builds the 24 vertices + the indices of the piece and sends them to the GPU.
  void construirGeometria()
  {
    vector<Vertex> vertices;
    vertices.reserve(24);
    const float h = SIZE * 0.5f;

    // face has 4 corners (a, b, c, d), all with same color.
    auto agregarCara = [&](const Vec3 &a, const Vec3 &b, const Vec3 &c, const Vec3 &d, const Vec3 &color) {
      for (const Vec3 &p : { a, b, c, d }) { vertices.push_back({ p, color }); }
    };

    // The 6 faces in the order +X, -X, +Y, -Y, +Z, -Z. The 4 corners of
    // each face go counter-clockwise seen from outside.
    agregarCara({ h, -h, -h }, { h, h, -h }, { h, h, h }, { h, -h, h }, coloresCara[0]);
    agregarCara({ -h, -h, h }, { -h, h, h }, { -h, h, -h }, { -h, -h, -h }, coloresCara[1]);
    agregarCara({ -h, h, h }, { h, h, h }, { h, h, -h }, { -h, h, -h }, coloresCara[2]);
    agregarCara({ -h, -h, -h }, { h, -h, -h }, { h, -h, h }, { -h, -h, h }, coloresCara[3]);
    agregarCara({ -h, -h, h }, { h, -h, h }, { h, h, h }, { -h, h, h }, coloresCara[4]);
    agregarCara({ h, -h, -h }, { -h, -h, -h }, { -h, h, -h }, { h, h, -h }, coloresCara[5]);

    // The index buffer: two lists back to back.
    vector<uint32_t> indices;
    indices.reserve(INDICES_TRIANGULOS + INDICES_ARISTAS);

    // List 1 (36): each face is the two triangles (a,b,c) and (a,c,d).
    for (uint32_t cara = 0; cara < 6; ++cara) {
      const uint32_t base = 4 * cara;
      indices.insert(indices.end(), { base, base + 1, base + 2, base, base + 2, base + 3 });
    }
    // List 2 (48): each face outlines its own 4 edges (a-b, b-c, c-d, d-a).
    // Every edge of the cube belongs to 2 faces, so it is drawn twice:
    // harmless, and the loop stays obvious.
    for (uint32_t cara = 0; cara < 6; ++cara) {
      const uint32_t base = 4 * cara;
      for (uint32_t i = 0; i < 4; ++i) { indices.insert(indices.end(), { base + i, base + (i + 1) % 4 }); }
    }

    // Send the vertices to the GPU (into the vbo) ...
    vao.attach_vertices(vbo, vertices);
    // ... tell the VAO how to read them: attribute LOCATION N connects to
    // "layout(location = N)" in vertex.glsl ...
    vao.attribute(0, &Vertex::pos);
    vao.attribute(1, &Vertex::color);
    // ... and send the indices to the GPU (into the ebo) and record the ebo
    // inside the VAO. The index TYPE (GL_UNSIGNED_INT) is deduced from
    // Index_Buffer<uint32_t>, never memorized by hand.
    vao.attach_indices(ebo, indices);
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
  vector<Cubito *> cubitos;

  Cubo() { construir(); }
  ~Cubo()
  {
    for (auto *c : cubitos) delete c;
    cubitos.clear();
  }

  void dibujar(const Program &programa, const Program &programa_borde, const Mat4 &vistaProyeccion) const
  {
    for (auto *c : cubitos) { c->dibujar(programa, programa_borde, vistaProyeccion); }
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
Program *programa_ptr;// draws the faces   (vertex.glsl + fragment.glsl)
Program *programa_borde_ptr;// draws the outline (vertex.glsl + fragment_border.glsl)
Cubo *cubo_ptr;
Camara camara;

void init()
{
  // ---- the shaders: embed the .glsl files, compile, link ----------------------
  programa_ptr = new Program{};
  programa_ptr->attach({
    .vertex ={
#embed "vertex.glsl"
   }, .fragment = {
#embed "fragment.glsl"
  } });

  // Same vertex shader; only the fragment shader differs: it ignores the
  // vertex color and paints u_color.
  programa_borde_ptr = new Program{};
  programa_borde_ptr->attach({
    .vertex ={
#embed "vertex.glsl"
   }, .fragment = {
#embed "fragment_border.glsl"
  } });

  // ---- the cube: its 26 cubitos create their own VAO + VBO + EBO --------------
  cubo_ptr = new Cubo{};

  // Without the depth test, a piece drawn later would paint over a nearer one.
  glEnable(GL_DEPTH_TEST);

  // The outline lies EXACTLY on the faces, so lines and faces would "fight" for
  // the same depth (z-fighting) and the outline would flicker or vanish.
  // Polygon offset pushes only the FILLED faces slightly back, so lines win.
  glEnable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(1.0f, 1.0f);

  glLineWidth(2.0f);
}

void display(GLFWwindow *window)
{
  // Keep the viewport and the aspect ratio right even after a resize.
  int width{}, height{};
  glfwGetFramebufferSize(window, &width, &height);
  glViewport(0, 0, width, height);
  const float aspecto = (height > 0) ? as<float>(width) / as<float>(height) : 1.0f;

  glClearColor(0.12f, 0.12f, 0.14f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  camara.actualizar(window);

  const Mat4 proyeccion = mat4_perspective(radians(45.0f), aspecto, 0.1f, 100.0f);
  const Mat4 vistaProyeccion = proyeccion * camara.obtenerVista();

  cubo_ptr->dibujar(*programa_ptr, *programa_borde_ptr, vistaProyeccion);

  glfwSwapBuffers(window);// present the rendered frame
}

int main()
{
  // a. initialize GLFW library,
  if (glfwInit() == 0) {
    cerr << "Failed to initialize GLFW" << endl;
    return -1;
  }

  request_opengl_version();// 4.3 core profile

  // b. instantiates a GLFWwindow,
  GLFWwindow *window = glfwCreateWindow({ .width = 900, .height = 900, .title = "VAO_rubik_cube" });
  if (window == nullptr) {
    cerr << "Failed to create window" << endl;
    glfwTerminate();
    return -1;
  }

  glfwMakeContextCurrent(window);

  // c. load OpenGL function pointers (glad2)
  if (gladLoadGL(glfwGetProcAddress) == 0) { exit(EXIT_FAILURE); }

  // d. calls once "init()": app specific tasks.
  init();

  glfwSwapInterval(1);// enable vsync

  while (not glfwWindowShouldClose(window)) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) { glfwSetWindowShouldClose(window, GLFW_TRUE); }

    display(window);
    glfwPollEvents();
  }

  // Clean up: GPU objects first (they need the OpenGL context), then the window.
  delete cubo_ptr;
  delete programa_borde_ptr;
  delete programa_ptr;
  glfwDestroyWindow(window);
  glfwTerminate();

  return 0;
}
