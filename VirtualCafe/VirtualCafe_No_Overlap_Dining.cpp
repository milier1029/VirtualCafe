// Virtual Cafe - Seating clearance + distinctive G lamp shapes for CG midterm, 2026-11-03
// UV texture mapping, material-dependent specular shading, Blinn-Phong multi-light,
// procedural surface of revolution lamps, and keyboard/mouse camera navigation.
// Branch: material-texture. Keep the original main.cpp excluded from build.

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>

#include <vector>
#include <cmath>
#include <algorithm>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
glm::vec3 coffeeMachineColor = 
glm::vec3(0.72f, 0.74f, 0.76f);
float chairOffsetX = 0.0f;
bool isUIMode = false;
const char* vertexShaderSource = R"(
#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoord;

out vec3 Normal;
out vec3 FragPos;
out vec2 TexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main() {
    FragPos = vec3(model * vec4(aPos, 1.0));
    Normal = mat3(transpose(inverse(model))) * aNormal;
    TexCoord = aTexCoord;

    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";

const char* fragmentShaderSource = R"(
#version 330 core
out vec4 FragColor;
in vec3 Normal;
in vec3 FragPos;
in vec2 TexCoord;
uniform vec3 objectColor;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform bool toonMode;
uniform bool useTexture;
uniform sampler2D surfaceTexture;
uniform vec2 texScale;
uniform float specularStrength;
uniform float shininess;
void main() {
    vec3 baseColor = objectColor;
    if (useTexture) baseColor *= texture(surfaceTexture, TexCoord * texScale).rgb;
    vec3 norm = normalize(Normal);
    vec3 result = vec3(0.0);
    if (toonMode) {
        vec3 d = normalize(vec3(0.5, 1.0, 0.7));
        float n = max(dot(norm, d), 0.0);
        float band = n > 0.75 ? 1.0 : n > 0.45 ? 0.76 : n > 0.20 ? 0.55 : 0.36;
        result = baseColor * band;
    } else {
        // Coursework: Phong/Blinn-Phong material + two localized light sources.
        vec3 ambient = baseColor * vec3(0.33, 0.30, 0.27);
        vec3 viewDir = normalize(viewPos - FragPos);
        vec3 diffuseAcc = vec3(0.0);
        vec3 specAcc = vec3(0.0);
        for (int i = 0; i < 3; ++i) {
            vec3 p = i == 0 ? lightPos : (i == 1 ? vec3(-5.6, 5.0, 2.3) : vec3(4.7, 5.0, -1.6));
            vec3 lightColor = i == 0 ? vec3(1.0, 0.94, 0.83) : vec3(1.0, 0.86, 0.71);
            vec3 ray = p - FragPos;
            float dist = length(ray);
            vec3 lightDir = normalize(ray);
            float atten = 1.0 / (1.0 + 0.055 * dist + 0.018 * dist * dist);
            float ndotl = max(dot(norm, lightDir), 0.0);
            diffuseAcc += lightColor * ndotl * atten * (i == 0 ? 0.56 : 0.72);
            vec3 halfDir = normalize(lightDir + viewDir);
            float spec = pow(max(dot(norm, halfDir), 0.0), max(shininess, 2.0));
            specAcc += lightColor * specularStrength * spec * atten * 0.82;
        }
        result = ambient + diffuseAcc * baseColor + specAcc;
    }
    // Retain material contrast; previous aggressive roll-off washed everything grey.
    result = clamp(result, 0.0, 1.0);
    FragColor = vec4(pow(result, vec3(1.12)), 1.0);
}
)";

// Texture 0 = untextured, 1 = procedural wood, 2 = procedural floor tile.
GLuint gWoodTexture = 0;
GLuint gFloorTexture = 0;

GLuint createProceduralTexture(bool wood) {
    const int N = 256;
    std::vector<unsigned char> pixels(N * N * 3);
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            float v = 0.0f;
            int r = 0, g = 0, b = 0;
            if (wood) {
                float wave = sin(y * 0.062f + sin(x * 0.012f) * 0.38f + sin(x * 0.021f + y * 0.014f) * 0.20f);
                float fine = sin(y * 0.47f + x * 0.07f) * 0.10f;
                v = 0.5f + 0.5f * (wave * 0.7f + fine);
                r = static_cast<int>(144 + 24 * v);
                g = static_cast<int>(104 + 21 * v);
                b = static_cast<int>(72 + 15 * v);
            } else {
                int tileX = x / 64, tileY = y / 64;
                bool grout = x % 64 < 1 || y % 64 < 1;
                int variation = ((tileX * 11 + tileY * 7) % 5) * 3;
                r = grout ? 190 : 214 + variation;
                g = grout ? 182 : 204 + variation;
                b = grout ? 168 : 188 + variation;
            }
            int k = (y * N + x) * 3;
            pixels[k] = static_cast<unsigned char>(std::min(255, r));
            pixels[k + 1] = static_cast<unsigned char>(std::min(255, g));
            pixels[k + 2] = static_cast<unsigned char>(std::min(255, b));
        }
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, N, N, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    return texture;
}

GLuint createShaderProgram() {
    GLuint vertex = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertex, 1, &vertexShaderSource, NULL);
    glCompileShader(vertex);

    GLuint fragment = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragment, 1, &fragmentShaderSource, NULL);
    glCompileShader(fragment);

    GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);

    glDeleteShader(vertex);
    glDeleteShader(fragment);

    return program;
}

void drawCube(GLuint VAO, GLuint shader,
    glm::vec3 position, glm::vec3 scale, glm::vec3 color,
    int textureType = 0, float specularStrength = 0.05f, float shininess = 16.0f) {

    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, position);
    model = glm::scale(model, scale);

    glUniformMatrix4fv(
        glGetUniformLocation(shader, "model"),
        1, GL_FALSE, glm::value_ptr(model)
    );

    glUniform3fv(
        glGetUniformLocation(shader, "objectColor"),
        1, glm::value_ptr(color)
    );

    glUniform1i(glGetUniformLocation(shader, "useTexture"), textureType != 0);
    glUniform1f(glGetUniformLocation(shader, "specularStrength"), specularStrength);
    glUniform1f(glGetUniformLocation(shader, "shininess"), shininess);
    glUniform2f(glGetUniformLocation(shader, "texScale"), 1.0f, 1.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textureType == 1 ? gWoodTexture :
        (textureType == 2 ? gFloorTexture : 0));
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);
}


// Three different seating designs prevent repetitive furniture.
// style 0: compact square, 1: rectangular family table, 2: slim bistro table.
void drawTableStyle(GLuint VAO, GLuint shader, float x, float z, int style) {
    float width = style == 1 ? 2.8f : (style == 2 ? 1.2f : 1.9f);
    float depth = style == 1 ? 1.5f : (style == 2 ? 1.2f : 1.4f);
    float surfaceY = style == 2 ? 1.12f : 1.0f;
    glm::vec3 tone = style == 1 ? glm::vec3(0.74f, 0.60f, 0.48f) :
                     (style == 2 ? glm::vec3(0.86f, 0.73f, 0.54f) : glm::vec3(1.0f));
    drawCube(VAO, shader, {x, surfaceY, z}, {width, 0.14f, depth}, tone, 1, 0.11f);
    if (style == 2) {
        // Single pedestal and broad stable foot for the two-seat bistro table.
        drawCube(VAO, shader, {x, 0.58f, z}, {0.15f, 1.05f, 0.15f},
                 glm::vec3(0.32f, 0.34f, 0.35f), 0, 0.60f, 48.0f);
        drawCube(VAO, shader, {x, 0.08f, z}, {0.72f, 0.10f, 0.72f},
                 glm::vec3(0.30f, 0.32f, 0.33f), 0, 0.55f);
    } else {
        for (float dx : {-width * 0.41f, width * 0.41f}) {
            for (float dz : {-depth * 0.39f, depth * 0.39f}) {
                drawCube(VAO, shader, {x + dx, 0.49f, z + dz},
                         {0.14f, 0.98f, 0.14f}, tone, 1, 0.05f);
            }
        }
        // Decorative apron under tabletop.
        drawCube(VAO, shader, {x, 0.86f, z}, {width - 0.18f, 0.17f, depth - 0.18f},
                 glm::vec3(0.74f, 0.63f, 0.52f), 1, 0.06f);
    }
}

// Reuse this for original-style tables if other code calls drawTable.
void drawTable(GLuint VAO, GLuint shader, float x, float z) {
    drawTableStyle(VAO, shader, x, z, 0);
}

// Long upholstered-looking wall bench with a textured wooden frame.
// More believable three-seat wall banquette: upholstery, segmented cushions, wooden frame.
void drawBench(GLuint VAO, GLuint shader, float x, float z, float width) {
    const glm::vec3 cushion(0.42f, 0.56f, 0.50f);
    const glm::vec3 cushionEdge(0.31f, 0.42f, 0.38f);
    const glm::vec3 frame(0.74f, 0.60f, 0.45f);
    drawCube(VAO, shader, {x, 0.32f, z}, {width, 0.52f, 0.75f}, frame, 1, 0.06f);
    drawCube(VAO, shader, {x, 0.90f, z - 0.37f}, {width, 1.02f, 0.16f}, cushionEdge, 0, 0.035f);
    for (int i=0; i<3; ++i) {
        float cx = x + (i-1) * (width / 3.0f);
        drawCube(VAO, shader, {cx, 0.62f, z + 0.06f},
                 {width/3.0f-0.045f, 0.19f, 0.77f}, cushion, 0, 0.025f);
        drawCube(VAO, shader, {cx, 1.01f, z - 0.25f},
                 {width/3.0f-0.045f, 0.72f, 0.18f}, cushion, 0, 0.025f);
    }
    drawCube(VAO, shader, {x, 0.25f, z + 0.43f}, {width+0.07f, 0.14f, 0.10f}, frame, 1, 0.06f);
}

// A dedicated coffee-bean exhibition podium rather than another dining table.
void drawFeatureDisplay(GLuint VAO, GLuint shader, float x, float z) {
    glm::vec3 brass(0.78f, 0.59f, 0.32f);
    glm::vec3 ceramic(0.91f, 0.87f, 0.78f);
    glm::vec3 coffee(0.29f, 0.17f, 0.10f);
    drawCube(VAO, shader, {x, 0.58f, z}, {2.25f, 1.16f, 1.25f},
             glm::vec3(0.87f, 0.81f, 0.71f), 0, 0.13f);
    drawCube(VAO, shader, {x, 1.20f, z}, {2.40f, 0.12f, 1.40f},
             glm::vec3(0.94f, 0.80f, 0.64f), 1, 0.10f);
    for (float dx : {-0.65f, 0.0f, 0.65f}) {
        glm::vec3 body = dx == 0.0f ? ceramic : coffee;
        drawCube(VAO, shader, {x + dx, 1.48f, z}, {0.38f, 0.47f, 0.37f},
                 body, 0, dx == 0.0f ? 0.42f : 0.09f, 32.0f);
        drawCube(VAO, shader, {x + dx, 1.75f, z}, {0.43f, 0.07f, 0.41f},
                 brass, 0, 0.65f, 48.0f);
        drawCube(VAO, shader, {x + dx, 1.24f, z + 0.56f}, {0.41f, 0.08f, 0.06f},
                 brass, 0, 0.52f);
    }
}

void drawChair(GLuint VAO, GLuint shader, float x, float z, bool reverse = false) {
    glm::vec3 brown(0.92f, 0.87f, 0.76f);


    drawCube(VAO, shader, { x, 0.55f, z },
        { 0.7f, 0.12f, 0.7f }, brown);

    for (float dx : {-0.28f, 0.28f}) {
        for (float dz : {-0.28f, 0.28f}) {
            drawCube(VAO, shader,
                { x + dx, 0.27f, z + dz },
                { 0.1f, 0.54f, 0.1f }, brown);
        }
    }

    float backZ = reverse ? -0.3f : 0.3f;

    drawCube(VAO, shader, { x, 1.05f, z + backZ },
        { 0.7f, 0.9f, 0.1f }, brown);
}

// A sideways chair for seating on the left or right side of a table.
// leftSide=true means the chair faces +X; right side faces -X.
void drawSideChair(GLuint VAO, GLuint shader, float x, float z, bool leftSide) {
    const glm::vec3 cream(0.92f, 0.87f, 0.76f);
    drawCube(VAO, shader, {x, 0.55f, z}, {0.7f, 0.12f, 0.7f}, cream);
    for (float dx : {-0.28f, 0.28f}) {
        for (float dz : {-0.28f, 0.28f}) {
            drawCube(VAO, shader, {x + dx, 0.27f, z + dz},
                     {0.1f, 0.54f, 0.1f}, cream);
        }
    }
    // The chair back is away from the table, so both seats face inward.
    const float backX = x + (leftSide ? -0.30f : 0.30f);
    drawCube(VAO, shader, {backX, 1.05f, z},
             {0.1f, 0.90f, 0.7f}, cream);
}

void drawCounter(GLuint VAO, GLuint shader) {
    drawCube(VAO, shader,
        { 0.0f, 0.65f, -6.65f },
        { 4.0f, 1.3f, 1.2f },
        glm::vec3(0.82f), 1, 0.05f);

    drawCube(VAO, shader,
        { 0.0f, 1.35f, -6.65f },
        { 4.3f, 0.15f, 1.4f },
        glm::vec3(1.0f), 1, 0.06f);
}


void drawCoffeeMachine(GLuint VAO, GLuint shader) {
    
    glm::vec3 silver = coffeeMachineColor;
    glm::vec3 dark(0.25f, 0.26f, 0.28f);
    glm::vec3 white(0.95f, 0.90f, 0.82f);
    glm::vec3 black(0.10f, 0.10f, 0.11f);
    float x = 0.0f;
    float z = -6.65f;

    // Main machine body
    drawCube(VAO, shader,
        { x, 1.85f, z - 0.12f },
        { 1.4f, 0.85f, 0.65f }, silver, 0, 0.65f, 64.0f);

    // Top cover
    drawCube(VAO, shader,
        { x, 2.32f, z - 0.12f },
        { 1.5f, 0.12f, 0.75f }, dark);

    // Front control panel
    drawCube(VAO, shader,
        { x, 2.05f, z + 0.22f },
        { 1.2f, 0.28f, 0.05f }, black);

    // Control buttons
    for (float dx : {-0.4f, 0.0f, 0.4f}) {
        drawCube(VAO, shader,
            { x + dx, 2.05f, z + 0.26f },
            { 0.12f, 0.12f, 0.04f },
            { 0.25f, 0.75f, 0.55f });
    }


    // Two coffee outlets
    for (float dx : {-0.35f, 0.35f}) {
        drawCube(VAO, shader,
            { x + dx, 1.58f, z + 0.28f },
            { 0.22f, 0.22f, 0.22f }, dark);

        drawCube(VAO, shader,
            { x + dx, 1.43f, z + 0.32f },
            { 0.06f, 0.14f, 0.06f }, black);
    }

    // Drip tray
    drawCube(VAO, shader,
        { x, 1.45f, z + 0.45f },
        { 1.25f, 0.08f, 0.55f }, dark);

    // Two coffee cups
    for (float dx : {-0.35f, 0.35f}) {
        drawCube(VAO, shader,
            { x + dx, 1.55f, z + 0.48f },
            { 0.24f, 0.17f, 0.24f }, white);

        drawCube(VAO, shader,
            { x + dx + 0.15f, 1.57f, z + 0.48f },
            { 0.08f, 0.10f, 0.07f }, white);
    }

    // Steam wand
    drawCube(VAO, shader,
        { x + 0.78f, 1.62f, z + 0.25f },
        { 0.06f, 0.40f, 0.06f }, silver);
}

void drawMenu(GLuint VAO, GLuint shader) {
    glm::vec3 black(0.12f, 0.12f, 0.12f);
    glm::vec3 cream(0.95f, 0.90f, 0.75f);

    drawCube(VAO, shader,
        { 0.0f, 3.2f, -7.88f },
        { 3.0f, 1.5f, 0.12f }, black);

    for (int i = 0; i < 4; i++) {
        drawCube(VAO, shader,
            { -0.5f, 3.65f - i * 0.28f, -7.79f },
            { 1.4f, 0.07f, 0.04f }, cream);
    }

    drawCube(VAO, shader,
        { 0.75f, 3.2f, -7.79f },
        { 0.35f, 0.8f, 0.04f },
        { 0.65f, 0.40f, 0.20f });
}


// Cafe exhibition details: two shelves with coffee products and wall accents.
// All elements reuse the existing cube mesh, material lighting and shading.
void drawCafeExhibition(GLuint VAO, GLuint shader) {
    const glm::vec3 darkWood(0.56f, 0.38f, 0.24f);
    const glm::vec3 brass(0.76f, 0.59f, 0.32f);
    const glm::vec3 cream(0.96f, 0.90f, 0.78f);
    const glm::vec3 glass(0.44f, 0.53f, 0.47f);
    const glm::vec3 coffee(0.35f, 0.19f, 0.10f);

    // Back-wall shelves at either side of the existing menu board.
    for (float side : {-1.0f, 1.0f}) {
        const float x = side * 3.75f;
        for (float y : {2.35f, 3.20f}) {
            drawCube(VAO, shader, {x, y, -7.67f}, {2.4f, 0.10f, 0.52f},
                     glm::vec3(0.85f, 0.73f, 0.59f), 1, 0.07f);
            // Small containers and packages, displayed as individual products.
            for (float dx : {-0.7f, 0.0f, 0.7f}) {
                drawCube(VAO, shader, {x + dx, y + 0.24f, -7.68f},
                         {0.27f, 0.37f, 0.24f}, (dx == 0.0f ? glass : coffee),
                         0, dx == 0.0f ? 0.38f : 0.06f, 32.0f);
                drawCube(VAO, shader, {x + dx, y + 0.45f, -7.68f},
                         {0.31f, 0.06f, 0.28f}, brass, 0, 0.45f, 48.0f);
            }
        }
    }

    // A narrow wooden skirting board gives the room a more finished edge.
    drawCube(VAO, shader, {0.0f, 0.15f, -7.90f}, {15.8f, 0.30f, 0.12f}, darkWood);
    drawCube(VAO, shader, {-7.90f, 0.15f, 0.0f}, {0.12f, 0.30f, 15.8f}, darkWood);
    drawCube(VAO, shader, {7.90f, 0.15f, 0.0f}, {0.12f, 0.30f, 15.8f}, darkWood);

    // Small framed coffee-themed abstract wall signs on the side walls.
    for (float side : {-1.0f, 1.0f}) {
        drawCube(VAO, shader, {side * 7.88f, 2.95f, -1.40f},
                 {0.10f, 1.12f, 1.65f}, darkWood);
        drawCube(VAO, shader, {side * 7.80f, 2.95f, -1.40f},
                 {0.04f, 0.94f, 1.47f}, cream);
        drawCube(VAO, shader, {side * 7.77f, 2.92f, -1.40f},
                 {0.025f, 0.44f, 0.58f}, coffee);
    }
}

void drawPlant(GLuint VAO, GLuint shader, float x, float z) {
    glm::vec3 pot(0.94f, 0.88f, 0.76f);
    glm::vec3 soil(0.35f, 0.25f, 0.17f);
    glm::vec3 stem(0.28f, 0.43f, 0.25f);
    glm::vec3 leaf(0.40f, 0.62f, 0.35f);
    glm::vec3 leafLight(0.56f, 0.73f, 0.42f);

    drawCube(VAO, shader,
        { x, 1.19f, z },
        { 0.30f, 0.23f, 0.30f }, pot);

    drawCube(VAO, shader,
        { x, 1.31f, z },
        { 0.26f, 0.02f, 0.26f }, soil);

    drawCube(VAO, shader,
        { x, 1.48f, z },
        { 0.045f, 0.34f, 0.045f }, stem);

    drawCube(VAO, shader,
        { x - 0.16f, 1.53f, z },
        { 0.30f, 0.08f, 0.13f }, leaf);

    drawCube(VAO, shader,
        { x + 0.16f, 1.60f, z },
        { 0.30f, 0.08f, 0.13f }, leafLight);

    drawCube(VAO, shader,
        { x, 1.68f, z - 0.13f },
        { 0.13f, 0.08f, 0.28f }, leaf);

    drawCube(VAO, shader,
        { x, 1.74f, z + 0.10f },
        { 0.13f, 0.08f, 0.25f }, leafLight);
}

void createCylinder(
    GLuint& VAO, GLuint& VBO, GLuint& EBO,
    float radius, float height, int segments) {

    std::vector<float> vertices;
    std::vector<unsigned int> indices;

    const float PI = 3.14159265359f;
    float innerRadius = radius * 0.8f;

    auto addVertex = [&](float x, float y, float z,
        float nx, float ny, float nz) {
            vertices.insert(vertices.end(),
                { x, y, z, nx, ny, nz });
        };

    for (int i = 0; i <= segments; i++) {
        float angle = 2.0f * PI * i / segments;
        float x = cos(angle);
        float z = sin(angle);

        addVertex(radius * x, 0.0f, radius * z,
            x, 0.0f, z);

        addVertex(radius * x, height, radius * z,
            x, 0.0f, z);

        addVertex(innerRadius * x, height, innerRadius * z,
            -x, 0.0f, -z);

        addVertex(innerRadius * x, 0.04f, innerRadius * z,
            -x, 0.0f, -z);
    }

    for (int i = 0; i < segments; i++) {
        unsigned int k = 4 * i;

        indices.insert(indices.end(), {
            k, k + 1, k + 4,
            k + 1, k + 5, k + 4,

            k + 1, k + 2, k + 5,
            k + 2, k + 6, k + 5,

            k + 2, k + 3, k + 6,
            k + 3, k + 7, k + 6
            });
    }


    unsigned int bottomCenter =
        static_cast<unsigned int>(vertices.size() / 6);

    addVertex(
        0.0f, 0.04f, 0.0f,
        0.0f, 1.0f, 0.0f
    );

    for (int i = 0; i <= segments; i++) {
        float angle = 2.0f * PI * i / segments;

        float x = cos(angle);
        float z = sin(angle);

        addVertex(
            innerRadius * x, 0.04f, innerRadius * z,
            0.0f, 1.0f, 0.0f
        );
    }

    for (int i = 0; i < segments; i++) {
        indices.push_back(bottomCenter);
        indices.push_back(bottomCenter + i + 1);
        indices.push_back(bottomCenter + i + 2);
    }


    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER,
        vertices.size() * sizeof(float),
        vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
        indices.size() * sizeof(unsigned int),
        indices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        1, 3, GL_FLOAT, GL_FALSE,
        6 * sizeof(float),
        (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}


void drawCupHandle(GLuint VAO, GLuint shader) {
    glm::vec3 cream(0.95f, 0.88f, 0.72f);

    float x = 1.25f;
    float y = 1.43f;
    float z = -6.65f;

    drawCube(VAO, shader,
        { x + 0.20f, y + 0.19f, z },
        { 0.14f, 0.045f, 0.055f }, cream);

    drawCube(VAO, shader,
        { x + 0.26f, y + 0.12f, z },
        { 0.045f, 0.17f, 0.055f }, cream);

    drawCube(VAO, shader,
        { x + 0.20f, y + 0.05f, z },
        { 0.14f, 0.045f, 0.055f }, cream);
}


// Practice: procedural surface of revolution. G toggles 32-sided bell / 4-sided square shade.
// A curved pendant silhouette replaces the old sharp cone.
void createLampshade(GLuint& VAO, GLuint& VBO, GLuint& EBO,
    float topRadius, float bottomRadius, float height, int segments) {
    std::vector<float> v;
    std::vector<unsigned int> idx;
    const float PI = 3.14159265359f;
    // Local Y from bottom to top, curved profile approximated by stacked rings.
    // 32 sides: gently curved cafe pendant; 4 sides: distinctly angular, wide square industrial shade.
    const bool angular = segments <= 4;
    const float rad[5] = {angular ? bottomRadius*1.50f : bottomRadius,
                          angular ? bottomRadius*1.40f : bottomRadius*0.96f,
                          angular ? bottomRadius*0.95f : bottomRadius*0.73f,
                          angular ? bottomRadius*0.44f : bottomRadius*0.39f,
                          topRadius};
    const float ys[5]  = {0.0f, height*0.12f, height*0.50f, height*0.84f, height};
    for (int row=0; row<5; ++row) {
        for (int i=0; i<=segments; ++i) {
            float a=2.0f*PI*i/segments + (angular ? PI*0.25f : 0.0f);
            float cs=cos(a), sn=sin(a);
            float dr= row == 4 ? (rad[4]-rad[3])/(ys[4]-ys[3])
                                  : (rad[std::min(4,row+1)]-rad[std::max(0,row-1)]) /
                                    (ys[std::min(4,row+1)]-ys[std::max(0,row-1)]);
            glm::vec3 normal=glm::normalize(glm::vec3(cs,-dr,sn));
            v.insert(v.end(),{rad[row]*cs,ys[row],rad[row]*sn,normal.x,normal.y,normal.z});
        }
    }
    for(int row=0;row<4;++row) for(int i=0;i<segments;++i) {
        unsigned int a=row*(segments+1)+i, b=(row+1)*(segments+1)+i;
        idx.insert(idx.end(),{a,a+1,b,b,a+1,b+1});
    }
    glGenVertexArrays(1,&VAO); glGenBuffers(1,&VBO); glGenBuffers(1,&EBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER,VBO);
    glBufferData(GL_ARRAY_BUFFER,v.size()*sizeof(float),v.data(),GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,idx.size()*sizeof(unsigned int),idx.data(),GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

// Mixed pendant design: different sizes, heights and trim details.
// G switches visibly between a 32-sided curved shade and a 4-sided square industrial shade.
void drawPendantLamp(
    GLuint cubeVAO, GLuint lampVAO, GLuint shader,
    float x, float z, int lampSegments,
    float size = 1.0f, float drop = 0.0f, int style = 0) {

    glm::vec3 cream = lampSegments <= 4
        ? glm::vec3(0.32f, 0.39f, 0.40f)  // dark metal square industrial style
        : (style == 0 ? glm::vec3(0.94f, 0.88f, 0.76f)
                      : glm::vec3(0.74f, 0.66f, 0.55f));
    glm::vec3 dark(0.32f, 0.28f, 0.24f);
    const float shadeY = 4.78f - drop;
    const float capY = shadeY + 0.50f * size;
    const float cableTop = 6.0f;
    const float cableHeight = std::max(0.08f, cableTop - capY);
    drawCube(cubeVAO, shader, {x, capY + cableHeight * 0.5f, z},
             {0.035f, cableHeight, 0.035f}, dark);
    drawCube(cubeVAO, shader, {x, capY, z},
             {0.18f * size, 0.12f, 0.18f * size}, dark, 0, 0.30f);
    // Visible dark collar and warm underside improve silhouette.
    drawCube(cubeVAO, shader, {x, shadeY + 0.06f, z},
             {0.18f * size, 0.11f, 0.18f * size}, dark);
    glm::mat4 model(1.0f);
    model = glm::translate(model, glm::vec3(x, shadeY, z));
    model = glm::scale(model, glm::vec3(size));
    glUniformMatrix4fv(glGetUniformLocation(shader, "model"), 1, GL_FALSE, glm::value_ptr(model));
    glUniform3fv(glGetUniformLocation(shader, "objectColor"), 1, glm::value_ptr(cream));
    glUniform1i(glGetUniformLocation(shader, "useTexture"), 0);
    glUniform1f(glGetUniformLocation(shader, "specularStrength"), 0.22f);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glBindVertexArray(lampVAO);
    glDrawElements(GL_TRIANGLES, lampSegments * 24, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
    // In square mode a wide gold-coloured illuminated base makes the G toggle obvious from afar.
    if (lampSegments <= 4) {
        drawCube(cubeVAO, shader, {x, shadeY + 0.005f * size, z},
                 {0.84f * size, 0.035f, 0.84f * size},
                 glm::vec3(0.95f, 0.75f, 0.43f), 0, 0.36f, 32.0f);
    }
    // A compact glowing disc nested deeper into the shade.
    drawCube(cubeVAO, shader, {x, shadeY + 0.22f * size, z},
             {0.16f * size, 0.035f, 0.16f * size},
             glm::vec3(0.98f, 0.84f, 0.62f), 0, 0.04f);
}

glm::vec3 cameraPos(0.0f, 2.05f, 6.0f);
glm::vec3 cameraFront(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp(0.0f, 1.0f, 0.0f);

float cameraSpeed = 2.9f;

bool toonMode = false;
bool tKeyPressed = false;
bool gKeyPressed = false;

float yaw = -90.0f;
float pitch = 0.0f;
float lastX = 500.0f;
float lastY = 350.0f;
bool firstMouse = true;
void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
    if (isUIMode) {
        ImGuiIO& io = ImGui::GetIO();
        io.MousePos = ImVec2((float)xpos, (float)ypos);
        return;
    }
    if (firstMouse) {
        lastX = (float)xpos;
        lastY = (float)ypos;
        firstMouse = false;
    }

    float xoffset = (float)xpos - lastX;
    float yoffset = lastY - (float)ypos;

    lastX = (float)xpos;
    lastY = (float)ypos;

    float sensitivity = 0.1f;
    xoffset *= sensitivity;
    yoffset *= sensitivity;

    yaw += xoffset;
    pitch += yoffset;

    pitch = glm::clamp(pitch, -89.0f, 89.0f);

    glm::vec3 direction;
    direction.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    direction.y = sin(glm::radians(pitch));
    direction.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));

    cameraFront = glm::normalize(direction);
}


int main() {

    if (!glfwInit()) return -1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(
        1000, 700, "Virtual Cafe", NULL, NULL
    );

    if (!window) {
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwTerminate();
        return -1;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    glEnable(GL_DEPTH_TEST);


    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);



    float vertices[] = {
        // Back
        -0.5f,-0.5f,-0.5f,  0.0f, 0.0f,-1.0f, 0.0f, 0.0f,
         0.5f,-0.5f,-0.5f,  0.0f, 0.0f,-1.0f, 1.0f, 0.0f,
         0.5f, 0.5f,-0.5f,  0.0f, 0.0f,-1.0f, 1.0f, 1.0f,
        -0.5f, 0.5f,-0.5f,  0.0f, 0.0f,-1.0f, 0.0f, 1.0f,

        // Front
        -0.5f,-0.5f, 0.5f,  0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
         0.5f,-0.5f, 0.5f,  0.0f, 0.0f, 1.0f, 1.0f, 0.0f,
         0.5f, 0.5f, 0.5f,  0.0f, 0.0f, 1.0f, 1.0f, 1.0f,
        -0.5f, 0.5f, 0.5f,  0.0f, 0.0f, 1.0f, 0.0f, 1.0f,

        // Left
        -0.5f,-0.5f,-0.5f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        -0.5f,-0.5f, 0.5f, -1.0f, 0.0f, 0.0f, 1.0f, 0.0f,
        -0.5f, 0.5f, 0.5f, -1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
        -0.5f, 0.5f,-0.5f, -1.0f, 0.0f, 0.0f, 0.0f, 1.0f,

        // Right
         0.5f,-0.5f,-0.5f,  1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
         0.5f,-0.5f, 0.5f,  1.0f, 0.0f, 0.0f, 1.0f, 0.0f,
         0.5f, 0.5f, 0.5f,  1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
         0.5f, 0.5f,-0.5f,  1.0f, 0.0f, 0.0f, 0.0f, 1.0f,

         // Top
         -0.5f, 0.5f,-0.5f,  0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
          0.5f, 0.5f,-0.5f,  0.0f, 1.0f, 0.0f, 1.0f, 0.0f,
          0.5f, 0.5f, 0.5f,  0.0f, 1.0f, 0.0f, 1.0f, 1.0f,
         -0.5f, 0.5f, 0.5f,  0.0f, 1.0f, 0.0f, 0.0f, 1.0f,

         // Bottom
         -0.5f,-0.5f,-0.5f,  0.0f,-1.0f, 0.0f, 0.0f, 0.0f,
          0.5f,-0.5f,-0.5f,  0.0f,-1.0f, 0.0f, 1.0f, 0.0f,
          0.5f,-0.5f, 0.5f,  0.0f,-1.0f, 0.0f, 1.0f, 1.0f,
         -0.5f,-0.5f, 0.5f,  0.0f,-1.0f, 0.0f, 0.0f, 1.0f,
    };

    unsigned int indices[] = {
        0,1,2, 2,3,0,
        4,5,6, 6,7,4,
        8,9,10, 10,11,8,
        12,13,14, 14,15,12,
        16,17,18, 18,19,16,
        20,21,22, 22,23,20
    };


    GLuint VAO, VBO, EBO;

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER,
        sizeof(vertices), vertices, GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
        sizeof(indices), indices, GL_STATIC_DRAW);


    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        8 * sizeof(float), (void*)0
    );
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        1, 3, GL_FLOAT, GL_FALSE,
        8 * sizeof(float), (void*)(3 * sizeof(float))
    );
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE,
        8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);


    GLuint shader = createShaderProgram();
    gWoodTexture = createProceduralTexture(true);
    gFloorTexture = createProceduralTexture(false);
    glUseProgram(shader);
    glUniform1i(glGetUniformLocation(shader, "surfaceTexture"), 0);
    glUniform1i(glGetUniformLocation(shader, "useTexture"), 0);
    glUniform2f(glGetUniformLocation(shader, "texScale"), 1.0f, 1.0f);
    glUniform1f(glGetUniformLocation(shader, "specularStrength"), 0.05f);
    glUniform1f(glGetUniformLocation(shader, "shininess"), 16.0f);


    GLuint cupVAO = 0;
    GLuint cupVBO = 0;
    GLuint cupEBO = 0;

    int cupSegments = 32;

    createCylinder(
        cupVAO, cupVBO, cupEBO,
        0.15f, 0.25f, cupSegments
    );


    GLuint lampVAO = 0;
    GLuint lampVBO = 0;
    GLuint lampEBO = 0;

    int lampSegments = 32;

    createLampshade(
        lampVAO, lampVBO, lampEBO,
        0.12f, 0.50f, 0.45f, lampSegments
    );


    float lastFrame = (float)glfwGetTime();

    while (!glfwWindowShouldClose(window)) {
        // ===== 按 M 键切换 UI/视角 模式 =====
        static bool mKeyPressed = false;
        if (glfwGetKey(window, GLFW_KEY_M) == GLFW_PRESS) {
            if (!mKeyPressed) {
                isUIMode = !isUIMode; // 翻转状态
                if (isUIMode) {
                    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL); // 显示鼠标
                }
                else {
                    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED); // 隐藏鼠标
                }
                firstMouse = true; // 重置鼠标防跳帧
                mKeyPressed = true;
            }
        }
        if (glfwGetKey(window, GLFW_KEY_M) == GLFW_RELEASE) {
            mKeyPressed = false;
        }
        // ===================================
        // ======================================
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ImGuiIO& io = ImGui::GetIO();
        io.MouseDown[0] = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_Once);

        float currentFrame = (float)glfwGetTime();
        float deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        float moveSpeed = cameraSpeed * deltaTime;


        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);


        if (glfwGetKey(window, GLFW_KEY_T) == GLFW_PRESS) {
            if (!tKeyPressed) {
                toonMode = !toonMode;
                tKeyPressed = true;
            }
        }

        if (glfwGetKey(window, GLFW_KEY_T) == GLFW_RELEASE) {
            tKeyPressed = false;
        }


        if (glfwGetKey(window, GLFW_KEY_G) == GLFW_PRESS) {
            if (!gKeyPressed) {
                lampSegments = (lampSegments == 32) ? 4 : 32;

                glDeleteVertexArrays(1, &lampVAO);
                glDeleteBuffers(1, &lampVBO);
                glDeleteBuffers(1, &lampEBO);

                createLampshade(
                    lampVAO, lampVBO, lampEBO,
                    0.12f, 0.50f, 0.45f, lampSegments
                );

                gKeyPressed = true;
            }
        }

        if (glfwGetKey(window, GLFW_KEY_G) == GLFW_RELEASE) {
            gKeyPressed = false;
        }



        glm::vec3 moveFront = glm::normalize(
            glm::vec3(cameraFront.x, 0.0f, cameraFront.z)
        );

        glm::vec3 moveRight = glm::normalize(
            glm::cross(moveFront, cameraUp)
        );


        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            cameraPos += moveSpeed * moveFront;

        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            cameraPos -= moveSpeed * moveFront;

        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            cameraPos -= moveSpeed * moveRight;

        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            cameraPos += moveSpeed * moveRight;

        cameraPos.x = glm::clamp(cameraPos.x, -7.2f, 7.2f);
        cameraPos.z = glm::clamp(cameraPos.z, -7.2f, 7.2f);
        cameraPos.y = 2.0f;

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (width == 0 || height == 0) {
            glfwPollEvents();
            continue;
        }

        glViewport(0, 0, width, height);
        glClearColor(0.55f, 0.75f, 0.85f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(shader);
        glUniform3fv(glGetUniformLocation(shader, "viewPos"), 1, glm::value_ptr(cameraPos));


        glUniform1i(
            glGetUniformLocation(shader, "toonMode"),
            toonMode ? 1 : 0
        );


        glUniform3f(
            glGetUniformLocation(shader, "lightPos"),
            0.0f, 4.5f, 0.0f
        );


        glm::mat4 view = glm::lookAt(
            cameraPos,
            cameraPos + cameraFront,
            cameraUp
        );

        glm::mat4 projection = glm::perspective(
            glm::radians(65.0f),
            (float)width / (float)height,
            0.1f, 100.0f
        );

        glUniformMatrix4fv(
            glGetUniformLocation(shader, "view"),
            1, GL_FALSE, glm::value_ptr(view)
        );

        glUniformMatrix4fv(
            glGetUniformLocation(shader, "projection"),
            1, GL_FALSE, glm::value_ptr(projection)
        );


        drawCube(VAO, shader,
            glm::vec3(0.0f, -0.05f, 0.0f),
            glm::vec3(16.0f, 0.1f, 16.0f),
            glm::vec3(0.93f, 0.87f, 0.77f), 2, 0.03f);

        drawCube(VAO, shader,
            glm::vec3(0.0f, 6.0f, 0.0f),
            glm::vec3(16.0f, 0.1f, 16.0f),
            glm::vec3(0.78f, 0.75f, 0.69f));

        drawCube(VAO, shader,
            glm::vec3(0.0f, 3.0f, -8.0f),
            glm::vec3(16.0f, 6.0f, 0.1f),
            glm::vec3(0.83f, 0.76f, 0.66f));

        drawCube(VAO, shader,
            glm::vec3(-8.0f, 3.0f, 0.0f),
            glm::vec3(0.1f, 6.0f, 16.0f),
            glm::vec3(0.72f, 0.76f, 0.68f));

        drawCube(VAO, shader,
            glm::vec3(8.0f, 3.0f, 0.0f),
            glm::vec3(0.1f, 6.0f, 16.0f),
            glm::vec3(0.72f, 0.76f, 0.68f));

        drawCube(VAO, shader,
            glm::vec3(0.0f, 3.0f, 8.0f),
            glm::vec3(16.0f, 6.0f, 0.1f),
            glm::vec3(0.83f, 0.76f, 0.66f));

        // Deliberate zoned layout: left lounge, right bistro, back service area.
        // An unobstructed centre aisle guides visitors toward the exhibition.
        // LEFT DINING GROUP: two chairs in front of and behind the table (Z axis).
        // Both chair centres share the table's X coordinate and face inward.
        const float leftDiningX = -6.25f; // Place the rectangular table beside the green LEFT wall (x=-8); table edge x=-7.65
        const float leftDiningZ = 3.35f; // Move the complete dining group away from the nearby bistro table (along room depth)
        const float chairFrontBackSpacing = 1.45f;
        drawTableStyle(VAO, shader, leftDiningX, leftDiningZ, 1);
        // Far side (-Z): backrest outside, toward the back of the room.
        drawChair(VAO, shader, leftDiningX, leftDiningZ - chairFrontBackSpacing, true);
        // Near side (+Z): backrest outside, toward the camera/entrance.
        drawChair(VAO, shader, leftDiningX, leftDiningZ + chairFrontBackSpacing, false);
        // Plant on the RIGHT side of the rectangular tabletop in the camera view.
        // This is an X-axis offset, not a front/back (Z-axis) shift.
        drawPlant(VAO, shader, leftDiningX + 0.95f, leftDiningZ);

        // Right: separate the seating areas along the Z axis.
        drawTableStyle(VAO, shader, 4.65f, 3.6f, 2);
        drawChair(VAO, shader, 4.65f + chairOffsetX, 5.05f);
        drawChair(VAO, shader, 4.65f, 2.15f, true);

        drawTableStyle(VAO, shader, 5.00f, -2.25f, 0);
        drawChair(VAO, shader, 5.00f, -0.75f);
        drawChair(VAO, shader, 5.00f, -3.75f, true);
        drawPlant(VAO, shader, 5.00f, -2.25f);

        // Bench backs toward the back wall (-Z), facing its bistro table.
        drawBench(VAO, shader, -5.55f, -3.65f, 3.65f);
        drawTableStyle(VAO, shader, -5.55f, -1.80f, 2);
        drawChair(VAO, shader, -5.55f, -0.05f); // align seat centre with the bistro table centre (same X)

        drawCounter(VAO, shader);
        drawCoffeeMachine(VAO, shader);
        drawMenu(VAO, shader);
        drawCafeExhibition(VAO, shader);
        // Two distinct exhibition pedestals are separated from the seating area.
        drawFeatureDisplay(VAO, shader, -4.15f, -5.45f);
        drawFeatureDisplay(VAO, shader, 5.55f, -5.10f);

        // Four lamps with intentionally different shades, heights and sizes.
        drawPendantLamp(VAO, lampVAO, shader, -6.05f, 2.9f, lampSegments, 1.22f, 0.42f, 0);
        drawPendantLamp(VAO, lampVAO, shader, 4.65f, 3.6f, lampSegments, 0.82f, 0.16f, 1);
        drawPendantLamp(VAO, lampVAO, shader, -5.55f, -1.80f, lampSegments, 0.90f, 0.55f, 1);
        drawPendantLamp(VAO, lampVAO, shader, 5.00f, -2.25f, lampSegments, 1.10f, 0.28f, 0);


        glUniform3f(
            glGetUniformLocation(shader, "objectColor"),
            0.95f, 0.88f, 0.72f
        );

        glUniform1i(glGetUniformLocation(shader, "useTexture"), 0);
        glUniform1f(glGetUniformLocation(shader, "specularStrength"), 0.22f);
        glBindVertexArray(cupVAO);

        glm::mat4 cupModel = glm::mat4(1.0f);
        cupModel = glm::translate(
            cupModel,

            glm::vec3(1.25f, 1.43f, -6.65f)
        );

        glUniformMatrix4fv(
            glGetUniformLocation(shader, "model"),
            1, GL_FALSE, glm::value_ptr(cupModel)
        );


        glDrawElements(
            GL_TRIANGLES,
            cupSegments * 21,
            GL_UNSIGNED_INT,
            0
        );

        glBindVertexArray(0);

        drawCupHandle(VAO, shader);

        if (isUIMode) {
        ImGui::Begin("Virtual Cafe UI");
        ImGui::Text("UI Integration Success!");
        ImGui::Separator();

        static int selectedObj = 0;
        const char* objs[] = { "None", "Coffee Machine" };
        ImGui::Combo("Select Object", &selectedObj, objs, IM_ARRAYSIZE(objs));

        if (selectedObj == 1) {
            ImGui::TextColored(ImVec4(1, 1, 0, 1), "Coffee Machine Selected!");
            if (ImGui::Button("Toggle Machine Color")) {
                if (coffeeMachineColor.r == 1.0f) {
                    coffeeMachineColor = glm::vec3(0.72f, 0.74f, 0.76f); // 原色
                }
                else {
                    coffeeMachineColor = glm::vec3(1.0f, 0.0f, 0.0f);   // 红色
                }
            }
        }

       
     
        ImGui::Separator();
        ImGui::TextColored(ImVec4(0, 1, 1, 1), "Chair Interaction");
        ImGui::SliderFloat("Move Chair X", &chairOffsetX, -2.0f, 2.0f);

        ImGui::End();
        }
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
        glfwPollEvents();
    }


    glDeleteVertexArrays(1, &lampVAO);
    glDeleteBuffers(1, &lampVBO);
    glDeleteBuffers(1, &lampEBO);

    glDeleteVertexArrays(1, &cupVAO);
    glDeleteBuffers(1, &cupVBO);
    glDeleteBuffers(1, &cupEBO);

    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteBuffers(1, &EBO);
    glDeleteTextures(1, &gWoodTexture);
    glDeleteTextures(1, &gFloorTexture);
    glDeleteProgram(shader);

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
