#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>

// El solver es opcional. No incluimos "search.h" a secas porque en
// MinGW/Windows existe otro <search.h> (POSIX) que no declara solution().
// CMake puede definir RUBIK_WITH_SOLVER=1; si no, lo detectamos por la
// ruta unica de ckociemba dentro de deps.
#ifndef RUBIK_WITH_SOLVER
#  if defined(__has_include)
#    if __has_include("ckociemba/include/search.h")
#      define RUBIK_WITH_SOLVER 1
#    else
#      define RUBIK_WITH_SOLVER 0
#    endif
#  else
#    define RUBIK_WITH_SOLVER 0
#  endif
#endif

#if RUBIK_WITH_SOLVER
extern "C" {
// Misma firma que ckociemba/include/search.h.
char* solution(char* facelets, int maxDepth, long timeOut, int useSeparator, const char* cache_dir);
}
#endif

const unsigned int ANCHO = 900;
const unsigned int ALTO  = 900;

constexpr float PI = 3.14159265f;


// Clase para matrices 4x4. Internamente guardamos los 16 floats
// en column-major porque es el orden que OpenGL espera en glUniformMatrix4fv.
class Matriz4 {
public:
    float valores[16];

    // Crea la matriz identidad (diagonal en 1)
    static Matriz4 identidad() {
        Matriz4 r;
        for (int i = 0; i < 16; ++i) r.valores[i] = 0.0f;
        r.valores[0]  = 1.0f;
        r.valores[5]  = 1.0f;
        r.valores[10] = 1.0f;
        r.valores[15] = 1.0f;
        return r;
    }

    // Multiplicacion clasica de matrices 4x4
    static Matriz4 multiplicar(const Matriz4& a, const Matriz4& b) {
        Matriz4 r;
        for (int col = 0; col < 4; ++col) {
            for (int fila = 0; fila < 4; ++fila) {
                float suma = 0.0f;
                for (int k = 0; k < 4; ++k) {
                    suma += a.valores[k * 4 + fila] * b.valores[col * 4 + k];
                }
                r.valores[col * 4 + fila] = suma;
            }
        }
        return r;
    }

    // Matriz de traslacion pura (mueve un objeto a otra posicion)
    static Matriz4 traslacion(float x, float y, float z) {
        Matriz4 r = identidad();
        r.valores[12] = x;
        r.valores[13] = y;
        r.valores[14] = z;
        return r;
    }

    // Rotacion alrededor del eje X. El angulo va en radianes.
    static Matriz4 rotacionX(float angulo) {
        Matriz4 r = identidad();
        const float c = std::cos(angulo);
        const float s = std::sin(angulo);
        r.valores[5]  = c;
        r.valores[6]  = s;
        r.valores[9]  = -s;
        r.valores[10] = c;
        return r;
    }

    // Version exacta para +/-90 grados: solo usa 0, 1 y -1,
    // asi el estado no acumula error de punto flotante.
    // signo = +1 -> +90 grados; signo = -1 -> -90 grados.
    static Matriz4 rotacionX90(int signo) {
        Matriz4 r = identidad();
        if (signo > 0) {
            r.valores[5]  = 0.0f;
            r.valores[6]  = 1.0f;
            r.valores[9]  = -1.0f;
            r.valores[10] = 0.0f;
        } else {
            r.valores[5]  = 0.0f;
            r.valores[6]  = -1.0f;
            r.valores[9]  = 1.0f;
            r.valores[10] = 0.0f;
        }
        return r;
    }

    // Rotacion alrededor del eje Y. El angulo va en radianes.
    static Matriz4 rotacionY(float angulo) {
        Matriz4 r = identidad();
        const float c = std::cos(angulo);
        const float s = std::sin(angulo);
        r.valores[0]  = c;
        r.valores[2]  = -s;
        r.valores[8]  = s;
        r.valores[10] = c;
        return r;
    }

    // Rotacion alrededor del eje Z. El angulo va en radianes.
    static Matriz4 rotacionZ(float angulo) {
        Matriz4 r = identidad();
        const float c = std::cos(angulo);
        const float s = std::sin(angulo);
        r.valores[0] = c;
        r.valores[1] = s;
        r.valores[4] = -s;
        r.valores[5] = c;
        return r;
    }

    // Version exacta de Y para +/-90 grados.
    static Matriz4 rotacionY90(int signo) {
        Matriz4 r = identidad();
        if (signo > 0) {
            r.valores[0] = 0.0f;
            r.valores[2] = -1.0f;
            r.valores[8] = 1.0f;
            r.valores[10] = 0.0f;
        } else {
            r.valores[0] = 0.0f;
            r.valores[2] = 1.0f;
            r.valores[8] = -1.0f;
            r.valores[10] = 0.0f;
        }
        return r;
    }

    // Version exacta de Z para +/-90 grados.
    static Matriz4 rotacionZ90(int signo) {
        Matriz4 r = identidad();
        if (signo > 0) {
            r.valores[0] = 0.0f;
            r.valores[1] = 1.0f;
            r.valores[4] = -1.0f;
            r.valores[5] = 0.0f;
        } else {
            r.valores[0] = 0.0f;
            r.valores[1] = -1.0f;
            r.valores[4] = 1.0f;
            r.valores[5] = 0.0f;
        }
        return r;
    }

    // Elige el eje: 0 = X, 1 = Y, 2 = Z.
    static Matriz4 rotacionEje(int eje, float angulo) {
        if (eje == 0) return rotacionX(angulo);
        if (eje == 1) return rotacionY(angulo);
        return rotacionZ(angulo);
    }

    // Version exacta +/-90 grados para cualquiera de los tres ejes.
    static Matriz4 rotacion90(int eje, int signo) {
        if (eje == 0) return rotacionX90(signo);
        if (eje == 1) return rotacionY90(signo);
        return rotacionZ90(signo);
    }

    // Matriz de proyeccion en perspectiva (para que lo lejano se vea mas chico)
    static Matriz4 perspectiva(float fovRad, float aspecto, float cercano, float lejano) {
        Matriz4 r;
        for (int i = 0; i < 16; ++i) r.valores[i] = 0.0f;
        float f = 1.0f / std::tan(fovRad / 2.0f);
        r.valores[0]  = f / aspecto;
        r.valores[5]  = f;
        r.valores[10] = (lejano + cercano) / (cercano - lejano);
        r.valores[11] = -1.0f;
        r.valores[14] = (2.0f * lejano * cercano) / (cercano - lejano);
        return r;
    }

    // Matriz de vista: coloca la camara en (ex,ey,ez) mirando a (cx,cy,cz).
    // Calculamos los 3 ejes (right, up, forward) a partir de esa direccion.
    static Matriz4 LookAt(float ex, float ey, float ez, float cx, float cy, float cz) {
        float fx = cx - ex, fy = cy - ey, fz = cz - ez;
        float fl = std::sqrt(fx * fx + fy * fy + fz * fz);
        fx /= fl; fy /= fl; fz /= fl;

        // right = forward x up (up del mundo = 0,1,0)
        float rx = fy * 0.0f - fz * 1.0f;
        float ry = fz * 0.0f - fx * 0.0f;
        float rz = fx * 1.0f - fy * 0.0f;
        float rl = std::sqrt(rx * rx + ry * ry + rz * rz);
        rx /= rl; ry /= rl; rz /= rl;

        // up recalculado = right x forward
        float ux = ry * fz - rz * fy;
        float uy = rz * fx - rx * fz;
        float uz = rx * fy - ry * fx;

        Matriz4 r = identidad();
        r.valores[0]  = rx;   r.valores[4]  = ry;   r.valores[8]  = rz;
        r.valores[1]  = ux;   r.valores[5]  = uy;   r.valores[9]  = uz;
        r.valores[2]  = -fx;  r.valores[6]  = -fy;  r.valores[10] = -fz;
        r.valores[12] = -(rx * ex + ry * ey + rz * ez);
        r.valores[13] = -(ux * ex + uy * ey + uz * ez);
        r.valores[14] =  (fx * ex + fy * ey + fz * ez);
        return r;
    }
};


// Shader de vertices: recibe posicion y color por vertice.
// uMVP es la matriz combinada (proyeccion * vista * modelo) que transforma
// cada vertice a coordenadas de pantalla.
const char* vertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aColor;
uniform mat4 uMVP;
out vec3 ourColor;
void main() {
    gl_Position = uMVP * vec4(aPos, 1.0);
    ourColor = aColor;
}
)";

// Shader de fragmentos: solo devuelve el color interpolado.
const char* fragmentShaderSource = R"(
#version 330 core
out vec4 FragColor;
in vec3 ourColor;
void main() {
    FragColor = vec4(ourColor, 1.0);
}
)";


// Camara orbitatoria: siempre mira al origen. Se parametriza con dos
// angulos (yaw, pitch) y una distancia. Se controla solo con las flechas
// del teclado.
class Camara {
public:
    float yaw   = 0.6f;
    float pitch = 0.5f;
    float distancia = 8.5f;

    // Cuanto gira la camara por frame mientras se mantiene una flecha
    float velocidadGiro = 0.03f;

    // Limites para que la camara no se voltee
    float pitchMin = -1.5f;
    float pitchMax =  1.5f;

    // Aplica un giro pequenio en yaw/pitch y respeta los limites
    void girar(float dYaw, float dPitch) {
        yaw   += dYaw;
        pitch += dPitch;
        if (pitch < pitchMin) pitch = pitchMin;
        if (pitch > pitchMax) pitch = pitchMax;
    }

    // Devuelve la matriz de vista calculada desde la posicion actual
    Matriz4 obtenerVista() const {
        float ex = distancia * std::cos(pitch) * std::sin(yaw);
        float ey = distancia * std::sin(pitch);
        float ez = distancia * std::cos(pitch) * std::cos(yaw);
        return Matriz4::LookAt(ex, ey, ez, 0.0f, 0.0f, 0.0f);
    }
};


// Un movimiento de capa:
//   eje    0 = X, 1 = Y, 2 = Z
//   capa   -1, 0 o +1 (0 es una capa media: M, E o S)
//   sentido +1 = +90 grados, -1 = -90 grados sobre el eje positivo
struct Movimiento {
    int eje = 0;
    int capa = 0;
    int sentido = 1;
};


// Un Cubito es una de las 26 piezas del cubo Rubik.
// Almacenamos:
//   - su posicion logica (lx, ly, lz) con cada coordenada en {-1, 0, 1}
//   - su posicion original (ox, oy, oz), para poder hacer reset
//   - su orientacion actual (una matriz de rotacion exacta 0, 1 o -1)
//   - los colores de sus 6 caras (en orden +X, -X, +Y, -Y, +Z, -Z)
//   - los IDs de VAO/VBO de su geometria en la GPU
// La geometria de cada cubito es un cubo pequenio de lado TAMANIO,
// centrado en su origen local. La matriz modelo es traslacion * rotacion.
class Cubito {
public:
    int lx, ly, lz;
    int ox, oy, oz;
    Matriz4 rotacion = Matriz4::identidad();
    float coloresCara[6][3];

    unsigned int VAO = 0;
    unsigned int VBO = 0;
    int cantidadVertices = 0;

    // Buffer aparte para las 12 aristas del cubito. Asi no se dibujan
    // las diagonales de los triangulos ni se repiten aristas.
    unsigned int VAOAristas = 0;
    unsigned int VBOAristas = 0;
    int cantidadVerticesAristas = 0;

    // Lado del cubito. Es un poco menor que 1 para dejar un pequenio
    // espacio entre cubitos y que se vea la separacion negra.
    static constexpr float TAMANIO = 0.98f;

    Cubito(int x, int y, int z, const float derecha[3], const float izquierda[3], const float arriba[3],  const float abajo[3], const float frente[3],  const float atras[3]) : lx(x), ly(y), lz(z), ox(x), oy(y), oz(z) {
        // Copiamos los colores a nuestro arreglo interno para que el
        // cubito sea duenio de su propia informacion.
        for (int i = 0; i < 3; ++i) {
            coloresCara[0][i] = derecha[i];
            coloresCara[1][i] = izquierda[i];
            coloresCara[2][i] = arriba[i];
            coloresCara[3][i] = abajo[i];
            coloresCara[4][i] = frente[i];
            coloresCara[5][i] = atras[i];
        }
        construirGeometria();
    }

    ~Cubito() {
        if (VBOAristas) glDeleteBuffers(1, &VBOAristas);
        if (VAOAristas) glDeleteVertexArrays(1, &VAOAristas);
        if (VBO) glDeleteBuffers(1, &VBO);
        if (VAO) glDeleteVertexArrays(1, &VAO);
    }

    // Dice si este cubito pertenece a la capa que se quiere girar.
    bool enCapa(int eje, int capa) const {
        if (eje == 0) return lx == capa;
        if (eje == 1) return ly == capa;
        return lz == capa;
    }

    // Dibuja el cubito sin ninguna rotacion de capa.
    void dibujar(unsigned int shader, const Matriz4& vistaProyeccion) const {
        dibujar(shader, vistaProyeccion, Matriz4::identidad());
    }

    // Dibuja el cubito. `rotacionCapa` es la rotacion temporal que se aplica
    // a los 9 cubitos de la capa mientras dura la animacion. Cuando no hay
    // animacion se pasa la identidad.
    void dibujar(unsigned int shader, const Matriz4& vistaProyeccion, const Matriz4& rotacionCapa) const {
        Matriz4 modelo = Matriz4::multiplicar(Matriz4::traslacion((float)lx, (float)ly, (float)lz), rotacion);
        modelo = Matriz4::multiplicar(rotacionCapa, modelo);
        Matriz4 mvp = Matriz4::multiplicar(vistaProyeccion, modelo);

        glUseProgram(shader);
        int loc = glGetUniformLocation(shader, "uMVP");
        glUniformMatrix4fv(loc, 1, GL_FALSE, mvp.valores);

        // Caras rellenas.
        glBindVertexArray(VAO);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glDrawArrays(GL_TRIANGLES, 0, cantidadVertices);

        // Solo las 12 aristas, sin diagonales ni aristas repetidas.
        glBindVertexArray(VAOAristas);
        glDrawArrays(GL_LINES, 0, cantidadVerticesAristas);
    }

private:
    // Construye la geometria del cubito (6 caras como triangulos)
    // y la sube a la GPU. No confundir con las capas del Rubik.
    void construirGeometria() {
        std::vector<float> datos;
        datos.reserve(6 * 6 * 6);
        float h = TAMANIO * 0.5f;

        // Agrega una cara como dos triangulos. Cada vertice lleva
        // posicion (3 floats) y color (3 floats).
        auto agregarCara = [&](float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz, float dx, float dy, float dz, const float color[3]) {
            datos.insert(datos.end(), { ax, ay, az, color[0], color[1], color[2] });
            datos.insert(datos.end(), { bx, by, bz, color[0], color[1], color[2] });
            datos.insert(datos.end(), { cx, cy, cz, color[0], color[1], color[2] });
            datos.insert(datos.end(), { ax, ay, az, color[0], color[1], color[2] });
            datos.insert(datos.end(), { cx, cy, cz, color[0], color[1], color[2] });
            datos.insert(datos.end(), { dx, dy, dz, color[0], color[1], color[2] });
        };

        // Las 6 caras del cubo, en orden +X, -X, +Y, -Y, +Z, -Z.
        // Los 4 vertices de cada cara estan en sentido antihorario
        // visto desde afuera.
        agregarCara( h,-h,-h,   h, h,-h,   h, h, h,   h,-h, h,  coloresCara[0]);
        agregarCara(-h,-h, h,  -h, h, h,  -h, h,-h,  -h,-h,-h,  coloresCara[1]);
        agregarCara(-h, h, h,   h, h, h,   h, h,-h,  -h, h,-h,  coloresCara[2]);
        agregarCara(-h,-h,-h,   h,-h,-h,   h,-h, h,  -h,-h, h,  coloresCara[3]);
        agregarCara(-h,-h, h,   h,-h, h,   h, h, h,  -h, h, h,  coloresCara[4]);
        agregarCara( h,-h,-h,  -h,-h,-h,  -h, h,-h,   h, h,-h,  coloresCara[5]);

        cantidadVertices = (int)(datos.size() / 6);

        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, datos.size() * sizeof(float), datos.data(), GL_STATIC_DRAW);

        // Atributo 0: posicion
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        // Atributo 1: color
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);

        // Buffer de aristas: 8 esquinas, 12 aristas, 24 vertices.
        const float v[8][3] = {
            { -h, -h, -h }, {  h, -h, -h }, {  h,  h, -h }, { -h,  h, -h },
            { -h, -h,  h }, {  h, -h,  h }, {  h,  h,  h }, { -h,  h,  h }
        };
        const int aristas[12][2] = {
            { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, // z = -h
            { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 }, // z = +h
            { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }  // unen las dos caras
        };
        const float colorLinea[3] = { 0.03f, 0.03f, 0.03f };

        std::vector<float> datosAristas;
        datosAristas.reserve(12 * 2 * 6);
        for (const auto& e : aristas) {
            for (int k = 0; k < 2; ++k) {
                const float* p = v[e[k]];
                datosAristas.insert(datosAristas.end(), { p[0], p[1], p[2],
                                                          colorLinea[0], colorLinea[1], colorLinea[2] });
            }
        }
        cantidadVerticesAristas = (int)(datosAristas.size() / 6);

        glGenVertexArrays(1, &VAOAristas);
        glGenBuffers(1, &VBOAristas);
        glBindVertexArray(VAOAristas);
        glBindBuffer(GL_ARRAY_BUFFER, VBOAristas);
        glBufferData(GL_ARRAY_BUFFER, datosAristas.size() * sizeof(float), datosAristas.data(), GL_STATIC_DRAW);

        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
    }
};


// El Cubo contiene los 26 cubitos y sabe como armarlos con sus colores
// correctos. La regla es simple: la cara de un cubito es de color solo
// si esa cara mira hacia afuera del cubo grande. Si mira hacia adentro,
// es negra (nunca se va a ver en el cubo armado).
class Cubo {
public:
    std::vector<Cubito*> cubitos;

    Cubo() { construir(); }
    ~Cubo() {
        for (auto* c : cubitos) delete c;
        cubitos.clear();
    }

    // Dibuja el cubo quieto.
    void dibujar(unsigned int shader, const Matriz4& vistaProyeccion) const {
        dibujar(shader, vistaProyeccion, false, Movimiento{}, Matriz4::identidad());
    }

    // Dibuja el cubo. Si `animando` es true, los cubitos de la capa
    // indicada reciben la rotacion temporal de la animacion.
    void dibujar(unsigned int shader, const Matriz4& vistaProyeccion,
                 bool animando, const Movimiento& movimiento, const Matriz4& rotacionCapa) const {
        for (auto* c : cubitos) {
            if (animando && c->enCapa(movimiento.eje, movimiento.capa))
                c->dibujar(shader, vistaProyeccion, rotacionCapa);
            else
                c->dibujar(shader, vistaProyeccion);
        }
    }

    // Aplica un movimiento de 90 grados al estado logico del cubo.
    void aplicarMovimiento(const Movimiento& movimiento) {
        const Matriz4 giro = Matriz4::rotacion90(movimiento.eje, movimiento.sentido);
        for (auto* c : cubitos) {
            if (!c->enCapa(movimiento.eje, movimiento.capa)) continue;

            int x = c->lx;
            int y = c->ly;
            int z = c->lz;
            rotar90(movimiento.eje, movimiento.sentido, x, y, z);
            c->lx = x;
            c->ly = y;
            c->lz = z;
            c->rotacion = Matriz4::multiplicar(giro, c->rotacion);
        }
    }

    // Vuelve al estado resuelto sin reconstruir la geometria.
    void reset() {
        for (auto* c : cubitos) {
            c->lx = c->ox;
            c->ly = c->oy;
            c->lz = c->oz;
            c->rotacion = Matriz4::identidad();
        }
    }

    // Devuelve los 54 stickers en el orden que espera ckociemba:
    // U1..U9 R1..R9 F1..F9 D1..D9 L1..L9 B1..B9.
    // Los colores se renombran usando los centros actuales, asi el
    // solver siempre ve centros U/R/F/D/L/B.
    std::string to_facelets() const {
        static const int normales[6][3] = {
            { 0,  1,  0 }, // U
            { 1,  0,  0 }, // R
            { 0,  0,  1 }, // F
            { 0, -1,  0 }, // D
            {-1,  0,  0 }, // L
            { 0,  0, -1 }  // B
        };

        float centros[6][3];
        for (int f = 0; f < 6; ++f) {
            const int *n = normales[f];
            Cubito *c = buscarPosicion(n[0], n[1], n[2]);
            if (!c) return {};
            const int local = caraLocalQueMira(*c, n[0], n[1], n[2]);
            for (int k = 0; k < 3; ++k) centros[f][k] = c->coloresCara[local][k];
        }

        std::string res;
        res.reserve(54);
        for (int f = 0; f < 6; ++f) {
            const int *n = normales[f];
            for (int fila = 0; fila < 3; ++fila) {
                for (int col = 0; col < 3; ++col) {
                    int x, y, z;
                    posicionFacelet(f, fila, col, x, y, z);
                    Cubito *c = buscarPosicion(x, y, z);
                    if (!c) return {};
                    const int local = caraLocalQueMira(*c, n[0], n[1], n[2]);
                    res.push_back(letraDeColor(c->coloresCara[local], centros));
                }
            }
        }
        return res;
    }

private:
    Cubito *buscarPosicion(int x, int y, int z) const {
        for (auto *c : cubitos) {
            if (c->lx == x && c->ly == y && c->lz == z) return c;
        }
        return nullptr;
    }

    // Devuelve el indice de la cara local (0..5) que mira hacia la
    // direccion mundial (nx, ny, nz).
    static int caraLocalQueMira(const Cubito &c, int nx, int ny, int nz) {
        const Matriz4 &r = c.rotacion;
        const int lx = (int)std::lround(r.valores[0] * nx + r.valores[1] * ny + r.valores[2] * nz);
        const int ly = (int)std::lround(r.valores[4] * nx + r.valores[5] * ny + r.valores[6] * nz);
        const int lz = (int)std::lround(r.valores[8] * nx + r.valores[9] * ny + r.valores[10] * nz);
        if (lx ==  1) return 0;
        if (lx == -1) return 1;
        if (ly ==  1) return 2;
        if (ly == -1) return 3;
        return lz == 1 ? 4 : 5;
    }

    // Posicion 3D del sticker (fila, columna) de una cara.
    // El orden coincide con el diagrama de ckociemba.
    static void posicionFacelet(int face, int fila, int col, int &x, int &y, int &z) {
        switch (face) {
            case 0: x = -1 + col; y =  1; z = -1 + fila; break; // U
            case 1: x =  1; y =  1 - fila; z =  1 - col; break; // R
            case 2: x = -1 + col; y =  1 - fila; z =  1; break; // F
            case 3: x = -1 + col; y = -1; z =  1 - fila; break; // D
            case 4: x = -1; y =  1 - fila; z = -1 + col; break; // L
            default: x =  1 - col; y =  1 - fila; z = -1; break; // B
        }
    }

    static bool mismoColor(const float a[3], const float b[3]) {
        return std::fabs(a[0] - b[0]) < 1e-6f
            && std::fabs(a[1] - b[1]) < 1e-6f
            && std::fabs(a[2] - b[2]) < 1e-6f;
    }

    // Traduce un color al nombre de la cara cuyo centro tiene ese color.
    static char letraDeColor(const float color[3], const float centros[6][3]) {
        static const char letras[6] = { 'U', 'R', 'F', 'D', 'L', 'B' };
        for (int f = 0; f < 6; ++f) {
            if (mismoColor(color, centros[f])) return letras[f];
        }
        return '?';
    }


    // Rotacion exacta de una posicion entera, sin usar floats.
    static void rotar90(int eje, int sentido, int& x, int& y, int& z) {
        const int px = x;
        const int py = y;
        const int pz = z;
        if (eje == 0) {
            if (sentido > 0) { y = -pz; z = py; }
            else             { y =  pz; z = -py; }
        } else if (eje == 1) {
            if (sentido > 0) { x =  pz; z = -px; }
            else             { x = -pz; z =  px; }
        } else {
            if (sentido > 0) { x = -py; y =  px; }
            else             { x =  py; y = -px; }
        }
    }

    // Colores estandar del cubo Rubik en RGB
    static constexpr float BLANCO[3]   = {0.95f, 0.95f, 0.95f};
    static constexpr float AMARILLO[3] = {0.95f, 0.85f, 0.10f};
    static constexpr float VERDE[3]    = {0.10f, 0.65f, 0.20f};
    static constexpr float AZUL[3]     = {0.10f, 0.30f, 0.85f};
    static constexpr float ROJO[3]     = {0.85f, 0.10f, 0.10f};
    static constexpr float NARANJA[3]  = {0.95f, 0.50f, 0.10f};
    static constexpr float NEGRO[3]    = {0.05f, 0.05f, 0.05f};

    // Recorre las 27 posiciones (x,y,z en {-1,0,1}), omite el cubito
    // central (que no se ve) y crea los 26 cubitos restantes.
    void construir() {
        cubitos.reserve(26);
        for (int x = -1; x <= 1; ++x)
            for (int y = -1; y <= 1; ++y)
                for (int z = -1; z <= 1; ++z) {
                    if (x == 0 && y == 0 && z == 0) continue;

                    // Si la coordenada es 1 o -1 en ese eje, la cara
                    // correspondiente mira hacia afuera y lleva color.
                    const float* derecha   = (x ==  1) ? ROJO    : NEGRO;
                    const float* izquierda = (x == -1) ? NARANJA : NEGRO;
                    const float* arriba    = (y ==  1) ? BLANCO  : NEGRO;
                    const float* abajo     = (y == -1) ? AMARILLO: NEGRO;
                    const float* frente    = (z ==  1) ? VERDE   : NEGRO;
                    const float* atras     = (z == -1) ? AZUL    : NEGRO;

                    cubitos.push_back(new Cubito(x, y, z, derecha, izquierda, arriba, abajo, frente, atras));
                }
    }
};


// Convierte una letra U/R/F/D/L/B del solver a nuestro movimiento base.
static Movimiento movimientoDeCara(char cara) {
    switch (cara) {
        case 'U': return { 1,  1, -1 };
        case 'R': return { 0,  1, -1 };
        case 'F': return { 2,  1, -1 };
        case 'D': return { 1, -1,  1 };
        case 'L': return { 0, -1,  1 };
        case 'B': return { 2, -1,  1 };
        default:  return { 0,  0,  0 };
    }
}

// Convierte la cadena "R U R' U2" del solver a movimientos de 90 grados.
static std::vector<Movimiento> parsearSolucion(const char *texto) {
    std::vector<Movimiento> res;
    std::istringstream in(texto ? texto : "");
    std::string token;
    while (in >> token) {
        if (token.empty() || token == ".") continue;

        const Movimiento base = movimientoDeCara(token[0]);
        if (base.sentido == 0) continue;

        int cuartos = 1;
        if (token.size() > 1) {
            if (token[1] == '\'') cuartos = 3;
            else if (token[1] == '2') cuartos = 2;
        }

        if (cuartos == 2) {
            res.push_back(base);
            res.push_back(base);
        } else if (cuartos == 3) {
            Movimiento inverso = base;
            inverso.sentido = -inverso.sentido;
            res.push_back(inverso);
        } else {
            res.push_back(base);
        }
    }
    return res;
}

// Seam entre nuestro cubo y ckociemba.
static std::vector<Movimiento> resolver(const Cubo &cubo) {
#if RUBIK_WITH_SOLVER
    std::string facelets = cubo.to_facelets();
    if (facelets.size() != 54) {
        std::cout << "No se pudo leer el estado del cubo.\n";
        return {};
    }

    char *sol = solution(facelets.data(), 24, 1000, 0, "ckociemba_cache");
    if (!sol) {
        std::cout << "El solver no encontro solucion.\n";
        return {};
    }

    std::vector<Movimiento> movimientos = parsearSolucion(sol);
    std::free(sol);
    return movimientos;
#else
    (void)cubo;
    std::cout << "Solver no disponible: falta ckociemba en el include path.\n";
    return {};
#endif
}


// Instancia global de la camara para acceder desde los callbacks de GLFW.
Camara camara;

// Estado de las 4 flechas. glfwGetKey devuelve el estado actual,
// asi que no necesitamos rellenar este arreglo manualmente.
bool flechaIzquierda = false;
bool flechaDerecha = false;
bool flechaArriba = false;
bool flechaAbajo = false;

// Estado de la animacion de una capa.
struct AnimacionCapa {
    bool activa = false;
    Movimiento movimiento;
    float progreso = 0.0f;  // 0 .. 1
    float duracion = 0.35f; // segundos
};

AnimacionCapa animacion;
std::vector<Movimiento> colaMovimientos;
bool pedirReset = false;
bool pedirSolucion = false;

// Suaviza el progreso: empieza y termina despacio.
float smoothstep(float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return t * t * (3.0f - 2.0f * t);
}

// Lee el estado de las flechas en cada frame
void leerFlechas(GLFWwindow* ventana) {
    flechaIzquierda = glfwGetKey(ventana, GLFW_KEY_LEFT) == GLFW_PRESS;
    flechaDerecha = glfwGetKey(ventana, GLFW_KEY_RIGHT) == GLFW_PRESS;
    flechaArriba = glfwGetKey(ventana, GLFW_KEY_UP) == GLFW_PRESS;
    flechaAbajo = glfwGetKey(ventana, GLFW_KEY_DOWN) == GLFW_PRESS;
}

// Aplica el giro de camara segun las flechas que esten presionadas.
// Se llama una vez por frame, por eso el giro es continuo y suave.
void actualizarCamara() {
    float dYaw = 0.0f;
    float dPitch = 0.0f;
    if (flechaIzquierda) dYaw   += camara.velocidadGiro;
    if (flechaDerecha)   dYaw   -= camara.velocidadGiro;
    if (flechaArriba)    dPitch += camara.velocidadGiro;
    if (flechaAbajo)     dPitch -= camara.velocidadGiro;
    if (dYaw != 0.0f || dPitch != 0.0f)
        camara.girar(dYaw, dPitch);
}

void callbackTeclado(GLFWwindow* ventana, int tecla, int, int accion, int mods) {
    if (tecla == GLFW_KEY_ESCAPE && accion == GLFW_PRESS) {
        glfwSetWindowShouldClose(ventana, GLFW_TRUE);
        return;
    }
    if (accion != GLFW_PRESS) return;

    // Shift invierte el sentido del giro.
    const int inverso = (mods & GLFW_MOD_SHIFT) ? -1 : 1;

    Movimiento m;
    switch (tecla) {
        case GLFW_KEY_R: m = { 0,  1, -1 * inverso }; break; // R
        case GLFW_KEY_L: m = { 0, -1,  1 * inverso }; break; // L
        case GLFW_KEY_M: m = { 0,  0,  1 * inverso }; break; // M (como L)
        case GLFW_KEY_U: m = { 1,  1, -1 * inverso }; break; // U
        case GLFW_KEY_D: m = { 1, -1,  1 * inverso }; break; // D
        case GLFW_KEY_E: m = { 1,  0,  1 * inverso }; break; // E (como D)
        case GLFW_KEY_F: m = { 2,  1, -1 * inverso }; break; // F
        case GLFW_KEY_B: m = { 2, -1,  1 * inverso }; break; // B
        case GLFW_KEY_S: m = { 2,  0, -1 * inverso }; break; // S (como F)
        case GLFW_KEY_SPACE:
        case GLFW_KEY_0:
            pedirReset = true;
            return;
        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER:
            pedirSolucion = true;
            return;
        default:
            return;
    }

    colaMovimientos.push_back(m);
}

void callbackFramebuffer(GLFWwindow*, int ancho, int alto) {
    glViewport(0, 0, ancho, alto);
}


int main() {
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* ventana = glfwCreateWindow(ANCHO, ALTO, "Cubo Rubik - R/L/U/D/F/B/M/E/S, Shift inverso, Enter resolver, Espacio reset", NULL, NULL);
    if (!ventana) {
        std::cout << "No se pudo crear la ventana GLFW\n";
        glfwTerminate();
        return -1;
    }
    std::cout << "R/L/U/D/F/B: caras; M/E/S: capas medias\n";
    std::cout << "Shift: giro inverso; Enter: resolver; Espacio: reset\n";
    glfwMakeContextCurrent(ventana);
    gladLoadGL(glfwGetProcAddress);

    glfwSetFramebufferSizeCallback(ventana, callbackFramebuffer);
    glfwSetKeyCallback(ventana, callbackTeclado);
    glfwSwapInterval(1);

    // Necesario para que los cubitos no se dibujen unos encima de otros.
    glEnable(GL_DEPTH_TEST);

    // Las caras traseras no aportan nada y sus aristas ensucian la imagen.
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    // Empuja las caras rellenas hacia atras para que las aristas
    // no peleen con ellas por el mismo valor de profundidad.
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.0f, 1.0f);

    glEnable(GL_MULTISAMPLE);
    glLineWidth(1.0f);

    // Compilacion y enlace de shaders
    unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vertexShaderSource, NULL);
    glCompileShader(vs);

    unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fragmentShaderSource, NULL);
    glCompileShader(fs);

    unsigned int shader = glCreateProgram();
    glAttachShader(shader, vs);
    glAttachShader(shader, fs);
    glLinkProgram(shader);
    glDeleteShader(vs);
    glDeleteShader(fs);

    // Proyeccion fija (no depende de la camara)
    Matriz4 proyeccion = Matriz4::perspectiva(45.0f * PI / 180.0f, (float)ANCHO / (float)ALTO, 0.1f, 100.0f);

    {
        Cubo cubo;
        double tiempoAnterior = glfwGetTime();

        while (!glfwWindowShouldClose(ventana)) {
            const double tiempoActual = glfwGetTime();
            float dt = (float)(tiempoActual - tiempoAnterior);
            tiempoAnterior = tiempoActual;
            if (dt > 0.05f) dt = 0.05f;

            // Reset: cancela la animacion y vuelve al estado resuelto.
            if (pedirReset) {
                pedirReset = false;
                pedirSolucion = false;
                colaMovimientos.clear();
                animacion.activa = false;
                animacion.progreso = 0.0f;
                cubo.reset();
            }

            // Enter: resolver el estado actual con ckociemba.
            if (pedirSolucion && !animacion.activa && colaMovimientos.empty()) {
                pedirSolucion = false;
                std::cout << "Resolviendo (la primera vez construye las tablas)..." << std::endl;
                const std::vector<Movimiento> solucion = resolver(cubo);
                if (solucion.empty()) {
                    std::cout << "Sin solucion: el cubo ya esta resuelto o el solver fallo." << std::endl;
                } else {
                    std::cout << "Solucion: " << solucion.size() << " giros de 90 grados." << std::endl;
                    colaMovimientos.insert(colaMovimientos.end(), solucion.begin(), solucion.end());
                }
            }

            // Si hay movimientos en cola y no hay animacion, tomar el primero.
            if (!animacion.activa && !colaMovimientos.empty()) {
                animacion.activa = true;
                animacion.movimiento = colaMovimientos.front();
                colaMovimientos.erase(colaMovimientos.begin());
                animacion.progreso = 0.0f;
            }

            // Avanzar la animacion. Al terminar, aplicar el giro exacto al estado.
            if (animacion.activa) {
                animacion.progreso += dt / animacion.duracion;
                if (animacion.progreso >= 1.0f) {
                    animacion.progreso = 0.0f;
                    animacion.activa = false;
                    cubo.aplicarMovimiento(animacion.movimiento);
                }
            }

            glClearColor(0.12f, 0.12f, 0.14f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            leerFlechas(ventana);
            actualizarCamara();

            // La vista se recalcula cada frame por si el usuario movio la camara
            Matriz4 vista = camara.obtenerVista();
            Matriz4 vistaProyeccion = Matriz4::multiplicar(proyeccion, vista);

            // Rotacion temporal de la capa mientras dura la animacion.
            Matriz4 rotacionCapa = Matriz4::identidad();
            if (animacion.activa) {
                const float t = smoothstep(animacion.progreso);
                const float angulo = animacion.movimiento.sentido * 90.0f * t * PI / 180.0f;
                rotacionCapa = Matriz4::rotacionEje(animacion.movimiento.eje, angulo);
            }

            cubo.dibujar(shader, vistaProyeccion, animacion.activa,
                         animacion.movimiento, rotacionCapa);

            glfwSwapBuffers(ventana);
            glfwPollEvents();
        }
    } // el Cubo se destruye antes de glfwTerminate

    glDeleteProgram(shader);
    glfwTerminate();
    return 0;
}