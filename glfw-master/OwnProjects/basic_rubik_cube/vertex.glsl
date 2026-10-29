#version 410 core

// ---- ATTRIBUTES: one value per VERTEX, they come from the VBO through the VAO ----
// location 0 connects to: vao.attribute(0, &Vertex::pos);
// location 1 connects to: vao.attribute(1, &Vertex::color);
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_color;

// ---- UNIFORM: ONE value for the whole draw call ----------------------------------
// u_mvp = projection * view * model. Set from C++ with glUniformMatrix4fv
// (see Cubito::dibujar in main.cpp).
uniform mat4 u_mvp;

out vec3 v_color;// interpolated across the triangle by the rasterizer

void main(void)
{
    v_color = a_color;
    gl_Position = u_mvp * vec4(a_pos, 1.0);
}
