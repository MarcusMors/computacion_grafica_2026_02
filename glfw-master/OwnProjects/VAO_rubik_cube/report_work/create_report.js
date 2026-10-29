import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import {
  AlignmentType,
  BorderStyle,
  Document,
  Footer,
  Header,
  HeadingLevel,
  ImageRun,
  ImportedXmlComponent,
  LevelFormat,
  Packer,
  PageBreak,
  PageNumber,
  Paragraph,
  ShadingType,
  Table,
  TableCell,
  TableRow,
  TextRun,
  WidthType,
} from "docx";

const outputPath = process.argv[2];
if (!outputPath) throw new Error("Usage: node create_report.js /absolute/path/output.docx");
const assetDir = path.join(path.dirname(fileURLToPath(import.meta.url)), "assets");
const T = String.raw;

const palette = {
  dark: "26363D",
  primary: "35676D",
  accent: "B56B45",
  muted: "60747B",
  light: "EAF1F2",
  warm: "F5EEE8",
  border: "CBD8DA",
  code: "F3F5F5",
};
const font = {
  ascii: "Aptos",
  hAnsi: "Aptos",
  cs: "Aptos",
  eastAsia: "Microsoft YaHei",
};
const codeFont = {
  ascii: "Consolas",
  hAnsi: "Consolas",
  cs: "Consolas",
  eastAsia: "Microsoft YaHei",
};

const run = (text, options = {}) => new TextRun({ text, font, size: 21, color: palette.dark, ...options });
const codeRun = (text, options = {}) => new TextRun({ text, font: codeFont, size: 18, color: palette.dark, ...options });
const para = (children, options = {}) => new Paragraph({
  spacing: { after: 130, line: 285 },
  ...options,
  children: Array.isArray(children) ? children : [children],
});
const body = (text, options = {}) => para(run(text), { alignment: AlignmentType.JUSTIFIED, ...options });
const h1 = (text) => para(run(text, { bold: true, size: 30, color: palette.primary }), {
  heading: HeadingLevel.HEADING_1,
  spacing: { before: 300, after: 150 },
  keepNext: true,
  border: { bottom: { style: BorderStyle.SINGLE, size: 8, color: palette.border, space: 4 } },
});
const h2 = (text) => para(run(text, { bold: true, size: 25, color: palette.dark }), {
  heading: HeadingLevel.HEADING_2,
  spacing: { before: 240, after: 100 },
  keepNext: true,
});
const bullet = (text) => para(run(text), {
  numbering: { reference: "bullets", level: 0 },
  spacing: { after: 80, line: 275 },
});
const codeBlock = (lines) => lines.map((line, index) => para(codeRun(line), {
  shading: { type: ShadingType.CLEAR, fill: palette.code },
  border: { left: { style: BorderStyle.SINGLE, size: 16, color: palette.primary, space: 8 } },
  indent: { left: 180, right: 120 },
  spacing: { before: index === 0 ? 80 : 0, after: index === lines.length - 1 ? 160 : 0, line: 230 },
  keepLines: true,
}));
const note = (text) => para(run(text, { bold: true, color: palette.primary }), {
  shading: { type: ShadingType.CLEAR, fill: palette.light },
  border: { left: { style: BorderStyle.SINGLE, size: 20, color: palette.primary, space: 8 } },
  indent: { left: 180, right: 120 },
  spacing: { before: 100, after: 180, line: 290 },
});
const caption = (text) => para(run(text, { italics: true, size: 18, color: palette.muted }), {
  alignment: AlignmentType.CENTER,
  spacing: { before: 40, after: 180 },
});
const figure = (filename, width, height, captionText) => {
  const data = fs.readFileSync(path.join(assetDir, filename));
  return [
    para(new ImageRun({ type: "png", data, transformation: { width, height } }), {
      alignment: AlignmentType.CENTER,
      spacing: { before: 100, after: 20 },
    }),
    caption(captionText),
  ];
};

const cell = (text, width, options = {}) => new TableCell({
  children: [para(run(text, { size: 19, ...options.run }), { spacing: { after: 20, line: 245 } })],
  width: { size: width, type: WidthType.DXA },
  margins: { top: 90, bottom: 90, left: 110, right: 110 },
  ...options.cell,
});
const makeTable = (widths, headers, rows) => {
  const total = widths.reduce((a, b) => a + b, 0);
  return new Table({
    width: { size: total, type: WidthType.DXA },
    columnWidths: widths,
    rows: [
      new TableRow({
        tableHeader: true,
        children: headers.map((text, i) => cell(text, widths[i], {
          run: { bold: true, color: palette.dark },
          cell: { shading: { type: ShadingType.CLEAR, fill: palette.light } },
        })),
      }),
      ...rows.map((row) => new TableRow({
        children: row.map((text, i) => cell(text, widths[i], {
          cell: { shading: { type: ShadingType.CLEAR, fill: "FFFFFF" } },
        })),
      })),
    ],
  });
};

const xmlEscape = (value) => String(value)
  .replaceAll("&", "&amp;").replaceAll("<", "&lt;")
  .replaceAll(">", "&gt;").replaceAll('"', "&quot;");
const toc = (entries) => {
  const cached = entries.map(({ title, page }) => `<w:p>
    <w:pPr>
      <w:tabs><w:tab w:val="right" w:leader="dot" w:pos="9400"/></w:tabs>
    </w:pPr>
    <w:r><w:t>${xmlEscape(title)}</w:t></w:r><w:r><w:tab/></w:r><w:r><w:t>${page}</w:t></w:r>
  </w:p>`).join("");
  return ImportedXmlComponent.fromXmlString(`<w:sdt xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">
    <w:sdtPr><w:alias w:val="Contenido"/></w:sdtPr>
    <w:sdtContent>
      <w:p><w:r><w:fldChar w:fldCharType="begin" w:dirty="true"/>
        <w:instrText xml:space="preserve"> TOC \\o &quot;1-1&quot; \\h \\z \\u </w:instrText>
        <w:fldChar w:fldCharType="separate"/></w:r></w:p>
      ${cached}
      <w:p><w:r><w:fldChar w:fldCharType="end"/></w:r></w:p>
    </w:sdtContent>
  </w:sdt>`).root[0];
};

const tocEntries = [
  { title: "1. Alcance", page: 3 },
  { title: "2. Estructura de datos del cubo", page: 3 },
  { title: "3. Construcción de la geometría de un cubito", page: 4 },
  { title: "4. Declaración y configuración del VAO, VBO y EBO", page: 5 },
  { title: "5. Uso del VAO y del EBO durante el dibujo", page: 7 },
  { title: "6. Qué comunicamos a los shaders", page: 7 },
  { title: "7. Decisiones de diseño más importantes", page: 9 },
  { title: "8. Conclusión", page: 9 },
];

const children = [];

// Cover
children.push(
  para(run("INFORME TÉCNICO", { bold: true, size: 20, color: palette.accent }), {
    alignment: AlignmentType.CENTER,
    spacing: { before: 1300, after: 260 },
  }),
  para(run("Estructura de datos y comunicación con shaders", { bold: true, size: 48, color: palette.dark }), {
    heading: HeadingLevel.TITLE,
    alignment: AlignmentType.CENTER,
    spacing: { after: 240, line: 540 },
  }),
  para(run("Proyecto VAO_rubik_cube", { size: 28, color: palette.primary }), {
    alignment: AlignmentType.CENTER,
    spacing: { after: 500 },
  }),
  para(run("Representación del cubo · VAO / VBO / EBO · Atributos y uniforms", { size: 22, color: palette.muted }), {
    alignment: AlignmentType.CENTER,
    spacing: { after: 500 },
    border: { top: { style: BorderStyle.SINGLE, size: 10, color: palette.border, space: 12 } },
  }),
  para(run("Idea central", { bold: true, size: 24, color: palette.primary }), {
    alignment: AlignmentType.CENTER,
    spacing: { before: 300, after: 120 },
  }),
  para(run("El cubo se organiza como 26 piezas independientes. Cada pieza conserva su posición lógica y posee los recursos de OpenGL necesarios para dibujar su geometría local.", { size: 23 }), {
    alignment: AlignmentType.CENTER,
    indent: { left: 900, right: 900 },
    spacing: { after: 500, line: 330 },
  }),
  para(run("Computación gráfica · OpenGL · C++", { size: 20, color: palette.muted }), {
    alignment: AlignmentType.CENTER,
    spacing: { before: 600, after: 80 },
  }),
  para(run("Octubre de 2026", { size: 20, color: palette.muted }), {
    alignment: AlignmentType.CENTER,
  }),
  new Paragraph({ children: [new PageBreak()] }),
);

// TOC
children.push(
  para(run("Contenido", { bold: true, size: 34, color: palette.primary }), {
    spacing: { before: 200, after: 240 },
    border: { bottom: { style: BorderStyle.SINGLE, size: 8, color: palette.border, space: 5 } },
  }),
  toc(tocEntries),
  para(run("El índice se puede actualizar en Word o WPS con «Actualizar campos» antes de exportar a PDF.", { italics: true, size: 18, color: palette.muted }), {
    spacing: { before: 220, after: 100 },
  }),
  new Paragraph({ children: [new PageBreak()] }),
);

// 1
children.push(
  h1("1. Alcance"),
  body("El informe se concentra en las decisiones que determinan la organización y el dibujo del cubo: la representación de las piezas, la construcción de vértices e índices, la encapsulación de los buffers y la comunicación con los shaders."),
  bullet("Cómo se representan el cubo y sus piezas."),
  bullet("Cómo se declaran, configuran y utilizan el VAO, el VBO y el EBO."),
  bullet("Qué información llega a los shaders mediante atributos y uniforms."),
  bullet("Cómo se dibujan las caras y los contornos con dos regiones del mismo EBO."),
  body("La creación de la ventana, la compilación y el enlace de programas y los controles de cámara no se desarrollan. La cámara solo aparece como parte de la matriz de transformación final."),
);

// 2
children.push(
  h1("2. Estructura de datos del cubo"),
  h2("2.1. Visión general"),
  body("La clase Cubo contiene un std::vector<Cubito *> con 26 piezas. Se recorren las 27 posiciones de una retícula de 3 × 3 × 3, pero se omite (0, 0, 0) porque corresponde al núcleo interno e invisible."),
  ...figure("estructura_datos.png", 620, 349, "Figura 1. Organización del estado lógico y de los recursos gráficos."),
  body("Cada Cubito combina estado lógico y representación gráfica. El estado lógico indica dónde está la pieza y qué color tiene cada cara; la representación gráfica contiene sus vértices, índices y objetos de OpenGL. Así, Cubo::dibujar() solo recorre las piezas y delega el trabajo en Cubito::dibujar()."),
  h2("2.2. Posición lógica"),
  body("La posición se guarda en tres enteros: lx, ly y lz. Cada coordenada pertenece al conjunto {-1, 0, 1}. Estos valores determinan qué caras miran hacia fuera y qué traslación se aplica al dibujar."),
  ...codeBlock([
    T`int lx, ly, lz;`,
    T``,
    T`const Mat4 modelo = mat4_translate(Vec3{`,
    T`    static_cast<float>(lx),`,
    T`    static_cast<float>(ly),`,
    T`    static_cast<float>(lz)`,
    T`});`,
  ]),
  body("La geometría se crea alrededor del origen local de cada pieza. Por tanto, no se almacenan coordenadas globales distintas para las 26 piezas: cada geometría local se coloca mediante su matriz modelo."),
  h2("2.3. Colores de las caras"),
  body("Cada pieza declara Vec3 coloresCara[6] con el orden +X, -X, +Y, -Y, +Z, -Z. Una cara recibe su color visible únicamente si mira hacia el exterior del cubo."),
  makeTable([2200, 3600, 3600], ["Coordenada", "Cara exterior", "Color"], [
    ["x == 1", "Derecha (+X)", "Rojo"],
    ["x == -1", "Izquierda (-X)", "Naranja"],
    ["y == 1", "Arriba (+Y)", "Blanco"],
    ["y == -1", "Abajo (-Y)", "Amarillo"],
    ["z == 1", "Frente (+Z)", "Verde"],
    ["z == -1", "Atrás (-Z)", "Azul"],
  ]),
  para(run("El resto de las caras recibe negro. Esto completa las seis caras de cada pieza con una única estructura, aunque esas caras internas no sean visibles en el estado inicial."), { spacing: { before: 120, after: 150, line: 285 }, alignment: AlignmentType.JUSTIFIED }),
  h2("2.4. Propiedad y ciclo de vida"),
  body("Cubo es propietario de los punteros almacenados en cubitos: su destructor elimina cada pieza. Los objetos de OpenGL son miembros directos de Cubito, de modo que su ciclo de vida coincide con el de la pieza."),
  body("Los objetos se crean después de activar el contexto de OpenGL porque sus constructores ejecutan glGenBuffers y glGenVertexArrays. El cubo se destruye antes que la ventana para liberar los recursos mientras el contexto todavía está activo."),
);

// 3
children.push(
  h1("3. Construcción de la geometría de un cubito"),
  h2("3.1. Formato de vértice"),
  body("Cada vértice contiene una posición y un color RGB. En total son seis valores float. No se almacenan normales ni coordenadas de textura porque el fragment shader solo necesita el color de la cara."),
  ...codeBlock([
    T`class Vertex`,
    T`{`,
    T`public:`,
    T`    Vec3 pos;`,
    T`    Vec3 color;`,
    T`};`,
  ]),
  h2("3.2. Por qué hay 24 vértices y no 8"),
  body("Un paralelepípedo tiene ocho esquinas geométricas, pero una misma esquina pertenece a tres caras que pueden tener colores distintos. Si se compartiera un único vértice también se compartiría su color."),
  note("La solución es duplicar los vértices por cara: 6 caras × 4 esquinas = 24 vértices."),
  body("Los cuatro vértices de una cara comparten el mismo color y se declaran en sentido antihorario cuando se observan desde fuera."),
  h2("3.3. Construcción cara por cara"),
  body("La función local agregarCara recibe cuatro posiciones y un color, y añade cuatro vértices al vector temporal. Se invoca una vez para cada una de las seis caras."),
  ...codeBlock([
    T`auto agregarCara = [&](const Vec3 &a, const Vec3 &b,`,
    T`                       const Vec3 &c, const Vec3 &d,`,
    T`                       const Vec3 &color) {`,
    T`    for (const Vec3 &p : {a, b, c, d}) {`,
    T`        vertices.push_back({p, color});`,
    T`    }`,
    T`};`,
  ]),
  body("El tamaño de la pieza es 0.95, por lo que sus esquinas locales usan h = 0.475. Los vectores vertices e indices son temporales: después de copiar su contenido a la GPU no se conservan esas copias en la CPU."),
  h2("3.4. Un EBO con dos regiones"),
  body("El EBO contiene 84 índices uint32_t ordenados en dos bloques consecutivos. El primero describe triángulos y el segundo líneas."),
  makeTable([1700, 1400, 3900, 2400], ["Región", "Índices", "Organización", "Modo"], [
    ["Caras", "36", "6 caras × 2 triángulos × 3 índices", "GL_TRIANGLES"],
    ["Contornos", "48", "6 caras × 4 aristas × 2 índices", "GL_LINES"],
  ]),
  body("Para una cara con vértices a, b, c y d, los triángulos son (a,b,c) y (a,c,d). Como cada cara empieza en base = 4 * cara, los índices se generan sin repetir coordenadas. El segundo bloque describe las aristas (a,b), (b,c), (c,d) y (d,a). Cada arista aparece en dos caras y se dibuja dos veces; es redundante, pero mantiene la construcción simple."),
);

// 4
children.push(
  h1("4. Declaración y configuración del VAO, VBO y EBO"),
  h2("4.1. Responsabilidad de cada objeto"),
  makeTable([1300, 2600, 5500], ["Objeto", "Clase propia", "Responsabilidad"], [
    ["VAO", "Vertex_Array", "Formato de atributos, stride, offsets, VBO asociado y EBO activo. No almacena vértices."],
    ["VBO", "Buffer", "Bytes de los 24 vértices en memoria de la GPU."],
    ["EBO", "Index_Buffer<uint32_t>", "84 índices y el tipo necesario para interpretarlos."],
  ]),
  body("Cada Cubito declara los tres como miembros privados. No hay un VAO global compartido: cada pieza conserva su propia configuración y sus propios datos gráficos."),
  ...codeBlock([
    T`Vertex_Array vao;`,
    T`Buffer vbo;`,
    T`Index_Buffer<uint32_t> ebo;`,
  ]),
  h2("4.2. Secuencia de inicialización"),
  body("La configuración se realiza en Cubito::construirGeometria(). El orden de enlace es importante porque determina qué estado queda registrado en el VAO."),
  ...figure("configuracion_buffers.png", 640, 310, "Figura 2. Secuencia de creación, carga y configuración de los buffers."),
  body("Primero, vao.attach_vertices(vbo, vertices) enlaza el VAO y sube el VBO. La copia se realiza con glBufferData y GL_STATIC_DRAW porque la geometría no cambia en cada fotograma."),
  ...codeBlock([
    T`vao.attach_vertices(vbo, vertices);`,
    T`vao.attribute(0, &Vertex::pos);`,
    T`vao.attribute(1, &Vertex::color);`,
    T`vao.attach_indices(ebo, indices);`,
  ]),
  body("Las llamadas attribute() conectan los campos de Vertex con las ubicaciones 0 y 1 del vertex shader. Nuestra sobrecarga deduce tres componentes, GL_FLOAT, el stride sizeof(Vertex) y el offset de cada campo. Después habilita los atributos. Esto evita repetir cálculos manuales y reduce la posibilidad de desincronizar el VAO y la estructura C++."),
  body("Finalmente, attach_indices() enlaza el VAO y sube el EBO mientras ese VAO está activo. El enlace de GL_ELEMENT_ARRAY_BUFFER sí forma parte del estado del VAO: al volver a enlazarlo para dibujar, recupera también el EBO correcto."),
  note("Con Index_Buffer<uint32_t>, el tipo GL_UNSIGNED_INT se deduce del parámetro de plantilla; no se escribe manualmente en cada dibujo."),
  h2("4.3. Encapsulamiento y seguridad"),
  body("Las clases de Buffers.hpp aplican RAII: los constructores generan los identificadores, los destructores liberan los objetos y la copia está deshabilitada para evitar una doble liberación. El código del cubo trabaja con vértices, índices y atributos, mientras las clases se ocupan del estado de OpenGL."),
);

// 5
children.push(
  h1("5. Uso del VAO y del EBO durante el dibujo"),
  h2("5.1. Dibujo indexado"),
  body("El VAO se utiliza mediante draw_elements(). La función vuelve a enlazar el VAO y termina llamando a glDrawElements."),
  ...codeBlock([
    T`vao.draw_elements(GL_Draw::TRIANGLES, INDICES_TRIANGULOS, 0);`,
    T`vao.draw_elements(GL_Draw::LINES, INDICES_ARISTAS, INDICES_TRIANGULOS);`,
  ]),
  body("El tercer argumento de nuestra interfaz es un desplazamiento expresado en índices, no en bytes. La clase lo multiplica internamente por el tamaño de uint32_t."),
  bullet("Caras: empieza en el índice 0 y consume 36 índices como triángulos."),
  bullet("Contornos: empieza en el índice 36 y consume 48 índices como líneas."),
  body("El mismo VAO, VBO y EBO sirve para dos modos de primitiva. No se vuelve a subir geometría entre ambos dibujos."),
  h2("5.2. Dos pasadas por pieza"),
  body("Cada Cubito::dibujar() realiza una pasada de caras con el programa de color y otra de contorno con el programa de bordes. Como hay 26 piezas, un fotograma realiza 52 llamadas de dibujo."),
  body("Esta solución privilegia la encapsulación y la claridad. Una versión orientada al rendimiento podría compartir geometría o agrupar instancias, pero no es necesaria para explicar la estructura actual."),
  body("El contorno coincide geométricamente con las caras. Para evitar parpadeos por profundidad se activa polygon offset sobre las caras rellenas; esto no cambia los datos, pero hace que las líneas se lean con claridad."),
);

// 6
children.push(
  h1("6. Qué comunicamos a los shaders"),
  h2("6.1. Atributos y uniforms no son intercambiables"),
  makeTable([1900, 2300, 2700, 2500], ["Vía", "Frecuencia", "Origen", "Información"], [
    ["Atributo", "Por vértice", "VBO interpretado por el VAO", "a_pos y a_color"],
    ["Uniform", "Por llamada de dibujo", "Estado del programa GLSL", "u_mvp y u_color"],
    ["Salida varying", "Por vértice e interpolada", "Vertex shader", "v_color"],
  ]),
  body("La posición y el color cambian de un vértice a otro, por lo que son atributos. La matriz MVP es común a todos los vértices de una pieza en una pasada, por lo que es un uniform. El negro del contorno también es común a toda la pasada de líneas."),
  ...figure("comunicacion_shaders.png", 620, 346, "Figura 3. Recorrido de atributos, uniforms y color entre CPU y shaders."),
  h2("6.2. Atributos: del VBO al vertex shader"),
  ...codeBlock([
    T`layout(location = 0) in vec3 a_pos;`,
    T`layout(location = 1) in vec3 a_color;`,
  ]),
  body("vao.attribute(0, &Vertex::pos) corresponde a a_pos y vao.attribute(1, &Vertex::color) corresponde a a_color. El número de location es el contrato entre C++ y GLSL. El VAO suministra los datos; el shader no conoce la clase Vertex ni el vector original."),
  h2("6.3. Uniforms: transformación y color del borde"),
  body("Para cada pieza se calcula MVP = P × V × M. M traslada la geometría local a (lx, ly, lz); V y P representan la vista y la proyección. El resultado se envía con programa.set_uniform(\"u_mvp\", mvp)."),
  ...codeBlock([
    T`gl_Position = u_mvp * vec4(a_pos, 1.0);`,
  ]),
  body("Program::set_uniform() activa el programa antes de escribir el uniform, de modo que la matriz llega al programa correcto. También guarda en caché la ubicación para no consultar su nombre en cada fotograma."),
  body("Para el contorno se envía además u_color con COLOR_BORDE. El fragment shader de bordes utiliza ese valor en lugar del color de vértice."),
  h2("6.4. Del vertex shader al fragment shader"),
  body("En el programa de caras, el vertex shader copia a_color a v_color. El rasterizador interpola v_color dentro de cada triángulo. Como los cuatro vértices de una cara tienen el mismo color, el resultado es constante en esa cara."),
  ...codeBlock([
    T`// Vertex shader`,
    T`v_color = a_color;`,
    T``,
    T`// Fragment shader de caras`,
    T`color = vec4(v_color, 1.0);`,
    T``,
    T`// Fragment shader de bordes`,
    T`color = vec4(u_color, 1.0);`,
  ]),
  body("El programa de bordes reutiliza el mismo vertex shader. Por eso las líneas son negras sin crear otro VBO con colores de aristas."),
  h2("6.5. Secuencia completa de una pieza"),
  bullet("Se calcula la matriz MVP usando la posición lógica de la pieza."),
  bullet("Se activa el programa de caras, se escribe u_mvp y se dibujan 36 índices como triángulos."),
  bullet("Se activa el programa de bordes, se escriben u_mvp y u_color, y se dibujan 48 índices como líneas."),
  bullet("En ambos casos, draw_elements() enlaza el mismo VAO y reutiliza la geometría ya almacenada."),
);

// 7
children.push(
  h1("7. Decisiones de diseño más importantes"),
  bullet("Un cubo son 26 piezas, no una malla única. La posición lógica y el dibujo de cada pieza quedan encapsulados en Cubito."),
  bullet("La posición lógica no se copia en vértices globales. La geometría es local y la matriz modelo realiza la traslación."),
  bullet("Los vértices se duplican por cara porque el color forma parte del vértice y una esquina puede participar en caras de colores distintos."),
  bullet("Un EBO contiene dos listas: caras y contornos comparten vértices, pero usan rangos y primitivas diferentes."),
  bullet("El VAO guarda configuración, no geometría. El VBO almacena vértices y el EBO índices."),
  bullet("Nuestras clases deducen formatos, tipos de índice y desplazamientos, y liberan recursos mediante RAII."),
  bullet("Los atributos varían por vértice; los uniforms permanecen constantes durante una llamada de dibujo."),
);

// 8
children.push(
  h1("8. Conclusión"),
  body("La estructura elegida separa con claridad la posición lógica, la geometría local y la configuración de OpenGL. Cubo organiza las 26 piezas; Cubito construye y posee sus recursos; Vertex_Array, Buffer e Index_Buffer encapsulan el uso del VAO, VBO y EBO."),
  body("La GPU recibe una geometría estática de 24 vértices y 84 índices por pieza. En cada fotograma, el programa no reconstruye esa geometría: calcula la matriz MVP, selecciona el programa adecuado y dibuja dos rangos del EBO."),
  body("Los atributos a_pos y a_color llegan desde el VBO mediante el VAO, mientras u_mvp y u_color se envían como uniforms. Esta división explica tanto el recorrido de los datos como el resultado visual: caras coloreadas, contornos negros y piezas colocadas en sus posiciones lógicas."),
  para(run("Archivos revisados: main.cpp, vertex.glsl, fragment.glsl, fragment_border.glsl, my_lib/Buffers.hpp, my_lib/_cpp.hpp y my_lib/_cpp.cpp.", { italics: true, size: 18, color: palette.muted }), {
    spacing: { before: 300, after: 80, line: 250 },
    border: { top: { style: BorderStyle.SINGLE, size: 6, color: palette.border, space: 8 } },
  }),
);

const doc = new Document({
  features: { updateFields: true },
  creator: "Proyecto VAO_rubik_cube",
  title: "Estructura de datos y comunicación con shaders",
  description: "Informe técnico sobre la representación del cubo y el uso de VAO, VBO, EBO y shaders.",
  styles: {
    default: {
      document: { run: { font, size: 21, color: palette.dark } },
    },
  },
  numbering: {
    config: [{
      reference: "bullets",
      levels: [{
        level: 0,
        format: LevelFormat.BULLET,
        text: "•",
        alignment: AlignmentType.LEFT,
        style: { paragraph: { indent: { left: 520, hanging: 260 } } },
      }],
    }],
  },
  sections: [{
    properties: {
      titlePg: true,
      page: { margin: { top: 1080, bottom: 1080, left: 1080, right: 1080 } },
    },
    headers: {
      first: new Header({ children: [para(run(""))] }),
      default: new Header({ children: [para(run("VAO_rubik_cube · Informe técnico", { size: 18, color: palette.muted }), {
        alignment: AlignmentType.RIGHT,
        border: { bottom: { style: BorderStyle.SINGLE, size: 6, color: palette.border, space: 4 } },
      })] }),
    },
    footers: {
      first: new Footer({ children: [para(run(""))] }),
      default: new Footer({ children: [para(new TextRun({ children: [PageNumber.CURRENT], font, size: 18, color: palette.muted }), {
        alignment: AlignmentType.CENTER,
      })] }),
    },
    children,
  }],
});

fs.writeFileSync(outputPath, await Packer.toBuffer(doc));
