// ============================================================
// Project_15_basic_lighting_specular
//
// LearnOpenGL, chapter "Basic Lighting", section "Specular Lighting"
//   https://learnopengl.com/Lighting/Basic-Lighting
// Original: src/2.lighting/2.2.basic_lighting_specular/basic_lighting_specular.cpp
//   (c) Joey de Vries, https://learnopengl.com - CC BY-NC 4.0
//
// The same scene as Project_14 (an orange cube, a small white lamp), now with the full Phong reflection model:
// ambient + diffuse + specular, computed per pixel in the fragment shader 2.2.basic_lighting.fs. README.md explains
// the new part, specular, with worked numbers.
//
// Compared with Project_14 this file changes in ONE place: it also sends the camera position ("viewPos"), because
// the highlight depends on where you look from. Look for "NEW in 2.2".
//
// What changed from the original, and why (everything else is the book's code):
//   - glad2 (<glad/gl.h>, gladLoadGL) instead of glad1: LabCompiler ships glad2. glad.cpp compiles the loader.
//   - The shaders are read from bin/<project name>/, next to the .exe (CMakeLists.txt copies them there).
//   - C++17: constexpr constants, nullptr, static_cast instead of C casts, enum class for the camera directions,
//     glfwInit is checked, and the two shader programs are deleted at the end like the buffers.
//
// Keys: W A S D move, the mouse looks around, the scroll wheel zooms, Esc quits.
// ============================================================
#include <glad/gl.h>// OpenGL functions (glad2); must come before GLFW
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "learnopengl/camera.h"
#include "learnopengl/shader_m.h"

#include <filesystem>
#include <iostream>

void framebuffer_size_callback(GLFWwindow *window, int width, int height);
void mouse_callback(GLFWwindow *window, double xposIn, double yposIn);
void scroll_callback(GLFWwindow *window, double xoffset, double yoffset);
void processInput(GLFWwindow *window);

// settings
constexpr unsigned int SCR_WIDTH = 800;
constexpr unsigned int SCR_HEIGHT = 600;

// camera
// These are global, as in the book, because GLFW calls the callbacks below as plain C functions: they cannot see
// main()'s local variables.
Camera camera(glm::vec3(0.0f, 0.0f, 3.0f));
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;

// timing
float deltaTime = 0.0f;// time between the current frame and the last one: movement speed does not depend on the FPS
float lastFrame = 0.0f;

// lighting: where the lamp is, in world coordinates
glm::vec3 lightPos(1.2f, 1.0f, 2.0f);

int main(int argc, char *argv[])
{
  // glfw: initialize and configure
  // ------------------------------
  if (glfwInit() == GLFW_FALSE) {
    std::cout << "Failed to initialize GLFW" << std::endl;
    return -1;
  }
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

#ifdef __APPLE__
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

  // glfw window creation
  // --------------------
  GLFWwindow *window =
    glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Project_15 - basic lighting: specular (Phong)", nullptr, nullptr);
  if (window == nullptr) {
    std::cout << "Failed to create GLFW window" << std::endl;
    glfwTerminate();
    return -1;
  }
  glfwMakeContextCurrent(window);
  glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
  glfwSetCursorPosCallback(window, mouse_callback);
  glfwSetScrollCallback(window, scroll_callback);

  // tell GLFW to capture our mouse
  glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

  // glad: load all OpenGL function pointers (glad2 returns the OpenGL version it loaded, 0 on failure)
  // ---------------------------------------
  if (gladLoadGL(glfwGetProcAddress) == 0) {
    std::cout << "Failed to initialize GLAD" << std::endl;
    glfwTerminate();
    return -1;
  }

  // configure global opengl state
  // -----------------------------
  glEnable(GL_DEPTH_TEST);

  // build and compile our shader program
  // ------------------------------------
  // CMakeLists.txt copies the shaders to bin/<project name>/ (SHADER_FOLDER), next to the .exe.
  // argv[0] is the path this .exe was started with, so its parent folder is the exe's folder (or "" = the current
  // folder, when it was started from inside bin/). Either way the shaders are found wherever the program starts from.
  const std::filesystem::path exeFolder = std::filesystem::path(argc > 0 ? argv[0] : "").parent_path();
  const std::filesystem::path shaderFolder = exeFolder / SHADER_FOLDER;
  Shader lightingShader(shaderFolder / "2.2.basic_lighting.vs", shaderFolder / "2.2.basic_lighting.fs");
  Shader lightCubeShader(shaderFolder / "2.2.light_cube.vs", shaderFolder / "2.2.light_cube.fs");

  // set up vertex data (and buffer(s)) and configure vertex attributes
  // ------------------------------------------------------------------
  // 36 vertices = 6 faces x 2 triangles x 3 corners. Each row is one vertex: its position (x, y, z) and then its
  // normal (nx, ny, nz), the direction the face looks at (length 1, pointing out of the cube). All 6 vertices of a
  // face share that normal. That is why the cube cannot share 8 corners between faces: one corner touches 3 faces,
  // so it needs 3 different normals = 3 different vertices.
  // clang-format off
  constexpr float vertices[] = {
    // back face (z = -0.5), normal (0, 0, -1)
    -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
     0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
     0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
     0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
    -0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
    -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,

    // front face (z = +0.5), normal (0, 0, 1)
    -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
     0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
     0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
     0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
    -0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
    -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,

    // left face (x = -0.5), normal (-1, 0, 0)
    -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,
    -0.5f,  0.5f, -0.5f, -1.0f,  0.0f,  0.0f,
    -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,
    -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,
    -0.5f, -0.5f,  0.5f, -1.0f,  0.0f,  0.0f,
    -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,

    // right face (x = +0.5), normal (1, 0, 0)
     0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,
     0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,
     0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,
     0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,
     0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  0.0f,
     0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,

    // bottom face (y = -0.5), normal (0, -1, 0)
    -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,
     0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,
     0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,
     0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,
    -0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,
    -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,

    // top face (y = +0.5), normal (0, 1, 0)
    -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,
     0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,
     0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
     0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
    -0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
    -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f
  };
  // clang-format on

  // first, configure the cube's VAO (and VBO)
  unsigned int VBO = 0;
  unsigned int cubeVAO = 0;
  glGenVertexArrays(1, &cubeVAO);
  glGenBuffers(1, &VBO);

  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

  glBindVertexArray(cubeVAO);

  // stride: bytes from one vertex (row) to the next. The last argument of glVertexAttribPointer is where the
  // attribute starts inside a row, in bytes; the old OpenGL API wants that number disguised as a pointer.
  constexpr GLsizei stride = 6 * sizeof(float);
  // position attribute (layout (location = 0) in the vertex shader): starts 0 floats into the row
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>(0 * sizeof(float)));
  glEnableVertexAttribArray(0);
  // normal attribute (layout (location = 1)): starts 3 floats into the row, right after the position
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>(3 * sizeof(float)));
  glEnableVertexAttribArray(1);


  // second, configure the light's VAO (VBO stays the same; the vertices are the same for the light object which is
  // also a 3D cube). The lamp's shader only reads the position, so attribute 1 (the normal) stays disabled here.
  unsigned int lightCubeVAO = 0;
  glGenVertexArrays(1, &lightCubeVAO);
  glBindVertexArray(lightCubeVAO);

  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  // note that we update the lamp's position attribute's stride to reflect the updated buffer data
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>(0 * sizeof(float)));
  glEnableVertexAttribArray(0);


  // render loop
  // -----------
  while (!glfwWindowShouldClose(window)) {
    // per-frame time logic
    // --------------------
    const auto currentFrame = static_cast<float>(glfwGetTime());
    deltaTime = currentFrame - lastFrame;
    lastFrame = currentFrame;

    // input
    // -----
    processInput(window);

    // render
    // ------
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // be sure to activate shader when setting uniforms/drawing objects
    lightingShader.use();
    lightingShader.setVec3("objectColor", 1.0f, 0.5f, 0.31f);// the cube reflects 100% red, 50% green, 31% blue
    lightingShader.setVec3("lightColor", 1.0f, 1.0f, 1.0f);// white light
    lightingShader.setVec3("lightPos", lightPos);
    // NEW in 2.2: the specular highlight depends on where the eye is, so the shader needs the camera position.
    // Sent every frame because the camera moves (W A S D).
    lightingShader.setVec3("viewPos", camera.Position);

    // view/projection transformations
    const glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom),
      static_cast<float>(SCR_WIDTH) / static_cast<float>(SCR_HEIGHT),
      0.1f,
      100.0f);
    const glm::mat4 view = camera.GetViewMatrix();
    lightingShader.setMat4("projection", projection);
    lightingShader.setMat4("view", view);

    // world transformation: the identity, the cube stays at the origin unrotated (the .vs now handles any model)
    glm::mat4 model = glm::mat4(1.0f);
    lightingShader.setMat4("model", model);

    // render the cube
    glBindVertexArray(cubeVAO);
    glDrawArrays(GL_TRIANGLES, 0, 36);


    // also draw the lamp object
    lightCubeShader.use();
    lightCubeShader.setMat4("projection", projection);
    lightCubeShader.setMat4("view", view);
    model = glm::mat4(1.0f);
    model = glm::translate(model, lightPos);
    model = glm::scale(model, glm::vec3(0.2f));// a smaller cube
    lightCubeShader.setMat4("model", model);

    glBindVertexArray(lightCubeVAO);
    glDrawArrays(GL_TRIANGLES, 0, 36);


    // glfw: swap buffers and poll IO events (keys pressed/released, mouse moved etc.)
    // -------------------------------------------------------------------------------
    glfwSwapBuffers(window);
    glfwPollEvents();
  }

  // de-allocate all resources once they've outlived their purpose (before glfwTerminate destroys the OpenGL context):
  // ------------------------------------------------------------------------
  glDeleteVertexArrays(1, &cubeVAO);
  glDeleteVertexArrays(1, &lightCubeVAO);
  glDeleteBuffers(1, &VBO);
  glDeleteProgram(lightingShader.ID);
  glDeleteProgram(lightCubeShader.ID);

  // glfw: terminate, clearing all previously allocated GLFW resources.
  // ------------------------------------------------------------------
  glfwTerminate();
  return 0;
}

// process all input: query GLFW whether relevant keys are pressed/released this frame and react accordingly
// ---------------------------------------------------------------------------------------------------------
void processInput(GLFWwindow *window)
{
  if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) { glfwSetWindowShouldClose(window, GLFW_TRUE); }

  if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) { camera.ProcessKeyboard(Camera_Movement::FORWARD, deltaTime); }
  if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) { camera.ProcessKeyboard(Camera_Movement::BACKWARD, deltaTime); }
  if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) { camera.ProcessKeyboard(Camera_Movement::LEFT, deltaTime); }
  if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) { camera.ProcessKeyboard(Camera_Movement::RIGHT, deltaTime); }
}

// glfw: whenever the window size changed (by OS or user resize) this callback function executes
// ---------------------------------------------------------------------------------------------
void framebuffer_size_callback(GLFWwindow * /*window*/, int width, int height)
{
  // make sure the viewport matches the new window dimensions; note that width and
  // height will be significantly larger than specified on retina displays.
  glViewport(0, 0, width, height);
}


// glfw: whenever the mouse moves, this callback is called
// -------------------------------------------------------
void mouse_callback(GLFWwindow * /*window*/, double xposIn, double yposIn)
{
  const auto xpos = static_cast<float>(xposIn);
  const auto ypos = static_cast<float>(yposIn);

  if (firstMouse) {
    lastX = xpos;
    lastY = ypos;
    firstMouse = false;
  }

  const float xoffset = xpos - lastX;
  const float yoffset = lastY - ypos;// reversed since y-coordinates go from bottom to top

  lastX = xpos;
  lastY = ypos;

  camera.ProcessMouseMovement(xoffset, yoffset);
}

// glfw: whenever the mouse scroll wheel scrolls, this callback is called
// ----------------------------------------------------------------------
void scroll_callback(GLFWwindow * /*window*/, double /*xoffset*/, double yoffset)
{
  camera.ProcessMouseScroll(static_cast<float>(yoffset));
}
