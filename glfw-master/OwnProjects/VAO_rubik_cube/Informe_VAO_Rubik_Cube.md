---
title: "Estructura de datos y comunicación con shaders"
subtitle: "Proyecto VAO_rubik_cube"
tags:
  - computacion-grafica
  - opengl
  - cpp
  - shaders
---

# Estructura de datos y comunicación con shaders

**Proyecto:** `VAO_rubik_cube`  
**Tema:** representación del cubo de Rubik, gestión de VAO/VBO/EBO y envío de información a los shaders

## Resumen

El programa representa el cubo de Rubik como una colección de **26 piezas independientes** llamadas `Cubito`. Cada pieza conserva su posición lógica dentro del cubo, los colores de sus seis caras y sus propios objetos de OpenGL: un VAO, un VBO y un EBO. La geometría se genera una sola vez y se almacena en la GPU; para dibujar una pieza solo se actualizan los uniforms necesarios y se reutiliza esa geometría.

La comunicación con los shaders sigue dos vías diferentes:

- Los **atributos de vértice** transportan la posición y el color almacenados en el VBO. El VAO describe cómo deben leerse.
- Los **uniforms** transportan valores comunes a una llamada de dibujo: la matriz `u_mvp` y, para el contorno, el color `u_color`.

El programa emplea dos recorridos del mismo EBO: primero dibuja 36 índices como triángulos para las caras y después 48 índices como líneas para el contorno.

## 1. Alcance

El informe se concentra en las decisiones que determinan la organización y el dibujo del cubo:

1. Cómo se representan el cubo y sus piezas.
2. Cómo se construyen los vértices y los índices.
3. Cómo nuestras clases `Vertex_Array`, `Buffer` e `Index_Buffer` encapsulan el VAO, el VBO y el EBO.
4. Qué información llega a los shaders y por qué vía llega.
5. Cómo se realiza el dibujo indexado de caras y contornos.

La creación de la ventana, la compilación y el enlace de los programas y los detalles de control de la cámara no se desarrollan porque no cambian estas decisiones de diseño. La cámara solo interviene como parte de la matriz de transformación final.

## 2. Estructura de datos del cubo

### 2.1. Visión general

La clase `Cubo` contiene un `std::vector<Cubito *>` con 26 piezas. Se recorren las 27 posiciones de una retícula de $3\times3\times3$, pero se omite $(0,0,0)$ porque corresponde al núcleo interno e invisible.

```mermaid
flowchart LR
    C["Cubo<br/>vector de 26 Cubito"] --> P["Cubito<br/>posición lógica y colores"]
    P --> G["Geometría local<br/>24 vértices y 84 índices"]
    P --> V["VAO<br/>formato y referencias"]
    P --> B["VBO<br/>vértices en GPU"]
    P --> E["EBO<br/>índices en GPU"]
    V -. describe cómo leer .-> B
    V -. recuerda .-> E
```

Cada `Cubito` combina dos clases de información:

- **Estado lógico:** dónde está la pieza y qué color tiene cada cara.
- **Representación gráfica:** vértices, índices y objetos de OpenGL necesarios para dibujarla.

Esta organización permite que `Cubo::dibujar()` solo recorra las piezas y delegue en `Cubito::dibujar()` el trabajo gráfico de cada una.

### 2.2. Posición lógica

La posición se guarda en tres enteros:

```cpp
int lx, ly, lz;
```

Cada coordenada pertenece al conjunto `{-1, 0, 1}`. Estos valores cumplen dos funciones:

- Determinan qué caras de la pieza miran hacia fuera.
- Determinan la traslación de la geometría al dibujar.

La geometría de cada pieza se crea alrededor de su origen local. En `Cubito::dibujar()`, la posición lógica se convierte en la matriz modelo:

```cpp
const Mat4 modelo = mat4_translate(Vec3{
    static_cast<float>(lx),
    static_cast<float>(ly),
    static_cast<float>(lz)
});
```

Por tanto, no se almacenan 26 geometrías con coordenadas globales diferentes. Se almacenan 26 geometrías locales y cada una se coloca mediante su propia matriz modelo.

### 2.3. Colores de las caras

Cada pieza declara:

```cpp
Vec3 coloresCara[6];
```

El orden es fijo: `+X`, `-X`, `+Y`, `-Y`, `+Z`, `-Z`. Durante la construcción se asigna un color visible únicamente si la cara mira hacia el exterior del cubo.

| Coordenada de la pieza | Cara exterior | Color asignado |
|---|---|---|
| `x == 1` | Derecha (`+X`) | Rojo |
| `x == -1` | Izquierda (`-X`) | Naranja |
| `y == 1` | Arriba (`+Y`) | Blanco |
| `y == -1` | Abajo (`-Y`) | Amarillo |
| `z == 1` | Frente (`+Z`) | Verde |
| `z == -1` | Atrás (`-Z`) | Azul |

El resto de las caras recibe negro. No son colores que deban verse en el estado inicial, sino una forma sencilla de completar las seis caras de cada pieza con una misma estructura de datos.

### 2.4. Propiedad y ciclo de vida

`Cubo` es propietario de los punteros almacenados en `cubitos`: su destructor recorre el vector y elimina cada pieza. A su vez, los objetos de OpenGL son miembros directos de `Cubito`, de modo que su ciclo de vida coincide con el de la pieza.

Los objetos se crean dinámicamente después de activar el contexto de OpenGL porque sus constructores ejecutan llamadas como `glGenBuffers` y `glGenVertexArrays`. Al destruir el cubo, todavía se mantiene el contexto activo; la ventana se destruye después.

## 3. Construcción de la geometría de un cubito

### 3.1. Formato de vértice

El vértice se define como una estructura con dos campos:

```cpp
class Vertex
{
public:
    Vec3 pos;
    Vec3 color;
};
```

Cada vértice ocupa seis valores `float`: tres para la posición y tres para el color RGB. El diseño no utiliza normales ni coordenadas de textura porque el fragment shader solo necesita un color uniforme por cara.

### 3.2. Por qué hay 24 vértices y no 8

Un paralelepípedo tiene ocho esquinas geométricas, pero aquí cada vértice contiene **posición y color**. Una misma esquina pertenece a tres caras que pueden tener colores distintos. Si se compartiera un único vértice, también se compartiría su color y no se podrían representar correctamente esas tres caras.

La solución es duplicar los vértices por cara:

$$6\ \text{caras}\times4\ \text{esquinas por cara}=24\ \text{vértices}.$$

Los cuatro vértices de una cara comparten el mismo color. Además, se declaran en sentido antihorario cuando se observan desde fuera.

### 3.3. Construcción cara por cara

La función local `agregarCara` recibe cuatro posiciones y un color, y añade cuatro vértices al vector temporal:

```cpp
auto agregarCara = [&](const Vec3 &a, const Vec3 &b,
                       const Vec3 &c, const Vec3 &d,
                       const Vec3 &color) {
    for (const Vec3 &p : {a, b, c, d}) {
        vertices.push_back({p, color});
    }
};
```

Se invoca seis veces, una por cara. El tamaño de la pieza es `0.95`, por lo que las coordenadas locales de sus esquinas usan $h=0.475$. Ese pequeño espacio entre piezas hace visible la separación visual del cubo.

Los vectores `vertices` e `indices` son temporales: después de copiar su contenido a los buffers de la GPU, no es necesario conservar esas copias en la CPU.

### 3.4. Un EBO con dos regiones

El EBO contiene 84 índices `uint32_t` ordenados en dos bloques consecutivos.

| Región | Índices | Organización | Modo de dibujo |
|---|---:|---|---|
| Caras | 36 | 6 caras × 2 triángulos × 3 índices | `GL_TRIANGLES` |
| Contornos | 48 | 6 caras × 4 aristas × 2 índices | `GL_LINES` |

Para una cara cuyos vértices son `a`, `b`, `c` y `d`, los triángulos son `(a,b,c)` y `(a,c,d)`. Como cada cara empieza en `base = 4 * cara`, sus seis índices se generan sin volver a escribir coordenadas.

El segundo bloque describe las aristas `(a,b)`, `(b,c)`, `(c,d)` y `(d,a)`. Cada arista geométrica aparece en dos caras y se dibuja dos veces; es redundante, pero mantiene la construcción simple y no altera el resultado visual.

## 4. Declaración y configuración del VAO, VBO y EBO

### 4.1. Responsabilidad de cada objeto

Los tres conceptos cumplen funciones distintas:

| Objeto | Clase propia | Qué contiene o recuerda |
|---|---|---|
| VAO | `Vertex_Array` | Ubicaciones de atributos, formato, stride, offsets, VBO asociado y EBO activo. No almacena los vértices. |
| VBO | `Buffer` | Los bytes de los 24 vértices en memoria de la GPU. |
| EBO | `Index_Buffer<uint32_t>` | Los 84 índices y el tipo necesario para interpretarlos. |

Cada `Cubito` declara los tres como miembros privados:

```cpp
Vertex_Array vao;
Buffer vbo;
Index_Buffer<uint32_t> ebo;
```

No hay un VAO global compartido: cada pieza conserva su propia configuración y sus propios datos gráficos.

### 4.2. Secuencia de inicialización

La configuración se realiza en `Cubito::construirGeometria()` y sigue un orden importante.

```mermaid
sequenceDiagram
    participant C as Cubito
    participant V as Vertex_Array
    participant B as Buffer
    participant E as Index_Buffer
    C->>C: Generar 24 vértices y 84 índices
    C->>V: attach_vertices(vbo, vertices)
    V->>V: bind()
    V->>B: upload(vertices)
    C->>V: attribute(0, Vertex::pos)
    C->>V: attribute(1, Vertex::color)
    C->>V: attach_indices(ebo, indices)
    V->>V: bind()
    V->>E: upload(indices)
    Note over V,E: El EBO queda registrado en el estado del VAO
```

#### a. Subir los vértices

```cpp
vao.attach_vertices(vbo, vertices);
```

`attach_vertices()` enlaza el VAO y llama a `vbo.upload()`. La subida enlaza el VBO como `GL_ARRAY_BUFFER` y copia los bytes con `glBufferData`. Como el uso predeterminado es `GL_STATIC_DRAW`, esta operación se hace una vez para una geometría que no cambia en cada fotograma.

#### b. Describir los atributos

```cpp
vao.attribute(0, &Vertex::pos);
vao.attribute(1, &Vertex::color);
```

Estas llamadas conectan los campos de `Vertex` con las ubicaciones 0 y 1 del vertex shader. Nuestra sobrecarga de `attribute()` deduce automáticamente:

- El número de componentes: tres para un `Vec3`.
- El tipo de OpenGL: `GL_FLOAT`.
- El `stride`: `sizeof(Vertex)`.
- El `offset`: la posición del campo dentro de `Vertex`.

Después habilita cada atributo. Así evitamos repetir cálculos manuales de tamaños y desplazamientos, y reducimos la posibilidad de que el VAO y la estructura C++ queden desincronizados.

#### c. Subir y registrar los índices

```cpp
vao.attach_indices(ebo, indices);
```

`attach_indices()` enlaza el VAO y sube el EBO mientras ese VAO está activo. Este detalle es esencial: el enlace de `GL_ELEMENT_ARRAY_BUFFER` **sí forma parte del estado del VAO**. Al volver a enlazar el VAO para dibujar, recupera también el EBO correcto.

La clase guarda además el tipo de índice, la cantidad total y el tamaño de cada índice. Con `Index_Buffer<uint32_t>`, el tipo se deduce como `GL_UNSIGNED_INT` y no se escribe manualmente en cada llamada de dibujo.

### 4.3. Encapsulamiento y seguridad

Las clases de `Buffers.hpp` aplican RAII:

- Los constructores generan los identificadores de OpenGL.
- Los destructores liberan los objetos correspondientes.
- La copia está deshabilitada para evitar que dos objetos C++ intenten liberar el mismo identificador.

El resultado es una interfaz más pequeña y expresiva: el código del cubo trabaja con vértices, índices y atributos, mientras la clase se ocupa del estado de OpenGL.

## 5. Uso del VAO y del EBO durante el dibujo

### 5.1. Dibujo indexado

El VAO se utiliza mediante `draw_elements()`:

```cpp
vao.draw_elements(GL_Draw::TRIANGLES, INDICES_TRIANGULOS, 0);
vao.draw_elements(GL_Draw::LINES, INDICES_ARISTAS, INDICES_TRIANGULOS);
```

La función vuelve a enlazar el VAO y termina llamando a `glDrawElements`. El tercer argumento de nuestra interfaz es un **desplazamiento expresado en índices, no en bytes**. La clase lo multiplica internamente por el tamaño de `uint32_t`.

- Para las caras: se empieza en el índice 0 y se consumen 36.
- Para los contornos: se empieza en el índice 36 y se consumen los 48 siguientes.

El mismo VAO, VBO y EBO sirve para dos modos de primitiva. No se vuelve a subir geometría entre ambos dibujos.

### 5.2. Dos pasadas por pieza

Cada `Cubito::dibujar()` realiza dos pasadas:

1. **Caras:** programa de color, `u_mvp`, 36 índices y triángulos.
2. **Contorno:** programa de borde, `u_mvp`, `u_color`, 48 índices y líneas.

Como hay 26 piezas, un fotograma realiza 52 llamadas de dibujo. El coste se mantiene fácil de razonar y cada pieza queda encapsulada, aunque una versión orientada al rendimiento podría compartir geometría o agrupar instancias.

El contorno coincide geométricamente con las caras. Para evitar parpadeos por profundidad, el programa activa *polygon offset* sobre las caras rellenas; no cambia la estructura de datos, pero permite que las líneas se lean con claridad.

## 6. Qué comunicamos a los shaders

### 6.1. Atributos y uniforms no son intercambiables

| Vía | Frecuencia | Origen | Información en este proyecto |
|---|---|---|---|
| Atributo de vértice | Un valor por vértice | VBO, interpretado mediante el VAO | `a_pos` y `a_color` |
| Uniform | Un valor común para toda la llamada de dibujo | Estado del programa GLSL | `u_mvp` y `u_color` |
| Salida del vertex shader | Un valor por vértice, interpolado por el rasterizador | `v_color = a_color` | `v_color` hacia el fragment shader |

La posición y el color cambian de un vértice a otro, por lo que son atributos. La matriz MVP es común a todos los vértices de una pieza en una pasada, por lo que es un uniform. El negro del contorno también es común a toda la pasada de líneas, por lo que se envía como otro uniform.

### 6.2. Atributos: del VBO al vertex shader

El vertex shader declara:

```glsl
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_color;
```

La correspondencia es directa:

| C++ / VAO | GLSL | Significado |
|---|---|---|
| `vao.attribute(0, &Vertex::pos)` | `layout(location = 0) in vec3 a_pos` | Posición local del vértice |
| `vao.attribute(1, &Vertex::color)` | `layout(location = 1) in vec3 a_color` | Color de la cara a la que pertenece |

El número de `location` es el contrato entre ambos lados. El VAO suministra los datos; el shader no conoce la clase `Vertex` ni el vector original.

### 6.3. Uniforms: transformación y color del borde

Para cada pieza se calcula:

$$MVP=P\times V\times M.$$

- $M$ traslada la geometría local a `(lx, ly, lz)`.
- $V$ y $P$ representan la vista y la proyección, agrupadas antes de recorrer las piezas.
- El resultado se envía con `programa.set_uniform("u_mvp", mvp)`.

El vertex shader transforma la posición:

```glsl
gl_Position = u_mvp * vec4(a_pos, 1.0);
```

Nuestro `Program::set_uniform()` activa el programa antes de escribir el uniform. De este modo, la matriz se envía al programa de caras o al de bordes según corresponda. También guarda en caché la ubicación del uniform para no consultar su nombre en cada fotograma.

Para el contorno se envía además:

```cpp
programa_borde.set_uniform("u_color", COLOR_BORDE);
```

El fragment shader de bordes utiliza ese valor en lugar del color de vértice.

### 6.4. Del vertex shader al fragment shader

En el programa de caras, el vertex shader copia el atributo a una salida:

```glsl
out vec3 v_color;
v_color = a_color;
```

El rasterizador interpola `v_color` dentro de cada triángulo. Como los cuatro vértices de una cara tienen el mismo color, la interpolación produce un color constante en esa cara. El fragment shader añade el componente alfa:

```glsl
color = vec4(v_color, 1.0);
```

El programa de bordes reutiliza el mismo vertex shader, pero su fragment shader declara `uniform vec3 u_color` y escribe `vec4(u_color, 1.0)`. Por eso las líneas son negras sin necesidad de crear otro VBO con colores de aristas.

### 6.5. Secuencia completa de una pieza

```mermaid
sequenceDiagram
    participant D as Cubito::dibujar
    participant PF as Programa de caras
    participant PB as Programa de bordes
    participant V as VAO y EBO
    participant S as Shaders
    D->>D: Calcular MVP para esta pieza
    D->>PF: set_uniform(u_mvp, mvp)
    PF->>PF: Activar programa y escribir uniform
    D->>V: draw TRIANGLES, 36 índices desde 0
    V->>S: a_pos, a_color y u_mvp
    S-->>D: Caras rellenas con v_color
    D->>PB: set_uniform(u_mvp, mvp)
    D->>PB: set_uniform(u_color, negro)
    PB->>PB: Activar programa y escribir uniforms
    D->>V: draw LINES, 48 índices desde 36
    V->>S: a_pos, u_mvp y u_color
    S-->>D: Contorno negro
```

## 7. Decisiones de diseño más importantes

1. **Un cubo son 26 piezas, no una malla única.** La posición lógica y el dibujo de cada pieza quedan encapsulados en `Cubito`.
2. **La posición lógica no se copia en los vértices globales.** La geometría es local y la matriz modelo realiza la traslación.
3. **Los vértices se duplican por cara.** Es necesario porque el color forma parte del vértice y una esquina puede participar en caras de colores distintos.
4. **Un EBO contiene dos listas.** Las caras y los contornos comparten vértices, pero se dibujan con rangos y primitivas diferentes.
5. **El VAO guarda configuración, no geometría.** El VBO almacena vértices y el EBO índices; el VAO recuerda cómo utilizarlos.
6. **Nuestras clases reducen errores de OpenGL.** Deducen formatos, tipos de índice y desplazamientos, y liberan los recursos mediante RAII.
7. **Atributos y uniforms tienen propósitos distintos.** Los primeros varían por vértice; los segundos permanecen constantes durante una llamada de dibujo.

## 8. Conclusión

La estructura elegida separa con claridad la **posición lógica**, la **geometría local** y la **configuración de OpenGL**. `Cubo` organiza las 26 piezas; `Cubito` construye y posee sus recursos; `Vertex_Array`, `Buffer` e `Index_Buffer` encapsulan el uso del VAO, VBO y EBO.

La GPU recibe una geometría estática de 24 vértices y 84 índices por pieza. En cada fotograma, el programa no reconstruye esa geometría: calcula la matriz MVP, selecciona el programa adecuado y dibuja dos rangos del EBO. Los atributos `a_pos` y `a_color` llegan desde el VBO mediante el VAO, mientras `u_mvp` y `u_color` se envían como uniforms. Esta división explica tanto el recorrido de los datos como el resultado visual: caras coloreadas, contornos negros y piezas colocadas en sus posiciones lógicas.

---

**Archivos revisados:** `main.cpp`, `vertex.glsl`, `fragment.glsl`, `fragment_border.glsl`, `my_lib/Buffers.hpp`, `my_lib/_cpp.hpp` y `my_lib/_cpp.cpp`.
