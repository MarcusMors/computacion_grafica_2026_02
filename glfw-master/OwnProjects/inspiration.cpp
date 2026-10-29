#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <iostream>
#include <vector>
#include <cmath>

const unsigned int ANCHO = 900;
const unsigned int ALTO  = 900;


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

    // Matriz de proyeccion en perspectiva (para que lo lejano se vea mas chico)
    static Matriz4 perspectiva(float fovRad, float aspecto,
                               float cercano, float lejano) {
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
    static Matriz4 LookAt(float ex, float ey, float ez,
                          float cx, float cy, float cz) {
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


// Un Cubito es una de las 26 piezas del cubo Rubik.
// Almacenamos:
//   - su posicion logica (lx, ly, lz) con cada coordenada en {-1, 0, 1}
//   - los colores de sus 6 caras (en orden +X, -X, +Y, -Y, +Z, -Z)
//   - los IDs de VAO/VBO de su geometria en la GPU
// La geometria de cada cubito es un cubo pequenio de lado TAMANIO,
// centrado en su origen local. La posicion logica se aplica en el shader
// a traves de la matriz modelo (traslacion).
class Cubito {
public:
    int lx, ly, lz;
    float coloresCara[6][3];

    unsigned int VAO = 0;
    unsigned int VBO = 0;
    int cantidadVertices = 0;

    // Lado del cubito. Es un poco menor que 1 para dejar un pequenio
    // espacio entre cubitos y que se vea la separacion negra.
    static constexpr float TAMANIO = 0.95f;

    Cubito(int x, int y, int z,
           const float derecha[3], const float izquierda[3],
           const float arriba[3],  const float abajo[3],
           const float frente[3],  const float atras[3])
        : lx(x), ly(y), lz(z)
    {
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
        if (VBO) glDeleteBuffers(1, &VBO);
        if (VAO) glDeleteVertexArrays(1, &VAO);
    }

    // Dibuja el cubito: primero las caras rellenas y despues sus bordes
    // en negro (redibujando la misma geometria en modo LINE).
    void dibujar(unsigned int shader, const Matriz4& vistaProyeccion) const {
        Matriz4 modelo = Matriz4::traslacion((float)lx, (float)ly, (float)lz);
        Matriz4 mvp = Matriz4::multiplicar(vistaProyeccion, modelo);

        glUseProgram(shader);
        int loc = glGetUniformLocation(shader, "uMVP");
        glUniformMatrix4fv(loc, 1, GL_FALSE, mvp.valores);

        glBindVertexArray(VAO);

        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glDrawArrays(GL_TRIANGLES, 0, cantidadVertices);

        glLineWidth(3.0f);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        glDrawArrays(GL_TRIANGLES, 0, cantidadVertices);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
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
        auto agregarCara = [&](float ax, float ay, float az,
                               float bx, float by, float bz,
                               float cx, float cy, float cz,
                               float dx, float dy, float dz,
                               const float color[3])
        {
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
        glBufferData(GL_ARRAY_BUFFER, datos.size() * sizeof(float),
                     datos.data(), GL_STATIC_DRAW);

        // Atributo 0: posicion
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE,
                              6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        // Atributo 1: color
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE,
                              6 * sizeof(float), (void*)(3 * sizeof(float)));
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

    void dibujar(unsigned int shader, const Matriz4& vistaProyeccion) const {
        for (auto* c : cubitos) c->dibujar(shader, vistaProyeccion);
    }

private:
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

                    cubitos.push_back(new Cubito(x, y, z,
                                                 derecha, izquierda,
                                                 arriba, abajo,
                                                 frente, atras));
                }
    }
};


// Instancia global de la camara para acceder desde los callbacks de GLFW.
Camara camara;

// Estado de las 4 flechas. glfwGetKey devuelve el estado actual,
// asi que no necesitamos rellenar este arreglo manualmente.
bool flechaIzquierda = false;
bool flechaDerecha   = false;
bool flechaArriba    = false;
bool flechaAbajo     = false;

// Lee el estado de las flechas en cada frame
void leerFlechas(GLFWwindow* ventana) {
    flechaIzquierda = glfwGetKey(ventana, GLFW_KEY_LEFT)  == GLFW_PRESS;
    flechaDerecha   = glfwGetKey(ventana, GLFW_KEY_RIGHT) == GLFW_PRESS;
    flechaArriba    = glfwGetKey(ventana, GLFW_KEY_UP)    == GLFW_PRESS;
    flechaAbajo     = glfwGetKey(ventana, GLFW_KEY_DOWN)  == GLFW_PRESS;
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

void callbackTeclado(GLFWwindow* ventana, int tecla, int, int accion, int) {
    if (tecla == GLFW_KEY_ESCAPE && accion == GLFW_PRESS)
        glfwSetWindowShouldClose(ventana, GLFW_TRUE);
}

void callbackFramebuffer(GLFWwindow*, int ancho, int alto) {
    glViewport(0, 0, ancho, alto);
}


int main() {
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* ventana = glfwCreateWindow(ANCHO, ALTO,
                                           "Cubo Rubik", NULL, NULL);
    if (!ventana) {
        std::cout << "No se pudo crear la ventana GLFW\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(ventana);
    gladLoadGL(glfwGetProcAddress);

    glfwSetFramebufferSizeCallback(ventana, callbackFramebuffer);
    glfwSetKeyCallback(ventana, callbackTeclado);
    glfwSwapInterval(1);

    // Necesario para que los cubitos no se dibujen unos encima de otros
    glEnable(GL_DEPTH_TEST);

    // Compilacion y enlace de shaders
    unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vertexShaderSource, NULL);
    glCompileShader(vs);

    unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fragmentShaderSource, NULL);
    glCompileShader(fs);
h
    unsigned int shader = glCreateProgram();
    glAttachShader(shader, vs);
    glAttachShader(shader, fs);
    glLinkProgram(shader);
    glDeleteShader(vs);
    glDeleteShader(fs);

    Cubo cubo;

    // Proyeccion fija (no depende de la camara)
    Matriz4 proyeccion = Matriz4::perspectiva(45.0f * 3.14159265f / 180.0f,
                                              (float)ANCHO / (float)ALTO,
                                              0.1f, 100.0f);

    while (!glfwWindowShouldClose(ventana)) {
        glClearColor(0.12f, 0.12f, 0.14f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        leerFlechas(ventana);
        actualizarCamara();

        // La vista se recalcula cada frame por si el usuario movio la camara
        Matriz4 vista = camara.obtenerVista();
        Matriz4 vistaProyeccion = Matriz4::multiplicar(proyeccion, vista);

        cubo.dibujar(shader, vistaProyeccion);

        glfwSwapBuffers(ventana);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
