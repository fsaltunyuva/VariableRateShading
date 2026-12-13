#include<iostream>
#include<vector>
#include<cstring>
#include<glad/glad.h> // glad must be included before GLFW
#include<GLFW/glfw3.h>

#include "shader.h"
#include "camera.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

// settings
const unsigned int SCR_WIDTH = 800;
const unsigned int SCR_HEIGHT = 600;

// camera
Camera camera(glm::vec3(0.0f, 0.0f, 3.0f));
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouseMovement = true;

float deltaTime = 0.0f;	// Time between current frame and last frame
float lastFrame = 0.0f; // Time of last frame

// lighting
glm::vec3 lightPos(1.2f, 1.0f, 2.0f);

// ---------------- NVIDIA hardware VRS (GL_NV_shading_rate_image) ----------------
// glad was generated without extensions, so we declare the few enums and functions we use ourselves
// (values are from the GL_NV_shading_rate_image spec)
#define GL_SHADING_RATE_IMAGE_NV                     0x9563 // glEnable switch
#define GL_SHADING_RATE_IMAGE_TEXEL_WIDTH_NV         0x955C // how many screen pixels one shading rate image texel covers (16 on NVIDIA)
#define GL_SHADING_RATE_IMAGE_TEXEL_HEIGHT_NV        0x955D
#define GL_SHADING_RATE_1_INVOCATION_PER_PIXEL_NV    0x9565 // full rate (normal rendering)
#define GL_SHADING_RATE_1_INVOCATION_PER_1X2_PIXELS_NV 0x9566
#define GL_SHADING_RATE_1_INVOCATION_PER_2X1_PIXELS_NV 0x9567
#define GL_SHADING_RATE_1_INVOCATION_PER_2X2_PIXELS_NV 0x9568
#define GL_SHADING_RATE_1_INVOCATION_PER_2X4_PIXELS_NV 0x9569
#define GL_SHADING_RATE_1_INVOCATION_PER_4X2_PIXELS_NV 0x956A
#define GL_SHADING_RATE_1_INVOCATION_PER_4X4_PIXELS_NV 0x956B

typedef void (APIENTRYP PFNGLBINDSHADINGRATEIMAGENVPROC)(GLuint texture);
typedef void (APIENTRYP PFNGLSHADINGRATEIMAGEPALETTENVPROC)(GLuint viewport, GLuint first, GLsizei count, const GLenum* rates);
PFNGLBINDSHADINGRATEIMAGENVPROC    glBindShadingRateImageNV    = nullptr;
PFNGLSHADINGRATEIMAGEPALETTENVPROC glShadingRateImagePaletteNV = nullptr;

// keys 1-7 pick the rate used on the RIGHT half of the screen. the left half always stays at full rate for comparison
const GLenum vrsRates[] = {
    GL_SHADING_RATE_1_INVOCATION_PER_PIXEL_NV,      // key 1
    GL_SHADING_RATE_1_INVOCATION_PER_1X2_PIXELS_NV, // key 2
    GL_SHADING_RATE_1_INVOCATION_PER_2X1_PIXELS_NV, // key 3
    GL_SHADING_RATE_1_INVOCATION_PER_2X2_PIXELS_NV, // key 4
    GL_SHADING_RATE_1_INVOCATION_PER_2X4_PIXELS_NV, // key 5
    GL_SHADING_RATE_1_INVOCATION_PER_4X2_PIXELS_NV, // key 6
    GL_SHADING_RATE_1_INVOCATION_PER_4X4_PIXELS_NV, // key 7
};
const char* vrsRateNames[] = { "1x1", "1x2", "2x1", "2x2", "2x4", "4x2", "4x4" };
int vrsRateIndex = 3; // start at 2x2

bool hasExtension(const char* name)
{
    GLint count = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &count);
    for (GLint i = 0; i < count; ++i)
        if (std::strcmp((const char*)glGetStringi(GL_EXTENSIONS, i), name) == 0)
            return true;
    return false;
}

int main()
{
#pragma region GLFW_GLAD_CALLBACKS
    glfwInit(); // Initialize GLFW

    // Set GLFW version to 4.6 (GL_NV_shading_rate_image is written against GL 4.5+, and we use glTexStorage2D)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);

    // Set GLFW to use the core profile (no deprecated functions)
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    //glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

    // fixed size window: the VRS image and the scene FBO are created once with the window's size
    glfwWindowHint(GLFW_RESIZABLE, GL_FALSE);

    // Create a windowed mode window and its OpenGL context
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "VRS  |  left: 1x1  |  right: 2x2", NULL, NULL);
    
    // Check if window creation was successful
    if (window == NULL)
    {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window); // Make the window's context current (required for OpenGL calls)

    // Initialize GLAD (OpenGL function loader)
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    // real pixel size of the window (can be bigger than 800x600 with Windows display scaling)
    int fbWidth, fbHeight;
    glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
    glViewport(0, 0, fbWidth, fbHeight); // Set the viewport size for OpenGL rendering

    void processInput(GLFWwindow* window); // Function prototype for processing input

    void mouse_callback(GLFWwindow* window, double xposIn, double yposIn); // xpos and ypos represent current mouse positions
    glfwSetCursorPosCallback(window, mouse_callback); // each time the mouse moves, the mouse_callback function is called

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED); // hide the cursor and capture it

    void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
    glfwSetScrollCallback(window, scroll_callback);
#pragma endregion

    // TEXTURE LOAD
#pragma region TEXTURE_LOAD
    int width, height, nrChannels;
    unsigned char *data = stbi_load("textures/container.jpg", &width, &height, &nrChannels, 0);

    unsigned int texture1;
    glGenTextures(1, &texture1); // how many textures we want to generate, array of uint (single uint in this case)
    glBindTexture(GL_TEXTURE_2D, texture1);

    // set the texture wrapping/filtering options (on the currently bound texture object)
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); // texture wrapping option
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT); // texture wrapping option
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); // linearly interpolate btw. closest mipmaps and sample via linear interpolation
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); // use linear interpolation when magnifying (mipmap is based on downscaling, not magnifying)

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
    // texture target, mipmap level for current texture, format to store, width, height, legacy stuff dont care, format of source image, data type of source image, image data

    glGenerateMipmap(GL_TEXTURE_2D);

    stbi_image_free(data); // :)
#pragma endregion

    Shader lightingShader("shaders/basic_lighting.vs", "shaders/basic_lighting.fs");

#pragma region VAO_VBO
    float vertices[] = {
        // positions          // normals           // texture coords
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,
         0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
        -0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,

        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   0.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   1.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   0.0f, 0.0f,

        -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
        -0.5f,  0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 1.0f,
        -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 0.0f,
        -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,

         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
         0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,

        -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 1.0f,
         0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f,
        -0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 0.0f,
        -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,

        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f,
        -0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 0.0f,
        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f
    };

    // configure the cube's VAO (and VBO)
    unsigned int VBO, cubeVAO;
    glGenVertexArrays(1, &cubeVAO);
    glGenBuffers(1, &VBO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    glBindVertexArray(cubeVAO);

    // position attribute
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3* sizeof(float)));
    glEnableVertexAttribArray(1);

    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
#pragma endregion

    glEnable(GL_DEPTH_TEST); // Enable automatic depth testing to discard fragments behind

#pragma region VRS_SETUP
    // 1) is the hardware VRS extension there? (Turing / RTX 20xx and newer)
    if (!hasExtension("GL_NV_shading_rate_image"))
    {
        std::cout << "GL_NV_shading_rate_image is not supported on this GPU/driver" << std::endl;
        glfwTerminate();
        return -1;
    }
    glBindShadingRateImageNV    = (PFNGLBINDSHADINGRATEIMAGENVPROC)glfwGetProcAddress("glBindShadingRateImageNV");
    glShadingRateImagePaletteNV = (PFNGLSHADINGRATEIMAGEPALETTENVPROC)glfwGetProcAddress("glShadingRateImagePaletteNV");

    // 2) the shading rate image: a small R8UI texture laid over the screen, one texel per 16x16 pixel tile.
    // each texel does NOT hold a rate directly, it holds an index into the palette (step 3)
    GLint tileW = 0, tileH = 0;
    glGetIntegerv(GL_SHADING_RATE_IMAGE_TEXEL_WIDTH_NV,  &tileW);
    glGetIntegerv(GL_SHADING_RATE_IMAGE_TEXEL_HEIGHT_NV, &tileH);

    int imageW = (fbWidth  + tileW - 1) / tileW; // 800/16 = 50
    int imageH = (fbHeight + tileH - 1) / tileH; // 600/16 = 38 (rounded up)

    // left half of the screen -> palette index 0, right half -> palette index 1
    std::vector<unsigned char> paletteIndices(imageW * imageH);
    for (int y = 0; y < imageH; ++y)
        for (int x = 0; x < imageW; ++x)
            paletteIndices[y * imageW + x] = (x < imageW / 2) ? 0 : 1; // it just writes the row number in palette, it says that "this tile should use 0th or 1st rule in palette"

    unsigned int shadingRateImage;
    glGenTextures(1, &shadingRateImage);
    glBindTexture(GL_TEXTURE_2D, shadingRateImage);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_R8UI, imageW, imageH); // must be R8UI (one unsigned byte per tile)
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1); // rows are 50 bytes, not a multiple of 4
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, imageW, imageH, GL_RED_INTEGER, GL_UNSIGNED_BYTE, paletteIndices.data());
    glBindShadingRateImageNV(shadingRateImage);

    // 3) the palette (for viewport 0): index -> actual rate. index 0 is always full rate,
    // index 1 is set every frame from the key the user pressed (see the main loop)
    GLenum fullRate = GL_SHADING_RATE_1_INVOCATION_PER_PIXEL_NV;
    glShadingRateImagePaletteNV(0, 0, 1, &fullRate);

    // 4) turn it on. from now on every draw call uses the image + palette to pick its shading rate
    glEnable(GL_SHADING_RATE_IMAGE_NV);

    // 5) VRS is ignored when drawing straight to the window (default framebuffer), it only works on an FBO.
    // so we draw the scene into an FBO (color + depth) and copy it to the window at the end of the frame
    unsigned int sceneFBO, sceneColor, sceneDepth;
    glGenFramebuffers(1, &sceneFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);

    glGenRenderbuffers(1, &sceneColor);
    glBindRenderbuffer(GL_RENDERBUFFER, sceneColor);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, fbWidth, fbHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, sceneColor);

    glGenRenderbuffers(1, &sceneDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, sceneDepth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, fbWidth, fbHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, sceneDepth);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::cout << "ERROR: scene framebuffer is not complete" << std::endl;
#pragma endregion

    // Main loop
    while (!glfwWindowShouldClose(window))
    {
        // per-frame time logic
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processInput(window);


        // VRS: palette entry 1 (the right half of the screen) gets the rate picked with keys 1-7
        glShadingRateImagePaletteNV(0, 1, 1, &vrsRates[vrsRateIndex]);

        // a normal, single forward pass (into our FBO). VRS needs nothing special here, the hardware just runs
        // the fragment shader once per 1x1, 2x2, 4x4... block of pixels depending on the tile
        glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture1);

        lightingShader.use();
        lightingShader.setInt("texture1", 0);
        lightingShader.setVec3("lightPos", lightPos);
        lightingShader.setVec3("viewPos", camera.Position);
        lightingShader.setVec3("objectColor", 1.0f, 0.5f, 0.31f);
        lightingShader.setVec3("lightColor",  1.0f, 1.0f, 1.0f);

        // view/projection transformations
        glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
        glm::mat4 view = camera.GetViewMatrix();
        lightingShader.setMat4("projection", projection);
        lightingShader.setMat4("view", view);

        // world transformation
        glm::mat4 model = glm::mat4(1.0f);
        lightingShader.setMat4("model", model);

        // render the whole cube (all 36 vertices)
        glBindVertexArray(cubeVAO);
        glDrawArrays(GL_TRIANGLES, 0, 36);

        // copy the finished frame from the FBO to the window
        glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glBlitFramebuffer(0, 0, fbWidth, fbHeight, 0, 0, fbWidth, fbHeight, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // glfw: swap buffers and poll IO events (keys pressed/released, mouse moved etc.)
        // -------------------------------------------------------------------------------
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // optional: de-allocate all resources once they've outlived their purpose:
    glDeleteVertexArrays(1, &cubeVAO);
    glDeleteBuffers(1, &VBO);
    glDeleteTextures(1, &texture1);
    glDeleteTextures(1, &shadingRateImage);
    glDeleteRenderbuffers(1, &sceneColor);
    glDeleteRenderbuffers(1, &sceneDepth);
    glDeleteFramebuffers(1, &sceneFBO);

    // glfw: terminate, clearing all previously allocated GLFW resources.
    glfwTerminate();
    return 0;
}

// Function to process input (e.g., close the window when the escape key is pressed)
void processInput(GLFWwindow* window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        camera.ProcessKeyboard(FORWARD, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        camera.ProcessKeyboard(BACKWARD, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        camera.ProcessKeyboard(LEFT, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        camera.ProcessKeyboard(RIGHT, deltaTime);

    // keys 1-7 pick the VRS rate of the right half: 1 = 1x1 (off) ... 7 = 4x4
    for (int key = 1; key <= 7; ++key)
        if (glfwGetKey(window, GLFW_KEY_0 + key) == GLFW_PRESS && vrsRateIndex != key - 1)
        {
            vrsRateIndex = key - 1;
            std::string title = std::string("VRS  |  left: 1x1  |  right: ") + vrsRateNames[vrsRateIndex];
            glfwSetWindowTitle(window, title.c_str());
        }
}

void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (firstMouseMovement)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouseMovement = false;
    }

    // offset movement between the last and current frame
    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; // reversed since y-coordinates range from bottom to top

    lastX = xpos;
    lastY = ypos;

    camera.ProcessMouseMovement(xoffset, yoffset);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}
