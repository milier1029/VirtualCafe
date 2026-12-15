// Virtual Cafe - Seating clearance + distinctive G lamp shapes for CG midterm, 2026-11-03
// UV texture mapping, material-dependent specular shading, Blinn-Phong multi-light,
// procedural surface of revolution lamps, and keyboard/mouse camera navigation.
// Branch: material-texture. Keep the original main.cpp excluded from build.
// Final additions: shadow mapping (2-pass, 5x5 PCF) with an animated day/night key light,
// and a CPU-simulated coffee steam particle system drawn as blended point sprites.
// Keys: H shadows, N day/night, P steam (also toggles in the M-mode UI panel).

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>

#include <vector>
#include <cmath>
#include <algorithm>
#include "WallPhotos.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
glm::vec3 coffeeMachineColor = 
glm::vec3(0.72f, 0.74f, 0.76f);
float chairOffsetX = 0.0f;
bool isUIMode = false;

// ===== Advanced feature 1: shadow mapping with a day/night key light =====
// H toggles shadows, N toggles day/night (animated transition).
bool shadowsEnabled = true;
bool nightMode = false;
float dayNightBlend = 0.0f;                         // 0 = day, 1 = night
glm::vec3 gWindowSkyColor(0.78f, 0.88f, 0.94f);     // window glass, follows time of day
constexpr int shadowMapSize = 2048;

// ===== Advanced feature 2: coffee steam particle system =====
// P toggles steam. Particles rise from full cups as soft billboards.
bool steamEnabled = true;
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
uniform float emission;

// Shadow mapping (directional key light rendered into a depth texture).
uniform sampler2D shadowMap;
uniform mat4 lightSpaceMatrix;
uniform bool shadowsOn;
uniform vec3 keyLightDir;        // unit vector pointing TOWARD the key light
uniform vec3 keyLightColor;
uniform float keyLightStrength;
// Day/night lighting parameters.
uniform vec3 ambientTint;
uniform vec3 ceilingLightColor;
uniform vec3 windowLightColor;
uniform float ceilingLightScale;
uniform float windowLightScale;

// Returns 0 = fully lit, 1 = fully in shadow. 5x5 PCF gives soft edges.
float computeShadow(vec3 norm) {
    if (!shadowsOn) return 0.0;
    // Normal offset: sample slightly off the surface to avoid shadow acne.
    vec4 lightSpace = lightSpaceMatrix * vec4(FragPos + norm * 0.02, 1.0);
    vec3 p = lightSpace.xyz / lightSpace.w * 0.5 + 0.5;
    if (p.z > 1.0 || p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) return 0.0;
    float bias = max(0.0012 * (1.0 - dot(norm, keyLightDir)), 0.0003);
    vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));
    float shadow = 0.0;
    for (int x = -2; x <= 2; ++x) {
        for (int y = -2; y <= 2; ++y) {
            float closest = texture(shadowMap, p.xy + vec2(x, y) * texel).r;
            shadow += (p.z - bias > closest) ? 1.0 : 0.0;
        }
    }
    return shadow / 25.0;
}

void main() {
    vec3 baseColor = objectColor;
    if (useTexture) baseColor *= texture(surfaceTexture, TexCoord * texScale).rgb;
    vec3 norm = normalize(Normal);
    vec3 result = vec3(0.0);
    // Surfaces facing away from the key light are already unlit by it.
    float facing = dot(norm, keyLightDir);
    float shadow = facing > 0.0 ? computeShadow(norm) : 0.0;
    if (toonMode) {
        vec3 d = normalize(vec3(0.5, 1.0, 0.7));
        float n = max(dot(norm, d), 0.0);
        float band = n > 0.75 ? 1.0 : n > 0.45 ? 0.76 : n > 0.20 ? 0.55 : 0.36;
        // Hard-edged cartoon shadow.
        result = baseColor * band * (shadow > 0.5 ? 0.62 : 1.0);
    } else {
        // Blinn-Phong lighting: ceiling fill, left fill, and two window-side lights,
        // plus a directional key light (sun by day, ceiling key at night) with shadows.
        vec3 ambient = baseColor * ambientTint;
        vec3 viewDir = normalize(viewPos - FragPos);
        vec3 diffuseAcc = vec3(0.0);
        vec3 specAcc = vec3(0.0);
        vec3 lightPositions[4] = vec3[4](
            lightPos, vec3(-5.6, 5.0, 2.3), vec3(7.5, 3.9, -3.4), vec3(7.5, 3.9, 3.4));
        float lightStrengths[4] = float[4](0.46, 0.26, 0.95, 0.95);
        for (int i = 0; i < 4; ++i) {
            vec3 p = lightPositions[i];
            vec3 lightColor = i < 2 ? ceilingLightColor * ceilingLightScale
                                    : windowLightColor * windowLightScale;
            vec3 ray = p - FragPos;
            float dist = length(ray);
            vec3 lightDir = normalize(ray);
            float atten = 1.0 / (1.0 + 0.055 * dist + 0.018 * dist * dist);
            float ndotl = max(dot(norm, lightDir), 0.0);
            diffuseAcc += lightColor * ndotl * atten * lightStrengths[i];
            vec3 halfDir = normalize(lightDir + viewDir);
            float spec = pow(max(dot(norm, halfDir), 0.0), max(shininess, 2.0));
            specAcc += lightColor * specularStrength * spec * atten * lightStrengths[i];
        }
        // Directional key light, attenuated by the shadow map.
        float lit = 1.0 - shadow;
        vec3 key = keyLightColor * keyLightStrength;
        diffuseAcc += key * max(facing, 0.0) * lit;
        vec3 keyHalf = normalize(keyLightDir + viewDir);
        specAcc += key * specularStrength
            * pow(max(dot(norm, keyHalf), 0.0), max(shininess, 2.0)) * lit;
        result = ambient + diffuseAcc * baseColor + specAcc;
    }
    result = mix(result, baseColor, emission);
    // Retain material contrast; previous aggressive roll-off washed everything grey.
    result = clamp(result, 0.0, 1.0);
    FragColor = vec4(pow(result, vec3(1.12)), 1.0);
}
)";

// Texture 0 = untextured, 1 = procedural wood, 2 = procedural floor tile.
GLuint gWoodTexture = 0;
GLuint gFloorTexture = 0;
GLuint gWallPhotos[3] = {};

void createWallPhotos() {
    glGenTextures(3, gWallPhotos);
    for (int i = 0; i < 3; ++i) {
        glBindTexture(GL_TEXTURE_2D, gWallPhotos[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, photoWidth, photoHeight, 0,
            GL_RGB, GL_UNSIGNED_SHORT_5_6_5, wallPhotoPixels[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
}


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
                bool grout = x % 64 < 2 || y % 64 < 2;
                int grain = static_cast<int>((x * 19u ^ y * 31u ^ x * y * 7u) % 9) - 4;
                int variation = ((tileX * 11 + tileY * 7) % 5) * 3;
                r = grout ? 145 : 216 + variation + grain;
                g = grout ? 143 : 213 + variation + grain;
                b = grout ? 139 : 205 + variation + grain;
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

// Depth-only shader used for the shadow pass (rendered from the key light).
const char* depthVertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
uniform mat4 model;
uniform mat4 lightSpaceMatrix;
void main() {
    gl_Position = lightSpaceMatrix * model * vec4(aPos, 1.0);
}
)";

const char* depthFragmentShaderSource = R"(
#version 330 core
void main() { }
)";

// Steam particles: point sprites whose screen size follows perspective.
const char* steamVertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aSizeAlpha;   // x = world-space size, y = opacity
uniform mat4 view;
uniform mat4 projection;
uniform float pointScale;                   // pixels per world unit at distance 1
out float vAlpha;
void main() {
    vec4 viewPos = view * vec4(aPos, 1.0);
    gl_Position = projection * viewPos;
    gl_PointSize = clamp(aSizeAlpha.x * pointScale / max(-viewPos.z, 0.05), 1.0, 256.0);
    vAlpha = aSizeAlpha.y;
}
)";

const char* steamFragmentShaderSource = R"(
#version 330 core
in float vAlpha;
uniform vec3 steamColor;
out vec4 FragColor;
void main() {
    vec2 c = gl_PointCoord * 2.0 - 1.0;
    float r2 = dot(c, c);
    if (r2 > 1.0) discard;
    float soft = (1.0 - r2) * (1.0 - r2);     // smooth radial falloff
    FragColor = vec4(steamColor, vAlpha * soft);
}
)";

GLuint compileShaderProgram(const char* vertexSource, const char* fragmentSource) {
    auto compile = [](GLenum type, const char* source) {
        GLuint id = glCreateShader(type);
        glShaderSource(id, 1, &source, NULL);
        glCompileShader(id);
        GLint ok = 0;
        glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[1024];
            glGetShaderInfoLog(id, sizeof(log), NULL, log);
            std::cerr << "Shader compile error:\n" << log << std::endl;
        }
        return id;
    };
    GLuint vertex = compile(GL_VERTEX_SHADER, vertexSource);
    GLuint fragment = compile(GL_FRAGMENT_SHADER, fragmentSource);

    GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(program, sizeof(log), NULL, log);
        std::cerr << "Shader link error:\n" << log << std::endl;
    }

    glDeleteShader(vertex);
    glDeleteShader(fragment);

    return program;
}

GLuint createShaderProgram() {
    return compileShaderProgram(vertexShaderSource, fragmentShaderSource);
}

// ---------- Shadow map: depth texture attached to its own framebuffer ----------
struct ShadowMap {
    GLuint fbo = 0;
    GLuint depthTexture = 0;

    void create() {
        glGenTextures(1, &depthTexture);
        glBindTexture(GL_TEXTURE_2D, depthTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, shadowMapSize, shadowMapSize, 0,
            GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        // Outside the light frustum counts as "lit".
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
        const float border[] = {1.0f, 1.0f, 1.0f, 1.0f};
        glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);

        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTexture, 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cerr << "Shadow framebuffer is incomplete" << std::endl;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void release() const {
        glDeleteFramebuffers(1, &fbo);
        glDeleteTextures(1, &depthTexture);
    }
};

// Orthographic projection from the key light that covers the whole 16 x 6 x 16 room.
glm::mat4 computeLightSpaceMatrix(const glm::vec3& towardLight) {
    const glm::vec3 center(0.0f, 1.5f, 0.0f);
    const glm::mat4 lightView = glm::lookAt(center + towardLight * 20.0f, center,
        glm::vec3(0.0f, 0.0f, -1.0f));
    const glm::mat4 lightProjection = glm::ortho(-12.0f, 12.0f, -12.0f, 12.0f, 5.0f, 35.0f);
    return lightProjection * lightView;
}

// ---------- Steam particle system ----------
struct SteamParticle {
    glm::vec3 position;
    glm::vec3 velocity;
    float age;
    float life;
    float size;
    float seed;
};

struct SteamSystem {
    static constexpr int maxParticles = 700;
    std::vector<SteamParticle> particles;
    std::vector<float> gpuData;          // per particle: x, y, z, size, alpha
    GLuint vao = 0;
    GLuint vbo = 0;
    unsigned int rng = 0x9E3779B9u;

    float random01() {                   // small xorshift generator, no extra library
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return (rng & 0xFFFFFF) / float(0xFFFFFF);
    }

    void create() {
        particles.reserve(maxParticles);
        gpuData.reserve(maxParticles * 5);
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, maxParticles * 5 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float),
            reinterpret_cast<const void*>(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindVertexArray(0);
    }

    // Spawn particles over a disc (the coffee surface). `accumulator` keeps the
    // fractional count between frames so the emission rate is frame-rate independent.
    void emit(glm::vec3 center, float radius, float rate, float dt,
        float& accumulator, glm::vec3 drift) {
        accumulator += rate * dt;
        while (accumulator >= 1.0f) {
            accumulator -= 1.0f;
            if ((int)particles.size() >= maxParticles) continue;
            const float angle = 6.2831853f * random01();
            const float r = radius * std::sqrt(random01());
            SteamParticle p;
            p.position = center + glm::vec3(std::cos(angle) * r, 0.0f, std::sin(angle) * r);
            p.velocity = drift + glm::vec3((random01() - 0.5f) * 0.05f,
                0.22f + 0.14f * random01(), (random01() - 0.5f) * 0.05f);
            p.age = 0.0f;
            p.life = 1.7f + 1.1f * random01();
            p.size = 0.045f + 0.035f * random01();
            p.seed = 6.2831853f * random01();
            particles.push_back(p);
        }
    }

    void update(float dt, float time) {
        for (SteamParticle& p : particles) {
            p.age += dt;
            // Gentle buoyancy, drag and a sideways swirl.
            p.velocity.y += 0.05f * dt;
            p.velocity *= (1.0f - 0.35f * dt);
            const float swirl = 0.09f * std::min(1.0f, p.age);
            p.position += p.velocity * dt;
            p.position.x += std::sin(2.1f * time + p.seed + 3.0f * p.age) * swirl * dt;
            p.position.z += std::cos(1.7f * time + 1.3f * p.seed) * swirl * 0.6f * dt;
        }
        particles.erase(std::remove_if(particles.begin(), particles.end(),
            [](const SteamParticle& p) { return p.age >= p.life; }), particles.end());
    }

    void draw(GLuint program, const glm::mat4& view, const glm::mat4& projection,
        float viewportHeight, glm::vec3 color) {
        if (particles.empty()) return;
        // Back-to-front sorting so alpha blending composites correctly.
        std::sort(particles.begin(), particles.end(),
            [&view](const SteamParticle& a, const SteamParticle& b) {
                return (view * glm::vec4(a.position, 1.0f)).z < (view * glm::vec4(b.position, 1.0f)).z;
            });
        gpuData.clear();
        for (const SteamParticle& p : particles) {
            const float t = p.age / p.life;
            const float fadeIn = std::min(1.0f, t / 0.18f);
            const float fadeOut = std::pow(1.0f - t, 1.4f);
            const float size = p.size * (1.0f + 2.2f * t);     // puffs expand as they rise
            gpuData.insert(gpuData.end(), {p.position.x, p.position.y, p.position.z,
                size, 0.30f * fadeIn * fadeOut});
        }
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(program, "projection"), 1, GL_FALSE,
            glm::value_ptr(projection));
        glUniform1f(glGetUniformLocation(program, "pointScale"),
            0.5f * viewportHeight * projection[1][1]);
        glUniform3fv(glGetUniformLocation(program, "steamColor"), 1, glm::value_ptr(color));

        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, gpuData.size() * sizeof(float), gpuData.data());

        glEnable(GL_PROGRAM_POINT_SIZE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);               // test against the scene but do not write depth
        glBindVertexArray(vao);
        glDrawArrays(GL_POINTS, 0, (GLsizei)particles.size());
        glBindVertexArray(0);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    void release() const {
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
    }
};

void drawCube(GLuint VAO, GLuint shader,
    glm::vec3 position, glm::vec3 scale, glm::vec3 color,
    int textureType = 0, float specularStrength = 0.05f, float shininess = 16.0f,
    glm::vec2 repeat = glm::vec2(1.0f), float emission = 0.0f) {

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
    glUniform2f(glGetUniformLocation(shader, "texScale"), repeat.x, repeat.y);
    const GLint emissionLocation = glGetUniformLocation(shader, "emission");
    glUniform1f(emissionLocation, emission);
    glActiveTexture(GL_TEXTURE0);
    const GLuint textures[] = {0, gWoodTexture, gFloorTexture,
        gWallPhotos[0], gWallPhotos[1], gWallPhotos[2]};
    glBindTexture(GL_TEXTURE_2D, textures[textureType]);
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);
    glUniform1f(emissionLocation, 0.0f);
}


// Three different seating designs prevent repetitive furniture.
// style 0: compact square, 1: rectangular family table, 2: slim bistro table.
void drawTableStyle(GLuint VAO, GLuint shader, float x, float z, int style) {
    float width = style == 1 ? 2.8f : (style == 2 ? 1.2f : 1.9f);
    float depth = style == 1 ? 1.5f : (style == 2 ? 1.2f : 1.4f);
    float surfaceY = style == 2 ? 1.12f : 1.0f;
    glm::vec3 tone = style == 1 ? glm::vec3(0.74f, 0.60f, 0.48f) :
                     (style == 2 ? glm::vec3(0.86f, 0.73f, 0.54f) : glm::vec3(1.0f));
    drawCube(VAO, shader, {x, surfaceY + 0.01f, z},
        {width, 0.12f, depth}, tone, 1, 0.11f, 24.0f, {1.4f, 1.0f});
    drawCube(VAO, shader, {x, surfaceY - 0.065f, z},
        {width - 0.075f, 0.045f, depth - 0.075f}, {0.55f, 0.38f, 0.26f}, 1);
    for (float side : {-1.0f, 1.0f}) {
        drawCube(VAO, shader, {x, surfaceY + 0.025f, z + side * (depth * 0.5f + 0.003f)},
            {width - 0.025f, 0.016f, 0.012f}, {0.72f, 0.51f, 0.32f});
    }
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
                         {0.12f, 0.98f, 0.12f}, tone, 1, 0.05f);
                drawCube(VAO, shader, {x + dx, 0.045f, z + dz},
                    {0.135f, 0.09f, 0.135f}, {0.19f, 0.20f, 0.20f}, 0, 0.22f);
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
    const glm::vec3 oak(0.84f, 0.69f, 0.53f);
    const glm::vec3 upholstery(0.31f, 0.48f, 0.45f);
    const glm::vec3 seam(0.24f, 0.37f, 0.35f);
    const glm::vec3 feet(0.20f, 0.21f, 0.21f);
    drawCube(VAO, shader, {x, 0.54f, z}, {0.69f, 0.095f, 0.68f}, oak, 1);
    drawCube(VAO, shader, {x, 0.61f, z}, {0.64f, 0.075f, 0.63f}, upholstery);
    drawCube(VAO, shader, {x, 0.587f, z}, {0.65f, 0.016f, 0.64f}, seam);
    for (float dx : {-0.28f, 0.28f}) {
        for (float dz : {-0.27f, 0.27f}) {
            drawCube(VAO, shader, {x + dx, 0.27f, z + dz}, {0.085f, 0.54f, 0.085f}, oak, 1);
            drawCube(VAO, shader, {x + dx, 0.035f, z + dz}, {0.092f, 0.07f, 0.092f}, feet);
        }
        drawCube(VAO, shader, {x + dx, 0.30f, z}, {0.062f, 0.055f, 0.54f}, oak, 1);
        drawCube(VAO, shader, {x + dx, 0.91f, z + (reverse ? -0.29f : 0.29f)},
            {0.083f, 0.70f, 0.083f}, oak, 1);
    }
    for (float y : {0.92f, 1.16f}) {
        drawCube(VAO, shader, {x, y, z + (reverse ? -0.29f : 0.29f)},
            {0.56f, 0.16f, 0.061f}, oak, 1, 0.11f);
    }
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
    constexpr float z = -6.65f;
    const glm::vec3 charcoal(0.19f, 0.21f, 0.22f);
    const glm::vec3 cabinet(0.28f, 0.30f, 0.31f);
    const glm::vec3 steel(0.70f, 0.73f, 0.74f);
    drawCube(VAO, shader, {0.0f, 0.09f, z}, {3.82f, 0.18f, 1.10f}, charcoal);
    drawCube(VAO, shader, {0.0f, 0.73f, z}, {4.0f, 1.14f, 1.2f}, charcoal);
    drawCube(VAO, shader, {0.0f, 1.35f, z}, {4.3f, 0.15f, 1.4f},
        {1.0f, 0.98f, 0.92f}, 1, 0.16f, 28.0f, {2.0f, 1.0f});
    for (float x : {-1.31f, 0.0f, 1.31f}) {
        for (float y : {0.46f, 1.01f}) {
            drawCube(VAO, shader, {x, y, z + 0.615f}, {1.27f, 0.52f, 0.035f},
                cabinet, 0, 0.11f, 22.0f);
            drawCube(VAO, shader, {x, y + 0.15f, z + 0.655f}, {0.29f, 0.045f, 0.07f},
                steel, 0, 0.56f, 60.0f);
        }
    }
    for (float x : {-2.02f, 2.02f}) {
        drawCube(VAO, shader, {x, 0.75f, z}, {0.06f, 1.14f, 1.20f},
            {0.87f, 0.80f, 0.70f}, 1);
    }
}

void drawInteriorDetails(GLuint VAO, GLuint shader) {
    const glm::vec3 frame(0.22f, 0.24f, 0.25f);
    const glm::vec3 sky = gWindowSkyColor;   // changes with the day/night cycle
    const glm::vec3 lamp(0.99f, 0.95f, 0.85f);
    for (float z : {-5.45f, -2.60f, 0.25f, 3.10f, 5.95f}) {
        drawCube(VAO, shader, {7.88f, 3.69f, z}, {0.12f, 2.72f, 2.77f}, frame);
        drawCube(VAO, shader, {7.806f, 3.69f, z}, {0.025f, 2.48f, 2.53f},
            sky, 0, 0.0f, 16.0f, glm::vec2(1.0f), 0.94f);
        drawCube(VAO, shader, {7.766f, 3.08f, z}, {0.05f, 0.07f, 2.56f}, frame);
        drawCube(VAO, shader, {7.75f, 2.30f, z}, {0.38f, 0.10f, 2.77f},
            {0.86f, 0.80f, 0.69f}, 1);
    }

    for (int i = -3; i <= 3; ++i) {
        const float edge = 2.0f * i;
        drawCube(VAO, shader, {edge, 5.925f, 0.0f}, {0.035f, 0.04f, 16.0f}, frame);
        drawCube(VAO, shader, {0.0f, 5.925f, edge}, {16.0f, 0.04f, 0.035f}, frame);
    }
    for (float z : {-5.0f, -1.0f, 3.0f, 6.0f}) {
        for (float x : {-3.5f, 3.5f}) {
            drawCube(VAO, shader, {x, 5.875f, z}, {2.25f, 0.10f, 0.26f}, frame);
            drawCube(VAO, shader, {x, 5.817f, z}, {2.10f, 0.025f, 0.17f},
                lamp, 0, 0.0f, 16.0f, glm::vec2(1.0f), 1.0f);
        }
    }
}

// Reuse the hollow cup mesh for ceramic cups and the open ends of metal tubes.
void drawRoundPart(GLuint VAO, GLsizei indexCount, GLuint shader,
    glm::vec3 position, glm::vec3 scale, glm::vec3 color,
    float specular, float shininess, float tilt = 0.0f, float yaw = 0.0f) {
    glm::mat4 model = glm::translate(glm::mat4(1.0f), position);
    model = glm::rotate(model, yaw, glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, tilt, glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, scale);
    glUniformMatrix4fv(glGetUniformLocation(shader, "model"),
        1, GL_FALSE, glm::value_ptr(model));
    glUniform3fv(glGetUniformLocation(shader, "objectColor"), 1, glm::value_ptr(color));
    glUniform1i(glGetUniformLocation(shader, "useTexture"), 0);
    glUniform1f(glGetUniformLocation(shader, "specularStrength"), specular);
    glUniform1f(glGetUniformLocation(shader, "shininess"), shininess);
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
}

struct DetailMesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    GLsizei indexCount = 0;

    void upload(const std::vector<float>& vertices, const std::vector<unsigned int>& indices) {
        indexCount = static_cast<GLsizei>(indices.size());
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
            reinterpret_cast<const void*>(3 * sizeof(float)));
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glBindVertexArray(0);
    }

    void release() const {
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteBuffers(1, &ebo);
    }
};

void appendGridIndices(std::vector<unsigned int>& indices, unsigned int first,
    unsigned int columns, unsigned int rows) {
    for (unsigned int row = 0; row < rows; ++row) {
        for (unsigned int column = 0; column < columns; ++column) {
            const unsigned int a = first + row * (columns + 1) + column;
            const unsigned int b = a + columns + 1;
            indices.insert(indices.end(), {a, a + 1, b, a + 1, b + 1, b});
        }
    }
}

DetailMesh createRoundedHousing() {
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    const glm::vec3 half(1.0f, 0.50f, 0.5f);
    constexpr float radius = 0.13f;
    const glm::vec3 flat = half - glm::vec3(radius);
    constexpr int steps = 4;
    const auto coordinate = [](int i, float edge, float inset) {
        if (i <= steps) return glm::mix(-edge, -inset, float(i) / steps);
        return glm::mix(inset, edge, float(i - steps - 1) / steps);
    };
    for (int axis = 0; axis < 3; ++axis) {
        const int u = (axis + 1) % 3;
        const int v = (axis + 2) % 3;
        for (float side : {-1.0f, 1.0f}) {
            const auto first = static_cast<unsigned int>(vertices.size() / 6);
            for (int row = 0; row <= 2 * steps + 1; ++row) {
                for (int column = 0; column <= 2 * steps + 1; ++column) {
                    glm::vec3 onFace(0.0f);
                    onFace[axis] = side * half[axis];
                    onFace[u] = side * coordinate(column, half[u], flat[u]);
                    onFace[v] = coordinate(row, half[v], flat[v]);
                    const glm::vec3 core = glm::clamp(onFace, -flat, flat);
                    const glm::vec3 normal = glm::normalize(onFace - core);
                    const glm::vec3 pos = core + radius * normal;
                    vertices.insert(vertices.end(), {pos.x, pos.y, pos.z, normal.x, normal.y, normal.z});
                }
            }
            appendGridIndices(indices, first, 2 * steps + 1, 2 * steps + 1);
        }
    }
    DetailMesh mesh;
    mesh.upload(vertices, indices);
    return mesh;
}

DetailMesh createHandle() {
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    constexpr float turn = 6.2831853f;
    constexpr unsigned int ringSteps = 32;
    constexpr unsigned int tubeSteps = 12;
    for (unsigned int i = 0; i <= ringSteps; ++i) {
        const float a = turn * i / ringSteps;
        const float x = std::cos(a);
        const float y = std::sin(a);
        for (unsigned int j = 0; j <= tubeSteps; ++j) {
            const float b = turn * j / tubeSteps;
            const float radial = std::cos(b);
            vertices.insert(vertices.end(), {x * (0.074f + 0.018f * radial),
                y * (0.074f + 0.018f * radial), 0.018f * std::sin(b),
                x * radial, y * radial, std::sin(b)});
        }
    }
    appendGridIndices(indices, 0, tubeSteps, ringSteps);
    DetailMesh mesh;
    mesh.upload(vertices, indices);
    return mesh;
}

void drawCeramicCup(GLuint shader, GLuint cupVAO, GLsizei cupIndexCount,
    const DetailMesh& handle, glm::vec3 base, float size, glm::vec3 glaze, float coffeeFill) {
    drawRoundPart(cupVAO, cupIndexCount, shader, base, glm::vec3(size), glaze, 0.30f, 42.0f);
    if (coffeeFill > 0.0f) {
        const float level = glm::mix(0.041f, 0.177f, coffeeFill);
        const float radius = glm::mix(0.67f, 0.81f, coffeeFill);
        drawRoundPart(cupVAO, cupIndexCount, shader, base + size * glm::vec3(0.0f, level, 0.0f),
            size * glm::vec3(radius, 0.028f, radius), {0.34f, 0.174f, 0.080f}, 0.24f, 34.0f);
    }
    drawRoundPart(handle.vao, handle.indexCount, shader,
        base + size * glm::vec3(0.183f, 0.136f, 0.0f),
        size * glm::vec3(0.78f, 0.95f, 1.0f), glaze, 0.30f, 42.0f);
}

// Embedded geometry converted from ByteStorm's silver.glb.
#include "SilverMachineMesh.h"

constexpr int silverMaterialCount = 8;
constexpr float silverMachineScale = 3.1f;
const glm::vec3 silverMachineBase(0.0f, 1.425f, -6.65f);

struct CoffeeControls {
    static constexpr float fallTime = 0.13f;
    static constexpr float fillTime = 2.6f;
    bool redLight = false;
    bool pouring = false;
    float fill = 0.0f;
    float pourTime = 0.0f;

    void pressBrew() {
        redLight = !redLight;
        pouring = redLight && fill < 1.0f;
        pourTime = 0.0f;
    }

    void update(float dt) {
        if (!pouring) return;
        const float previousTime = pourTime;
        pourTime += dt;
        const float flowingTime = std::max(0.0f, pourTime - fallTime)
            - std::max(0.0f, previousTime - fallTime);
        fill = std::min(1.0f, fill + flowingTime / fillTime);
        if (fill >= 1.0f) pouring = false;
    }

    void emptyCup() {
        fill = 0.0f;
        pourTime = 0.0f;
        pouring = false;
    }
};

void drawCoffeeStream(GLuint vao, GLsizei count, GLuint shader, glm::vec3 cupBase,
    float cupSize, const CoffeeControls& controls) {
    const float top = silverMachineBase.y + silverMachineScale * 0.18f;
    const float surface = cupBase.y + cupSize * glm::mix(0.041f, 0.177f, controls.fill);
    const float progress = std::min(1.0f, controls.pourTime / CoffeeControls::fallTime);
    const float length = (top - surface) * progress * progress;
    constexpr int segments = 6;
    const float step = length / segments;
    if (step <= 0.0f) return;
    for (float offset : {-0.009f, 0.009f}) {
        for (int i = 0; i < segments; ++i) {
            const float wave = std::sin(27.0f * controls.pourTime - 1.45f * i + 12.0f * offset);
            const float radius = 0.088f + 0.011f * wave;
            const glm::vec3 brown = glm::mix(glm::vec3(0.29f, 0.125f, 0.048f),
                glm::vec3(0.60f, 0.30f, 0.111f), 0.5f + 0.5f * wave);
            drawRoundPart(vao, count, shader,
                {cupBase.x + silverMachineScale * offset, top - (i + 1) * step, cupBase.z},
                {radius, (step + 0.001f) / 0.25f, radius}, brown, 0.48f, 42.0f);
        }
    }
}

void clickCoffeeMachine(GLFWwindow* window, const glm::mat4& viewProjection,
    CoffeeControls& controls) {
    int width, height;
    glfwGetWindowSize(window, &width, &height);
    if (width <= 0 || height <= 0) return;
    double x, y;
    glfwGetCursorPos(window, &x, &y);
    const glm::vec2 cursor(2.0f * float(x) / width - 1.0f, 1.0f - 2.0f * float(y) / height);
    const glm::mat4 inverse = glm::inverse(viewProjection);
    const glm::vec4 nearClip = inverse * glm::vec4(cursor, -1.0f, 1.0f);
    const glm::vec4 farClip = inverse * glm::vec4(cursor, 1.0f, 1.0f);
    const glm::vec3 origin(nearClip / nearClip.w);
    const glm::vec3 direction = glm::vec3(farClip / farClip.w) - origin;
    // Both upper keys share the forward-facing panel of the imported mesh.
    const float panelZ = silverMachineBase.z + silverMachineScale * 0.1675f;
    if (origin.z <= panelZ || direction.z >= -0.0001f) return;
    const float t = (panelZ - origin.z) / direction.z;
    if (t > 1.0f) return;
    const glm::vec3 hit = (origin + t * direction - silverMachineBase) / silverMachineScale;
    if (hit.y < 0.397f || hit.y > 0.421f) return;
    if (hit.x >= -0.111f && hit.x <= -0.079f) controls.pressBrew();
    if (hit.x >= 0.079f && hit.x <= 0.111f) controls.emptyCup();
}


void drawCoffeeMachine(GLuint cupVAO, GLsizei cupIndexCount, GLuint shader,
    const DetailMesh (&machine)[silverMaterialCount], const DetailMesh& handle,
    const CoffeeControls& controls) {
    constexpr float scale = silverMachineScale;
    const glm::vec3& base = silverMachineBase;
    const glm::vec3 light = controls.redLight
        ? glm::vec3(1.0f, 0.065f, 0.045f) : glm::vec3(0.29f, 0.94f, 0.57f);
    const glm::vec3 colors[silverMaterialCount] = {
        {0.12f, 0.12f, 0.12f}, coffeeMachineColor, {0.69f, 0.70f, 0.72f},
        {0.17f, 0.19f, 0.19f}, {0.88f, 0.90f, 0.91f}, light,
        {0.075f, 0.086f, 0.090f}, {0.055f, 0.20f, 0.14f},
    };
    const float shine[silverMaterialCount] = {0.12f, 0.57f, 0.57f, 0.19f, 0.75f, 0.18f, 0.40f, 0.23f};
    const float gloss[silverMaterialCount] = {28.0f, 46.0f, 42.0f, 33.0f, 76.0f, 26.0f, 59.0f, 42.0f};
    const GLint emissionLocation = glGetUniformLocation(shader, "emission");
    for (int i = 0; i < silverMaterialCount; ++i) {
        glUniform1f(emissionLocation, i == 5 ? 0.8f : (i == 7 ? 0.42f : 0.0f));
        drawRoundPart(machine[i].vao, machine[i].indexCount, shader,
            base, glm::vec3(scale), colors[i], shine[i], gloss[i]);
    }
    glUniform1f(emissionLocation, 0.0f);

    // Use the model's shared cup and spout coordinates.
    const glm::vec3 cupBase = base + scale * glm::vec3(0.0f, 0.069f, 0.075f);
    constexpr float cupSize = 0.90f;
    drawCeramicCup(shader, cupVAO, cupIndexCount, handle,
        cupBase, cupSize, {0.89f, 0.91f, 0.87f}, controls.fill);
    if (controls.pouring) drawCoffeeStream(cupVAO, cupIndexCount, shader, cupBase, cupSize, controls);
}

bool clickMenu(GLFWwindow* window, const glm::mat4& viewProjection) {
    int width, height, fbWidth, fbHeight;
    glfwGetWindowSize(window, &width, &height);
    glfwGetFramebufferSize(window, &fbWidth, &fbHeight);

    if (width <= 0 || height <= 0 || fbWidth <= 0 || fbHeight <= 0)
        return false;

    double x, y;
    glfwGetCursorPos(window, &x, &y);

    if (x < 0 || y < 0 || x >= width || y >= height)
        return false;

    const int px = int(x * fbWidth / width);
    const int py = fbHeight - 1 - int(y * fbHeight / height);

    const glm::vec2 cursor(
        2.0f * (px + 0.5f) / fbWidth - 1.0f,
        2.0f * (py + 0.5f) / fbHeight - 1.0f
    );

    const glm::mat4 inverse = glm::inverse(viewProjection);
    const glm::vec4 nearClip = inverse * glm::vec4(cursor, -1.0f, 1.0f);
    const glm::vec4 farClip = inverse * glm::vec4(cursor, 1.0f, 1.0f);

    const glm::vec3 origin(nearClip / nearClip.w);
    const glm::vec3 direction = glm::vec3(farClip / farClip.w) - origin;

    const float faceZ = -7.82f;

    if (origin.z <= faceZ || direction.z >= -0.0001f)
        return false;

    const float t = (faceZ - origin.z) / direction.z;

    if (t < 0.0f || t > 1.0f)
        return false;

    const glm::vec3 hit = origin + t * direction;

    if (std::abs(hit.x) > 1.5f ||
        std::abs(hit.y - 3.2f) > 0.75f)
        return false;

    float depth = 1.0f;
    glReadPixels(px, py, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &depth);

    if (depth >= 1.0f)
        return false;

    const glm::vec4 visible =
        inverse * glm::vec4(cursor, 2.0f * depth - 1.0f, 1.0f);

    const float visibleZ = visible.z / visible.w;

    return visibleZ >= faceZ - 0.025f &&
        visibleZ <= faceZ + 0.075f;
}

void drawMenuWindow(bool& open) {
    if (!open) return;

    ImGui::SetNextWindowPos(
        ImGui::GetMainViewport()->GetCenter(),
        ImGuiCond_Appearing,
        ImVec2(0.5f, 0.5f)
    );

    ImGui::SetNextWindowSize(
        ImVec2(440, 0),
        ImGuiCond_Appearing
    );

    if (ImGui::Begin("Coffee Menu", &open,
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_AlwaysAutoResize)) {

        ImGui::TextColored(
            ImVec4(0.96f, 0.78f, 0.52f, 1.0f),
            "VIRTUAL CAFE | COFFEE MENU"
        );

        ImGui::TextUnformatted("Explore our coffee selection.");
        ImGui::Separator();

        struct MenuItem {
            const char* name;
            const char* price;
            const char* description;
        };

        const MenuItem items[] = {
            {"Espresso", "3,000 KRW", "A rich and concentrated shot of coffee."},
            {"Americano", "3,500 KRW", "Espresso with hot water."},
            {"Cafe Latte", "4,500 KRW", "Espresso with steamed milk."},
            {"Cappuccino", "4,500 KRW", "Espresso, steamed milk and milk foam."},
            {"Vanilla Latte", "5,000 KRW", "A latte with sweet vanilla flavor."},
            {"Cafe Mocha", "5,000 KRW", "Espresso with milk and chocolate."}
        };

        for (const MenuItem& item : items) {
            ImGui::TextColored(
                ImVec4(0.96f, 0.86f, 0.69f, 1.0f),
                "%s", item.name
            );

            ImGui::SameLine(265.0f);
            ImGui::TextUnformatted(item.price);
            ImGui::TextDisabled("%s", item.description);
            ImGui::Separator();
        }

        if (ImGui::Button("Close Menu", ImVec2(-1.0f, 0.0f))) {
            open = false;
        }
    }

    ImGui::End();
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

    // A wood-clad display wall behind the bar.
    drawCube(VAO, shader, {0.0f, 3.17f, -7.925f}, {11.4f, 3.55f, 0.06f},
        {0.96f, 0.87f, 0.72f}, 1, 0.06f, 16.0f, {3.0f, 1.0f});

    // Back-wall shelves at either side of the existing menu board.
    for (float side : {-1.0f, 1.0f}) {
        const float x = side * 3.75f;
        for (float y : {2.35f, 3.20f}) {
            drawCube(VAO, shader, {x, y, -7.67f}, {2.4f, 0.10f, 0.52f},
                     glm::vec3(0.85f, 0.73f, 0.59f), 1, 0.07f);
            // Small containers and packages, displayed as individual products.
            for (float dx : {-0.83f, -0.42f, 0.0f, 0.42f, 0.83f}) {
                drawCube(VAO, shader, {x + dx, y + 0.24f, -7.68f},
                         {0.27f, 0.37f, 0.24f}, (dx == 0.0f ? glass : coffee),
                         0, dx == 0.0f ? 0.38f : 0.06f, 32.0f);
                drawCube(VAO, shader, {x + dx, y + 0.45f, -7.68f},
                         {0.31f, 0.06f, 0.28f}, brass, 0, 0.45f, 48.0f);
                const glm::vec3 label = dx < 0.0f ? cream : glm::vec3(0.32f, 0.53f, 0.48f);
                drawCube(VAO, shader, {x + dx, y + 0.26f, -7.553f},
                    {0.20f, 0.16f, 0.018f}, label);
                drawCube(VAO, shader, {x + dx, y + 0.26f, -7.541f},
                    {0.12f, 0.018f, 0.008f}, coffee);
            }
        }
    }

    // A narrow wooden skirting board gives the room a more finished edge.
    drawCube(VAO, shader, {0.0f, 0.15f, -7.90f}, {15.8f, 0.30f, 0.12f}, darkWood);
    drawCube(VAO, shader, {-7.90f, 0.15f, 0.0f}, {0.12f, 0.30f, 15.8f}, darkWood);
    drawCube(VAO, shader, {7.90f, 0.15f, 0.0f}, {0.12f, 0.30f, 15.8f}, darkWood);

    // Three landscape photographs with dark frames and warm white mats.
    for (int i = 0; i < 3; ++i) {
        const float z = -4.05f + 2.62f * i;
        drawCube(VAO, shader, {-7.86f, 3.04f, z}, {0.15f, 1.54f, 2.00f},
            {0.15f, 0.13f, 0.11f}, 0, 0.17f, 30.0f);
        drawCube(VAO, shader, {-7.778f, 3.04f, z}, {0.028f, 1.38f, 1.84f},
            cream, 0, 0.02f);
        drawCube(VAO, shader, {-7.754f, 3.04f, z}, {0.018f, 1.17f, 1.56f},
            glm::vec3(1.0f), 3 + i, 0.02f, 18.0f, glm::vec2(1.0f), 0.54f);
    }
}

void drawPlant(GLuint shader, GLuint cupVAO, GLsizei cupIndexCount,
    const DetailMesh& leaf, float x, float z) {
    const glm::vec3 ceramic(0.49f, 0.63f, 0.62f);
    const glm::vec3 soil(0.24f, 0.17f, 0.11f);
    const glm::vec3 stem(0.26f, 0.38f, 0.19f);
    constexpr float baseY = 1.07f;
    drawRoundPart(cupVAO, cupIndexCount, shader, {x, baseY, z},
        {1.10f, 0.17f, 1.10f}, {0.38f, 0.50f, 0.50f}, 0.23f, 35.0f);
    drawRoundPart(cupVAO, cupIndexCount, shader, {x, baseY + 0.04f, z},
        {1.08f, 1.08f, 1.08f}, ceramic, 0.31f, 46.0f);
    drawRoundPart(cupVAO, cupIndexCount, shader, {x, baseY + 0.268f, z},
        {0.90f, 0.08f, 0.90f}, soil, 0.01f, 12.0f);

    drawRoundPart(leaf.vao, leaf.indexCount, shader, {x, 1.52f, z},
        {0.20f, 0.024f, 0.024f}, stem, 0.04f, 18.0f, 1.57f);
    for (int i = 0; i < 7; ++i) {
        const float theta = 2.40f * i;
        const float y = 1.43f + 0.041f * i;
        const float length = 0.145f - 0.008f * i;
        const glm::vec3 green = i % 2 == 0
            ? glm::vec3(0.30f, 0.57f, 0.29f) : glm::vec3(0.44f, 0.65f, 0.33f);
        drawRoundPart(leaf.vao, leaf.indexCount, shader,
            {x + std::cos(theta) * length * 0.89f, y, z - std::sin(theta) * length * 0.89f},
            {length, 0.032f, 0.10f}, green, 0.14f, 29.0f, 0.47f, theta);
    }
}

void createCylinder(
    GLuint& VAO, GLuint& VBO, GLuint& EBO,
    float radius, float height, int segments) {

    std::vector<float> vertices;
    std::vector<unsigned int> indices;

    const float PI = 3.14159265359f;
    const float innerRadius = radius * 0.86f;
    const float footRadius = radius * 0.77f;
    const float innerFootRadius = radius * 0.66f;
    const float outerSlope = (radius - footRadius) / height;
    const float innerSlope = (innerRadius - innerFootRadius) / (height - 0.04f);

    auto addVertex = [&](float x, float y, float z,
        float nx, float ny, float nz) {
            vertices.insert(vertices.end(),
                { x, y, z, nx, ny, nz });
        };

    for (int i = 0; i <= segments; i++) {
        float angle = 2.0f * PI * i / segments;
        float x = cos(angle);
        float z = sin(angle);

        addVertex(footRadius * x, 0.0f, footRadius * z,
            x, -outerSlope, z);

        addVertex(radius * x, height, radius * z,
            x, -outerSlope, z);

        addVertex(innerRadius * x, height, innerRadius * z,
            -x, innerSlope, -z);

        addVertex(innerFootRadius * x, 0.04f, innerFootRadius * z,
            -x, innerSlope, -z);

        addVertex(radius * x, height, radius * z, 0.0f, 1.0f, 0.0f);
        addVertex(innerRadius * x, height, innerRadius * z, 0.0f, 1.0f, 0.0f);
    }

    for (int i = 0; i < segments; i++) {
        unsigned int k = 6 * i;

        indices.insert(indices.end(), {
            k, k + 1, k + 6,
            k + 1, k + 7, k + 6,

            k + 4, k + 5, k + 10,
            k + 5, k + 11, k + 10,

            k + 2, k + 3, k + 8,
            k + 3, k + 9, k + 8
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
            innerFootRadius * x, 0.04f, innerFootRadius * z,
            0.0f, 1.0f, 0.0f
        );
    }

    for (int i = 0; i < segments; i++) {
        indices.push_back(bottomCenter);
        indices.push_back(bottomCenter + i + 2);
        indices.push_back(bottomCenter + i + 1);
    }


    const auto baseCenter = static_cast<unsigned int>(vertices.size() / 6);
    addVertex(0.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f);
    for (int i = 0; i <= segments; ++i) {
        const float angle = 2.0f * PI * i / segments;
        addVertex(footRadius * std::cos(angle), 0.0f, footRadius * std::sin(angle),
            0.0f, -1.0f, 0.0f);
    }
    for (int i = 0; i < segments; ++i) {
        indices.insert(indices.end(), {baseCenter, baseCenter + i + 1, baseCenter + i + 2});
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

glm::vec3 cameraPos(0.0f, 2.0f, 6.0f);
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

    constexpr float sensitivity = 0.135f;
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
    createWallPhotos();
    glUseProgram(shader);
    glUniform1i(glGetUniformLocation(shader, "surfaceTexture"), 0);
    glUniform1i(glGetUniformLocation(shader, "useTexture"), 0);
    glUniform2f(glGetUniformLocation(shader, "texScale"), 1.0f, 1.0f);
    glUniform1f(glGetUniformLocation(shader, "specularStrength"), 0.05f);
    glUniform1f(glGetUniformLocation(shader, "shininess"), 16.0f);
    glUniform1i(glGetUniformLocation(shader, "shadowMap"), 1);   // texture unit 1

    GLuint depthShader = compileShaderProgram(depthVertexShaderSource, depthFragmentShaderSource);
    GLuint steamShader = compileShaderProgram(steamVertexShaderSource, steamFragmentShaderSource);
    ShadowMap shadowMap;
    shadowMap.create();
    SteamSystem steam;
    steam.create();
    float machineSteamAccumulator = 0.0f;
    float counterSteamAccumulator = 0.0f;
    bool hKeyPressed = false;
    bool nKeyPressed = false;
    bool pKeyPressed = false;


    GLuint cupVAO = 0;
    GLuint cupVBO = 0;
    GLuint cupEBO = 0;

    constexpr int cupSegments = 32;
    constexpr GLsizei cupIndexCount = cupSegments * 24;

    createCylinder(
        cupVAO, cupVBO, cupEBO,
        0.15f, 0.25f, cupSegments
    );


    const DetailMesh housing = createRoundedHousing();
    const DetailMesh cupHandle = createHandle();
    DetailMesh silverMachine[silverMaterialCount];
    uploadSilverMachine(silverMachine);

    GLuint lampVAO = 0;
    GLuint lampVBO = 0;
    GLuint lampEBO = 0;

    int lampSegments = 32;

    createLampshade(
        lampVAO, lampVBO, lampEBO,
        0.12f, 0.50f, 0.45f, lampSegments
    );


    float lastFrame = (float)glfwGetTime();

    CoffeeControls coffeeControls;
    bool menuOpen = false;
    while (!glfwWindowShouldClose(window)) {
        // Press M to switch between UI and camera control.
        static bool mKeyPressed = false;
        if (glfwGetKey(window, GLFW_KEY_M) == GLFW_PRESS) {
            if (!mKeyPressed) {
                isUIMode = !isUIMode; // Toggle UI mode.
                if (isUIMode) {
                    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL); // Show the cursor.
                }
                else {
                    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED); // Capture the cursor.
                }
                firstMouse = true; // Reset the mouse baseline to prevent a camera jump.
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
        coffeeControls.update(deltaTime);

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

        // H: shadows on/off, N: day/night, P: steam on/off (edge-triggered).
        auto toggleOnPress = [window](int key, bool& latch, bool& value) {
            if (glfwGetKey(window, key) == GLFW_PRESS) {
                if (!latch) value = !value;
                latch = true;
            } else {
                latch = false;
            }
        };
        toggleOnPress(GLFW_KEY_H, hKeyPressed, shadowsEnabled);
        toggleOnPress(GLFW_KEY_N, nKeyPressed, nightMode);
        toggleOnPress(GLFW_KEY_P, pKeyPressed, steamEnabled);

        // Smooth 1.5 s transition between day and night.
        const float dayNightTarget = nightMode ? 1.0f : 0.0f;
        const float dayNightStep = deltaTime / 1.5f;
        dayNightBlend += glm::clamp(dayNightTarget - dayNightBlend, -dayNightStep, dayNightStep);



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
        const bool ascend = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
        const bool descend = glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS
            || glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;
        constexpr float verticalSpeed = 1.4f;
        cameraPos.y = glm::clamp(cameraPos.y + verticalSpeed * deltaTime
            * (static_cast<int>(ascend) - static_cast<int>(descend)), 0.85f, 4.75f);

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (width == 0 || height == 0) {
            glfwPollEvents();
            continue;
        }

        // ---------- Day/night lighting parameters ----------
        const float t = dayNightBlend * dayNightBlend * (3.0f - 2.0f * dayNightBlend); // smoothstep
        const float dusk = 4.0f * t * (1.0f - t);          // peaks halfway through the transition
        // Day: sunlight through the right-hand windows. Night: warm key from the ceiling lamps.
        const glm::vec3 keyDir = glm::normalize(glm::mix(
            glm::vec3(0.62f, 1.0f, 0.30f), glm::vec3(0.12f, 1.0f, 0.08f), t));
        const glm::vec3 keyColor = glm::mix(glm::vec3(1.0f, 0.97f, 0.90f),
            glm::vec3(1.0f, 0.80f, 0.56f), t) + dusk * glm::vec3(0.10f, -0.05f, -0.12f);
        const float keyStrength = glm::mix(0.62f, 0.58f, t);
        const glm::vec3 ambientTint = glm::mix(glm::vec3(0.29f, 0.28f, 0.27f),
            glm::vec3(0.15f, 0.13f, 0.12f), t);
        const glm::vec3 ceilingColor = glm::mix(glm::vec3(1.0f, 0.96f, 0.89f),
            glm::vec3(1.0f, 0.80f, 0.58f), t);
        const glm::vec3 windowColor = glm::mix(glm::vec3(0.88f, 0.95f, 1.0f),
            glm::vec3(0.35f, 0.45f, 0.80f), t);
        gWindowSkyColor = glm::mix(glm::vec3(0.78f, 0.88f, 0.94f),
            glm::vec3(0.07f, 0.10f, 0.22f), t) + dusk * glm::vec3(0.45f, 0.12f, -0.10f);
        const glm::mat4 lightSpaceMatrix = computeLightSpaceMatrix(keyDir);

        // Everything that casts shadows. Room shell, ceiling details and lamps are
        // excluded: they would otherwise block the key light for the whole room.
        auto drawShadowCasters = [&](GLuint prog) {
        // Deliberate zoned layout: left lounge, right bistro, back service area.
        // An unobstructed centre aisle guides visitors toward the exhibition.
        // LEFT DINING GROUP: two chairs in front of and behind the table (Z axis).
        // Both chair centres share the table's X coordinate and face inward.
        const float leftDiningX = -6.25f; // Place the rectangular table beside the green LEFT wall (x=-8); table edge x=-7.65
        const float leftDiningZ = 3.35f; // Move the complete dining group away from the nearby bistro table (along room depth)
        const float chairFrontBackSpacing = 1.45f;
        drawTableStyle(VAO, prog, leftDiningX, leftDiningZ, 1);
        // Far side (-Z): backrest outside, toward the back of the room.
        drawChair(VAO, prog, leftDiningX, leftDiningZ - chairFrontBackSpacing, true);
        // Near side (+Z): backrest outside, toward the camera/entrance.
        drawChair(VAO, prog, leftDiningX, leftDiningZ + chairFrontBackSpacing, false);
        // Plant on the RIGHT side of the rectangular tabletop in the camera view.
        // This is an X-axis offset, not a front/back (Z-axis) shift.
        drawPlant(prog, cupVAO, cupIndexCount, housing, leftDiningX + 0.95f, leftDiningZ);

        // Right: separate the seating areas along the Z axis.
        drawTableStyle(VAO, prog, 4.65f, 3.6f, 2);
        drawChair(VAO, prog, 4.65f + chairOffsetX, 5.05f);
        drawChair(VAO, prog, 4.65f, 2.15f, true);

        drawTableStyle(VAO, prog, 5.00f, -2.25f, 0);
        drawChair(VAO, prog, 5.00f, -0.75f);
        drawChair(VAO, prog, 5.00f, -3.75f, true);
        drawPlant(prog, cupVAO, cupIndexCount, housing, 5.00f, -2.25f);

        // Bench backs toward the back wall (-Z), facing its bistro table.
        drawBench(VAO, prog, -5.55f, -3.65f, 3.65f);
        drawTableStyle(VAO, prog, -5.55f, -1.80f, 2);
        drawChair(VAO, prog, -5.55f, -0.05f); // align seat centre with the bistro table centre (same X)

        drawCounter(VAO, prog);
        drawCoffeeMachine(cupVAO, cupIndexCount, prog, silverMachine, cupHandle, coffeeControls);
        drawMenu(VAO, prog);
        drawCafeExhibition(VAO, prog);
        // Two distinct exhibition pedestals are separated from the seating area.
        drawFeatureDisplay(VAO, prog, -4.15f, -5.45f);
        drawFeatureDisplay(VAO, prog, 5.55f, -5.10f);

        drawRoundPart(cupVAO, cupIndexCount, prog, {1.38f, 1.425f, -6.65f},
            {1.81f, 0.19f, 1.81f}, {0.72f, 0.84f, 0.89f}, 0.30f, 42.0f);
        drawCeramicCup(prog, cupVAO, cupIndexCount, cupHandle,
            {1.38f, 1.465f, -6.65f}, 1.16f, {0.80f, 0.89f, 0.95f}, 1.0f);
        };

        // ---------- Pass 1: render depth from the key light into the shadow map ----------
        if (shadowsEnabled) {
            glBindFramebuffer(GL_FRAMEBUFFER, shadowMap.fbo);
            glViewport(0, 0, shadowMapSize, shadowMapSize);
            glClear(GL_DEPTH_BUFFER_BIT);
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(2.0f, 4.0f);
            glUseProgram(depthShader);
            glUniformMatrix4fv(glGetUniformLocation(depthShader, "lightSpaceMatrix"),
                1, GL_FALSE, glm::value_ptr(lightSpaceMatrix));
            drawShadowCasters(depthShader);
            glDisable(GL_POLYGON_OFFSET_FILL);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        // ---------- Pass 2: normal scene rendering with shadow lookup ----------
        glViewport(0, 0, width, height);
        glClearColor(gWindowSkyColor.r, gWindowSkyColor.g, gWindowSkyColor.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(shader);
        glUniform3fv(glGetUniformLocation(shader, "viewPos"), 1, glm::value_ptr(cameraPos));
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, shadowMap.depthTexture);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(glGetUniformLocation(shader, "shadowsOn"), shadowsEnabled ? 1 : 0);
        glUniformMatrix4fv(glGetUniformLocation(shader, "lightSpaceMatrix"),
            1, GL_FALSE, glm::value_ptr(lightSpaceMatrix));
        glUniform3fv(glGetUniformLocation(shader, "keyLightDir"), 1, glm::value_ptr(keyDir));
        glUniform3fv(glGetUniformLocation(shader, "keyLightColor"), 1, glm::value_ptr(keyColor));
        glUniform1f(glGetUniformLocation(shader, "keyLightStrength"), keyStrength);
        glUniform3fv(glGetUniformLocation(shader, "ambientTint"), 1, glm::value_ptr(ambientTint));
        glUniform3fv(glGetUniformLocation(shader, "ceilingLightColor"), 1, glm::value_ptr(ceilingColor));
        glUniform3fv(glGetUniformLocation(shader, "windowLightColor"), 1, glm::value_ptr(windowColor));
        glUniform1f(glGetUniformLocation(shader, "ceilingLightScale"), glm::mix(0.85f, 1.35f, t));
        glUniform1f(glGetUniformLocation(shader, "windowLightScale"), glm::mix(0.62f, 0.10f, t));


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
            glm::vec3(0.98f, 0.98f, 0.97f), 2, 0.07f, 20.0f, glm::vec2(5.0f));

        drawCube(VAO, shader,
            glm::vec3(0.0f, 6.0f, 0.0f),
            glm::vec3(16.0f, 0.1f, 16.0f),
            glm::vec3(0.19f, 0.21f, 0.23f));

        drawCube(VAO, shader,
            glm::vec3(0.0f, 3.0f, -8.0f),
            glm::vec3(16.0f, 6.0f, 0.1f),
            glm::vec3(0.83f, 0.76f, 0.66f));

        drawCube(VAO, shader,
            glm::vec3(-8.0f, 3.0f, 0.0f),
            glm::vec3(0.1f, 6.0f, 16.0f),
            glm::vec3(0.71f, 0.74f, 0.74f));

        drawCube(VAO, shader,
            glm::vec3(8.0f, 3.0f, 0.0f),
            glm::vec3(0.1f, 6.0f, 16.0f),
            glm::vec3(0.71f, 0.74f, 0.74f));

        drawCube(VAO, shader,
            glm::vec3(0.0f, 3.0f, 8.0f),
            glm::vec3(16.0f, 6.0f, 0.1f),
            glm::vec3(0.83f, 0.76f, 0.66f));

        drawShadowCasters(shader);
        drawInteriorDetails(VAO, shader);

        // Four lamps with intentionally different shades, heights and sizes.
        drawPendantLamp(VAO, lampVAO, shader, -6.05f, 2.9f, lampSegments, 1.22f, 0.42f, 0);
        drawPendantLamp(VAO, lampVAO, shader, 4.65f, 3.6f, lampSegments, 0.82f, 0.16f, 1);
        drawPendantLamp(VAO, lampVAO, shader, -5.55f, -1.80f, lampSegments, 0.90f, 0.55f, 1);
        drawPendantLamp(VAO, lampVAO, shader, 5.00f, -2.25f, lampSegments, 1.10f, 0.28f, 0);

        // ---------- Pass 3: steam particles (transparent, drawn last) ----------
        {
            // Machine cup: steam once it holds hot coffee; drifts forward out from under the spout.
            const glm::vec3 machineCupBase = silverMachineBase
                + silverMachineScale * glm::vec3(0.0f, 0.069f, 0.075f);
            const float machineSurfaceY = machineCupBase.y
                + 0.90f * glm::mix(0.041f, 0.177f, coffeeControls.fill);
            const float machineRate = (steamEnabled && coffeeControls.fill > 0.15f)
                ? 55.0f * coffeeControls.fill : 0.0f;
            steam.emit({machineCupBase.x, machineSurfaceY, machineCupBase.z}, 0.09f,
                machineRate, deltaTime, machineSteamAccumulator, {0.0f, 0.0f, 0.32f});
            // The full display cup on the counter steams continuously.
            steam.emit({1.38f, 1.465f + 1.16f * 0.177f, -6.65f}, 0.12f,
                steamEnabled ? 26.0f : 0.0f, deltaTime, counterSteamAccumulator, {0.0f, 0.0f, 0.04f});
            steam.update(deltaTime, currentFrame);
            const glm::vec3 steamColor = glm::mix(glm::vec3(0.97f, 0.97f, 0.96f),
                glm::vec3(0.95f, 0.86f, 0.74f), t);
            steam.draw(steamShader, view, projection, (float)height, steamColor);
        }

      if (isUIMode) {
        ImGui::Begin("Virtual Cafe UI");
        ImGui::TextUnformatted("Camera height: Space up / Ctrl down");
        ImGui::Separator();
        ImGui::TextUnformatted("Coffee Machine");
        ImGui::Text("Indicator: %s  |  Cup: %.0f%%",
            coffeeControls.redLight ? "Red" : "Green", coffeeControls.fill * 100.0f);
        if (ImGui::Button(coffeeControls.redLight ? "Return to green" : "Brew Coffee")) {
            coffeeControls.pressBrew();
        }
        ImGui::SameLine();
        if (ImGui::Button("Empty Cup")) coffeeControls.emptyCup();
        ImGui::TextUnformatted("Machine keys: upper left brews, upper right empties.");
        ImGui::Separator();

        static int selectedObj = 0;
        const char* objs[] = { "None", "Coffee Machine" };
        ImGui::Combo("Select Object", &selectedObj, objs, IM_ARRAYSIZE(objs));

        if (selectedObj == 1) {
            ImGui::TextColored(ImVec4(1, 1, 0, 1), "Coffee Machine Selected!");
            if (ImGui::Button("Toggle Machine Color")) {
                if (coffeeMachineColor.r == 1.0f) {
                    coffeeMachineColor = glm::vec3(0.72f, 0.74f, 0.76f); // Original finish.
                }
                else {
                    coffeeMachineColor = glm::vec3(1.0f, 0.0f, 0.0f);   // Red finish.
                }
            }
        }

       
     
        ImGui::Separator();
        ImGui::TextColored(ImVec4(0, 1, 1, 1), "Chair Interaction");
        ImGui::SliderFloat("Move Chair X", &chairOffsetX, -2.0f, 2.0f);

        ImGui::Separator();
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.4f, 1.0f), "Advanced Features");
        ImGui::Checkbox("Shadow mapping (H)", &shadowsEnabled);
        ImGui::Checkbox("Night mode (N)", &nightMode);
        ImGui::Checkbox("Coffee steam (P)", &steamEnabled);
        ImGui::Text("Steam particles: %d", (int)steam.particles.size());

        ImGui::End();
        if (!io.WantCaptureMouse && !ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow)
            && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (clickMenu(window, projection * view)) {
                menuOpen = true;
            }
            else {
                clickCoffeeMachine(window, projection * view, coffeeControls);
            }
        }
        drawMenuWindow(menuOpen);
      }
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
        glfwPollEvents();
    }


    glDeleteVertexArrays(1, &lampVAO);
    glDeleteBuffers(1, &lampVBO);
    glDeleteBuffers(1, &lampEBO);

    housing.release();
    cupHandle.release();
    for (const DetailMesh& mesh : silverMachine) mesh.release();
    glDeleteVertexArrays(1, &cupVAO);
    glDeleteBuffers(1, &cupVBO);
    glDeleteBuffers(1, &cupEBO);

    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteBuffers(1, &EBO);
    glDeleteTextures(1, &gWoodTexture);
    glDeleteTextures(1, &gFloorTexture);
    glDeleteTextures(3, gWallPhotos);
    glDeleteProgram(shader);
    glDeleteProgram(depthShader);
    glDeleteProgram(steamShader);
    shadowMap.release();
    steam.release();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
