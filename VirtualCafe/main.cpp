
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>

#include <vector>
#include <cmath>


const char* vertexShaderSource = R"(
#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

out vec3 Normal;
out vec3 FragPos;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main() {
    FragPos = vec3(model * vec4(aPos, 1.0));
    Normal = mat3(transpose(inverse(model))) * aNormal;

    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";

const char* fragmentShaderSource = R"(
#version 330 core

out vec4 FragColor;

in vec3 Normal;
in vec3 FragPos;

uniform vec3 objectColor;
uniform vec3 lightPos;
uniform bool toonMode;

void main() {
    vec3 norm = normalize(Normal);
    vec3 lightDir = normalize(lightPos - FragPos);

    float diff = max(dot(norm, lightDir), 0.0);

    vec3 result;

    if (toonMode) {


vec3 toonLightDir = normalize(vec3(0.5, 1.0, 0.7));
float toonDiff = max(dot(norm, toonLightDir), 0.0);

        float level;

        if (toonDiff > 0.75)
            level = 1.0;
        else if (toonDiff > 0.45)
            level = 0.75;
        else if (toonDiff > 0.2)
            level = 0.5;
        else
            level = 0.3;

        result = objectColor * level;
    }
    else {
        vec3 ambient = 0.45 * vec3(1.0, 0.95, 0.85);
        vec3 diffuse = diff * vec3(0.75, 0.72, 0.65);

        result = (ambient + diffuse) * objectColor;
    }

    FragColor = vec4(result, 1.0);
}
)";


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
    glm::vec3 position, glm::vec3 scale, glm::vec3 color) {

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

    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);
}


void drawTable(GLuint VAO, GLuint shader, float x, float z) {
    glm::vec3 wood(0.78f, 0.56f, 0.35f);

    drawCube(VAO, shader, { x, 1.0f, z },
        { 2.0f, 0.15f, 1.3f }, wood);

    for (float dx : {-0.8f, 0.8f}) {
        for (float dz : {-0.5f, 0.5f}) {
            drawCube(VAO, shader,
                { x + dx, 0.5f, z + dz },
                { 0.15f, 1.0f, 0.15f }, wood);
        }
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

void drawCounter(GLuint VAO, GLuint shader) {
    drawCube(VAO, shader,
        { 0.0f, 0.65f, -3.7f },
        { 4.0f, 1.3f, 1.2f },
        { 0.64f, 0.43f, 0.27f });

    drawCube(VAO, shader,
        { 0.0f, 1.35f, -3.7f },
        { 4.3f, 0.15f, 1.4f },
        { 0.86f, 0.65f, 0.43f });
}


void drawCoffeeMachine(GLuint VAO, GLuint shader) {
    glm::vec3 silver(0.72f, 0.74f, 0.76f);
    glm::vec3 black(0.10f, 0.10f, 0.11f);
    glm::vec3 dark(0.25f, 0.26f, 0.28f);
    glm::vec3 white(0.95f, 0.90f, 0.82f);

    float x = 0.0f;
    float z = -3.7f;

    // Main machine body
    drawCube(VAO, shader,
        { x, 1.85f, z - 0.12f },
        { 1.4f, 0.85f, 0.65f }, silver);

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
        { 0.0f, 3.2f, -4.88f },
        { 3.0f, 1.5f, 0.12f }, black);

    for (int i = 0; i < 4; i++) {
        drawCube(VAO, shader,
            { -0.5f, 3.65f - i * 0.28f, -4.79f },
            { 1.4f, 0.07f, 0.04f }, cream);
    }

    drawCube(VAO, shader,
        { 0.75f, 3.2f, -4.79f },
        { 0.35f, 0.8f, 0.04f },
        { 0.65f, 0.40f, 0.20f });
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
    float z = -3.7f;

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


void createLampshade(
    GLuint& VAO, GLuint& VBO, GLuint& EBO,
    float topRadius, float bottomRadius,
    float height, int segments) {

    std::vector<float> vertices;
    std::vector<unsigned int> indices;

    const float PI = 3.14159265359f;
    float slope = (bottomRadius - topRadius) / height;

    for (int i = 0; i <= segments; i++) {
        float angle = 2.0f * PI * i / segments;
        float x = cos(angle);
        float z = sin(angle);

        glm::vec3 normal =
            glm::normalize(glm::vec3(x, slope, z));

        vertices.insert(vertices.end(), {
            topRadius * x, height, topRadius * z,
            normal.x, normal.y, normal.z,

            bottomRadius * x, 0.0f, bottomRadius * z,
            normal.x, normal.y, normal.z
            });
    }

    for (int i = 0; i < segments; i++) {
        unsigned int k = 2 * i;

        indices.insert(indices.end(), {
            k, k + 1, k + 2,
            k + 1, k + 3, k + 2
            });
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

void drawPendantLamp(
    GLuint cubeVAO, GLuint lampVAO,
    GLuint shader, float x, float z,
    int lampSegments) {

    glm::vec3 cream(0.94f, 0.88f, 0.76f);
    glm::vec3 dark(0.35f, 0.28f, 0.22f);

    // Hanging cable
    drawCube(cubeVAO, shader,
        { x, 4.65f, z },
        { 0.035f, 0.70f, 0.035f }, dark);

    // Top connector
    drawCube(cubeVAO, shader,
        { x, 4.30f, z },
        { 0.18f, 0.12f, 0.18f }, dark);

    // Procedural lampshade
    glm::mat4 model(1.0f);
    model = glm::translate(
        model, glm::vec3(x, 3.80f, z));

    glUniformMatrix4fv(
        glGetUniformLocation(shader, "model"),
        1, GL_FALSE, glm::value_ptr(model));

    glUniform3fv(
        glGetUniformLocation(shader, "objectColor"),
        1, glm::value_ptr(cream));

    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    glBindVertexArray(lampVAO);
    glDrawElements(
        GL_TRIANGLES,
        lampSegments * 6,
        GL_UNSIGNED_INT, 0
    );
    glBindVertexArray(0);

}


glm::vec3 cameraPos(0.0f, 2.0f, 3.8f);
glm::vec3 cameraFront(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp(0.0f, 1.0f, 0.0f);

float cameraSpeed = 1.2f;

bool toonMode = false;
bool tKeyPressed = false;
bool gKeyPressed = false;

float yaw = -90.0f;
float pitch = 0.0f;
float lastX = 500.0f;
float lastY = 350.0f;
bool firstMouse = true;

void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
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

    glEnable(GL_DEPTH_TEST);


    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);



    float vertices[] = {
        // Back
        -0.5f,-0.5f,-0.5f,  0.0f, 0.0f,-1.0f,
         0.5f,-0.5f,-0.5f,  0.0f, 0.0f,-1.0f,
         0.5f, 0.5f,-0.5f,  0.0f, 0.0f,-1.0f,
        -0.5f, 0.5f,-0.5f,  0.0f, 0.0f,-1.0f,

        // Front
        -0.5f,-0.5f, 0.5f,  0.0f, 0.0f, 1.0f,
         0.5f,-0.5f, 0.5f,  0.0f, 0.0f, 1.0f,
         0.5f, 0.5f, 0.5f,  0.0f, 0.0f, 1.0f,
        -0.5f, 0.5f, 0.5f,  0.0f, 0.0f, 1.0f,

        // Left
        -0.5f,-0.5f,-0.5f, -1.0f, 0.0f, 0.0f,
        -0.5f,-0.5f, 0.5f, -1.0f, 0.0f, 0.0f,
        -0.5f, 0.5f, 0.5f, -1.0f, 0.0f, 0.0f,
        -0.5f, 0.5f,-0.5f, -1.0f, 0.0f, 0.0f,

        // Right
         0.5f,-0.5f,-0.5f,  1.0f, 0.0f, 0.0f,
         0.5f,-0.5f, 0.5f,  1.0f, 0.0f, 0.0f,
         0.5f, 0.5f, 0.5f,  1.0f, 0.0f, 0.0f,
         0.5f, 0.5f,-0.5f,  1.0f, 0.0f, 0.0f,

         // Top
         -0.5f, 0.5f,-0.5f,  0.0f, 1.0f, 0.0f,
          0.5f, 0.5f,-0.5f,  0.0f, 1.0f, 0.0f,
          0.5f, 0.5f, 0.5f,  0.0f, 1.0f, 0.0f,
         -0.5f, 0.5f, 0.5f,  0.0f, 1.0f, 0.0f,

         // Bottom
         -0.5f,-0.5f,-0.5f,  0.0f,-1.0f, 0.0f,
          0.5f,-0.5f,-0.5f,  0.0f,-1.0f, 0.0f,
          0.5f,-0.5f, 0.5f,  0.0f,-1.0f, 0.0f,
         -0.5f,-0.5f, 0.5f,  0.0f,-1.0f, 0.0f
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
        6 * sizeof(float), (void*)0
    );
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        1, 3, GL_FLOAT, GL_FALSE,
        6 * sizeof(float), (void*)(3 * sizeof(float))
    );
    glEnableVertexAttribArray(1);


    GLuint shader = createShaderProgram();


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
                lampSegments = (lampSegments == 32) ? 5 : 32;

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

        cameraPos.x = glm::clamp(cameraPos.x, -4.5f, 4.5f);
        cameraPos.z = glm::clamp(cameraPos.z, -4.5f, 4.5f);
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
            glm::vec3(10.0f, 0.1f, 10.0f),
            glm::vec3(0.85f, 0.78f, 0.67f));

        drawCube(VAO, shader,
            glm::vec3(0.0f, 5.0f, 0.0f),
            glm::vec3(10.0f, 0.1f, 10.0f),
            glm::vec3(0.95f, 0.92f, 0.85f));

        drawCube(VAO, shader,
            glm::vec3(0.0f, 2.5f, -5.0f),
            glm::vec3(10.0f, 5.0f, 0.1f),
            glm::vec3(0.90f, 0.82f, 0.70f));

        drawCube(VAO, shader,
            glm::vec3(-5.0f, 2.5f, 0.0f),
            glm::vec3(0.1f, 5.0f, 10.0f),
            glm::vec3(0.82f, 0.72f, 0.60f));

        drawCube(VAO, shader,
            glm::vec3(5.0f, 2.5f, 0.0f),
            glm::vec3(0.1f, 5.0f, 10.0f),
            glm::vec3(0.82f, 0.72f, 0.60f));

        drawCube(VAO, shader,
            glm::vec3(0.0f, 2.5f, 5.0f),
            glm::vec3(10.0f, 5.0f, 0.1f),
            glm::vec3(0.90f, 0.82f, 0.70f));

        drawTable(VAO, shader, -2.5f, 0.0f);
        drawChair(VAO, shader, -2.5f, 1.3f);
        drawChair(VAO, shader, -2.5f, -1.3f, true);

        drawTable(VAO, shader, 2.5f, 0.0f);
        drawChair(VAO, shader, 2.5f, 1.3f);
        drawChair(VAO, shader, 2.5f, -1.3f, true);


        drawCounter(VAO, shader);
        drawCoffeeMachine(VAO, shader);
        drawMenu(VAO, shader);



        drawPendantLamp(
            VAO, lampVAO, shader,
            -2.5f, 0.0f, lampSegments
        );

        drawPendantLamp(
            VAO, lampVAO, shader,
            2.5f, 0.0f, lampSegments
        );

        drawPlant(VAO, shader, -2.5f, 0.0f);
        drawPlant(VAO, shader, 2.5f, 0.0f);

        glUniform3f(
            glGetUniformLocation(shader, "objectColor"),
            0.95f, 0.88f, 0.72f
        );

        glBindVertexArray(cupVAO);

        glm::mat4 cupModel = glm::mat4(1.0f);
        cupModel = glm::translate(
            cupModel,

            glm::vec3(1.25f, 1.43f, -3.7f)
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
    glDeleteProgram(shader);

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
