from pathlib import Path

import matplotlib.pyplot as plt
from matplotlib.patches import FancyArrowPatch, FancyBboxPatch

OUT = Path(__file__).resolve().parent / "assets"
OUT.mkdir(parents=True, exist_ok=True)

DARK = "#26363D"
PRIMARY = "#35676D"
ACCENT = "#B56B45"
LIGHT = "#EAF1F2"
WARM = "#F5EEE8"
WHITE = "#FFFFFF"
MUTED = "#60747B"


def canvas(width=12, height=6.5):
    fig, ax = plt.subplots(figsize=(width, height), dpi=180)
    fig.patch.set_facecolor(WHITE)
    ax.set_facecolor(WHITE)
    ax.set_xlim(0, 100)
    ax.set_ylim(0, 100)
    ax.axis("off")
    return fig, ax


def box(ax, x, y, w, h, title, body="", fill=LIGHT, edge=PRIMARY,
        title_size=13, body_size=10.5):
    patch = FancyBboxPatch(
        (x, y), w, h,
        boxstyle="round,pad=0.7,rounding_size=1.5",
        linewidth=1.5, edgecolor=edge, facecolor=fill,
    )
    ax.add_patch(patch)
    if body:
        ax.text(x + w / 2, y + h * 0.68, title, ha="center", va="center",
                fontsize=title_size, fontweight="bold", color=DARK)
        ax.text(x + w / 2, y + h * 0.32, body, ha="center", va="center",
                fontsize=body_size, color=MUTED, linespacing=1.35)
    else:
        ax.text(x + w / 2, y + h / 2, title, ha="center", va="center",
                fontsize=title_size, fontweight="bold", color=DARK,
                linespacing=1.3)
    return patch


def arrow(ax, start, end, text="", color=PRIMARY, rad=0.0, text_offset=(0, 0)):
    patch = FancyArrowPatch(
        start, end, arrowstyle="-|>", mutation_scale=16,
        linewidth=1.6, color=color,
        connectionstyle=f"arc3,rad={rad}", shrinkA=2, shrinkB=2,
    )
    ax.add_patch(patch)
    if text:
        mx = (start[0] + end[0]) / 2 + text_offset[0]
        my = (start[1] + end[1]) / 2 + text_offset[1]
        ax.text(mx, my, text, ha="center", va="center", fontsize=9.5,
                color=DARK, bbox=dict(facecolor=WHITE, edgecolor="none", pad=1.8))


def title(ax, text, subtitle=None):
    ax.text(50, 96, text, ha="center", va="center", fontsize=18,
            fontweight="bold", color=DARK)
    if subtitle:
        ax.text(50, 90.5, subtitle, ha="center", va="center", fontsize=10.5,
                color=MUTED)


# 1. Data structure
fig, ax = canvas(12, 6.7)
title(ax, "Del estado lógico a los recursos de OpenGL",
      "Cada pieza conserva su posición y posee su configuración gráfica")
box(ax, 4, 58, 20, 22, "Cubo", "26 punteros a Cubito\nomite el núcleo (0, 0, 0)", fill=WARM, edge=ACCENT)
box(ax, 35, 55, 28, 28, "Cubito", "lx, ly, lz ∈ {-1, 0, 1}\ncoloresCara[6]\ngeometría local", fill=LIGHT)
box(ax, 73, 67, 23, 17, "VAO", "formato de atributos\ny EBO asociado")
box(ax, 73, 43, 23, 17, "VBO", "24 vértices\nposición + color")
box(ax, 73, 19, 23, 17, "EBO", "36 índices de caras\n48 índices de líneas")
box(ax, 35, 18, 28, 21, "Estado lógico", "la posición se convierte\nen la matriz modelo M", fill=WARM, edge=ACCENT)
arrow(ax, (24, 69), (35, 69), "posee")
arrow(ax, (63, 72), (73, 75), "configura")
arrow(ax, (63, 64), (73, 52), "sube vértices")
arrow(ax, (63, 59), (73, 30), "sube índices")
arrow(ax, (49, 55), (49, 39), "traslada", color=ACCENT, text_offset=(8, 0))
ax.text(84.5, 63.5, "describe", ha="center", fontsize=9.5, color=MUTED)
arrow(ax, (84.5, 67), (84.5, 60), color=MUTED)
arrow(ax, (84.5, 43), (84.5, 36), "recuerda", color=MUTED, text_offset=(9, 0))
fig.savefig(OUT / "estructura_datos.png", bbox_inches="tight", facecolor=WHITE)
plt.close(fig)

# 2. Buffer configuration
fig, ax = canvas(13, 6.2)
title(ax, "Configuración de VAO, VBO y EBO",
      "El orden de enlace determina qué estado queda registrado")
steps = [
    (3, "1. Generar", "24 vértices\n84 índices\nen CPU", WARM, ACCENT),
    (23, "2. Subir VBO", "vao.bind()\nvbo.upload()\nGL_STATIC_DRAW", LIGHT, PRIMARY),
    (43, "3. Atributos", "location 0: pos\nlocation 1: color\nstride y offsets", LIGHT, PRIMARY),
    (63, "4. Subir EBO", "vao.bind()\nebo.upload()\nregistrar en VAO", LIGHT, PRIMARY),
    (83, "5. Dibujar", "bind VAO\nglDrawElements\nsin volver a subir", WARM, ACCENT),
]
for x, heading, body, fill, edge in steps:
    box(ax, x, 46, 15, 29, heading, body, fill=fill, edge=edge,
        title_size=12, body_size=9.5)
for x in [18, 38, 58, 78]:
    arrow(ax, (x, 60.5), (x + 5, 60.5))
box(ax, 22, 13, 56, 19, "Qué recuerda el VAO",
    "VBO usado por los atributos · formato · stride · offsets · EBO activo\nEl VAO no almacena los vértices: almacena la configuración para leerlos.",
    fill="#F3F5F5", edge=MUTED, title_size=12.5, body_size=10)
arrow(ax, (50, 46), (50, 32), color=MUTED)
fig.savefig(OUT / "configuracion_buffers.png", bbox_inches="tight", facecolor=WHITE)
plt.close(fig)

# 3. Shader communication
fig, ax = canvas(13, 7.2)
title(ax, "Comunicación entre C++ y los shaders",
      "Atributos por vértice, uniforms por llamada de dibujo")
box(ax, 3, 58, 22, 24, "VBO + VAO", "location 0 → a_pos\nlocation 1 → a_color\n6 floats por vértice")
box(ax, 3, 20, 22, 23, "Program C++", "set_uniform(u_mvp)\nset_uniform(u_color)\nactiva el programa", fill=WARM, edge=ACCENT)
box(ax, 36, 52, 26, 32, "Vertex shader", "in vec3 a_pos\nin vec3 a_color\nuniform mat4 u_mvp\n\ngl_Position = u_mvp · a_pos\nv_color = a_color", title_size=13, body_size=9.5)
box(ax, 72, 63, 24, 20, "Fragment: caras", "recibe v_color interpolado\ncolor = vec4(v_color, 1)", fill=LIGHT)
box(ax, 72, 24, 24, 20, "Fragment: bordes", "recibe u_color\ncolor = vec4(negro, 1)", fill=WARM, edge=ACCENT)
arrow(ax, (25, 70), (36, 70), "atributos")
arrow(ax, (25, 34), (36, 56), "uniform MVP", color=ACCENT, rad=-0.08, text_offset=(-1, 3))
arrow(ax, (62, 71), (72, 73), "v_color")
arrow(ax, (25, 27), (72, 32), "uniform de color", color=ACCENT, rad=0.05, text_offset=(0, -4))
ax.text(49, 43, "Un mismo vertex shader sirve para caras y líneas;\nel fragment shader decide el color final.",
        ha="center", va="center", fontsize=10.5, color=MUTED, linespacing=1.4)
fig.savefig(OUT / "comunicacion_shaders.png", bbox_inches="tight", facecolor=WHITE)
plt.close(fig)

print(f"Diagramas creados en {OUT}")
