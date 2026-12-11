#include <GL/glew.h>
#include <SFML/Graphics.hpp>
#include <SFML/OpenGL.hpp>
#include <SFML/Graphics/Texture.hpp>
#include <iostream>
#include <vector>
#include <optional>
#include <cmath>

// ---------------- Общие глобальные переменные ----------------

struct Vertex {
    GLfloat x, y, z; // Координаты
    GLfloat r, g, b; // Цвет
    GLfloat u, v;    // Текстурные координаты
};

// Программа для куба (с текстурами и поворотами)
GLuint Cube_program = 0;
// Программа для круга (только цвет вершин, без поворотов)
GLuint Circle_program = 0;

// Общие атрибуты (одинаковые имена в обоих шейдерах)
GLint Attrib_vertex = -1;
GLint Attrib_color = -1;
GLint Attrib_texcoord = -1;

// Uniform-локации для куба
GLint Cube_uniform_aspect = -1;
GLint Cube_uniform_texture1 = -1;
GLint Cube_uniform_texture2 = -1;
GLint Cube_uniform_colorFactor = -1;
GLint Cube_uniform_useTwoTex = -1;
GLint Cube_uniform_mixFactor = -1;
GLint Cube_uniform_scaleX = -1;
GLint Cube_uniform_scaleY = -1;

// Uniform-локации для круга
GLint Circle_uniform_aspect = -1;
GLint Circle_uniform_scaleX = -1;
GLint Circle_uniform_scaleY = -1;

GLuint Cube1_VBO = 0;
GLuint Cube2_VBO = 0;
GLuint Circle_VBO = 0;

GLuint textureID1 = 0;
GLuint textureID2 = 0;

float colorFactor = 1.0f; // Влияние цвета (для первого куба)
float mixFactor = 0.5f;   // Пропорция смешивания текстур (для второго куба)
int   currentMode = 2;    // Режимы работы: 1 = градиентный круг, 2 = старый куб, 3 = новый куб с двумя текстурами

// Масштабы (применяются и к кубу, и к кругу)
float scaleX = 1.0f;
float scaleY = 1.0f;

// ---------------- Шейдеры куба ----------------

const char* CubeVertexShaderSource = R"(
 #version 330 core
 in vec3 coord;
 in vec3 ourColor;
 in vec2 TexCoord;

 out vec3 vColor;
 out vec2 vTexCoord;

 uniform float aspect;
 uniform float scaleX;
 uniform float scaleY;

 void main() {
     // Поворот вокруг Y (30°)
     const float angleY = 0.5235988;
     float c = cos(angleY);
     float s = sin(angleY);
     vec3 p;
     p.x = coord.x * c + coord.z * s;
     p.y = coord.y;
     p.z = -coord.x * s + coord.z * c;

     // Поворот вокруг X (20°)
     const float angleX = 0.3490659;
     float c2 = cos(angleX);
     float s2 = sin(angleX);
     vec3 q;
     q.x = p.x;
     q.y = p.y * c2 - p.z * s2;
     q.z = p.y * s2 + p.z * c2;

     // Масштабирование по осям (uniform)
     q.x *= scaleX;
     q.y *= scaleY;

     // Ортографическая проекция
     float scale = 0.8;
     gl_Position = vec4(q.x * scale / aspect, q.y * scale, q.z * 0.5, 1.0);

     vColor = ourColor;
     vTexCoord = TexCoord;
 }
)";

const char* CubeFragShaderSource = R"(
 #version 330 core
 in vec3 vColor;
 in vec2 vTexCoord;
 out vec4 FragColor;

 uniform sampler2D ourTexture1;
 uniform sampler2D ourTexture2;
 uniform float colorFactor;
 uniform float mixFactor;
 uniform int useTwoTextures; // 0 - одна текстура, 1 - две смешанные

 void main() {
     vec4 tex1 = texture(ourTexture1, vTexCoord);
     vec4 tex2 = texture(ourTexture2, vTexCoord);

     // Смешиваем две текстуры с регулируемой пропорцией
     vec4 baseColor = mix(tex1, tex2, mixFactor);

     // Если режим одной текстуры, берём только первую
     if (useTwoTextures == 0) baseColor = tex1;

     vec4 tinted = baseColor * vec4(vColor, 1.0);

     // Плавное влияние цвета
     FragColor = mix(baseColor, tinted, colorFactor);
 }
)";

// ---------------- Шейдеры круга ----------------

const char* CircleVertexShaderSource = R"(
 #version 330 core
 in vec3 coord;
 in vec3 ourColor;
 in vec2 TexCoord;

 out vec3 vColor;
 out vec2 vTexCoord;

 uniform float aspect;
 uniform float scaleX;
 uniform float scaleY;

 void main() {
     // Без поворотов — плоский круг в плоскости экрана
     vec3 q = coord;

     // Масштабирование по осям (uniform)
     q.x *= scaleX;
     q.y *= scaleY;

     // Ортографическая проекция
     float scale = 0.8;
     gl_Position = vec4(q.x * scale / aspect, q.y * scale, q.z * 0.5, 1.0);

     vColor = ourColor;
     vTexCoord = TexCoord;
 }
)";

const char* CircleFragShaderSource = R"(
 #version 330 core
 in vec3 vColor;
 in vec2 vTexCoord;
 out vec4 FragColor;

 void main() {
     // Только цвет вершины: Hue по окружности, белый центр
     FragColor = vec4(vColor, 1.0);
 }
)";

// ---------------- Вспомогательные функции ----------------

void ShaderLog(unsigned int shader) {
    int infologLen = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &infologLen);
    if (infologLen > 1) {
        int charsWritten = 0;
        std::vector<char> infoLog(infologLen);
        glGetShaderInfoLog(shader, infologLen, &charsWritten, infoLog.data());
        std::cout << "InfoLog: " << infoLog.data() << std::endl;
    }
}

const char* getGLErrorString(GLenum error) {
    switch (error) {
    case GL_NO_ERROR:                      return "GL_NO_ERROR: Нет ошибок";
    case GL_INVALID_ENUM:                  return "GL_INVALID_ENUM: Недопустимое значение перечисления (enum)";
    case GL_INVALID_VALUE:                 return "GL_INVALID_VALUE: Числовое значение выходит за пределы допустимого диапазона";
    case GL_INVALID_OPERATION:             return "GL_INVALID_OPERATION: Операция недопустима в текущем состоянии";
    case GL_INVALID_FRAMEBUFFER_OPERATION: return "GL_INVALID_FRAMEBUFFER_OPERATION: Операция с фреймбуфером недопустима";
    case GL_OUT_OF_MEMORY:                 return "GL_OUT_OF_MEMORY: Недостаточно памяти для выполнения команды";
    default:                               return "Неизвестная ошибка OpenGL";
    }
}

void checkOpenGLerror() {
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        std::cerr << "[OpenGL Error] " << getGLErrorString(err)
            << " (Код: 0x" << std::hex << err << std::dec << ")" << std::endl;
    }
}

// Компиляция/линковка произвольной пары шейдеров
GLuint BuildProgram(const char* vsSrc, const char* fsSrc) {
    GLuint vShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vShader, 1, &vsSrc, NULL);
    glCompileShader(vShader);
    ShaderLog(vShader);

    GLuint fShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fShader, 1, &fsSrc, NULL);
    glCompileShader(fShader);
    ShaderLog(fShader);

    GLuint Program = glCreateProgram();
    glAttachShader(Program, vShader);
    glAttachShader(Program, fShader);
    glLinkProgram(Program);

    glDeleteShader(vShader);
    glDeleteShader(fShader);

    int link_ok = 0;
    glGetProgramiv(Program, GL_LINK_STATUS, &link_ok);
    if (!link_ok) {
        std::cout << "error attach shaders\n";
        glDeleteProgram(Program);
        return 0;
    }
    return Program;
}

void InitCubeShader() {
    Cube_program = BuildProgram(CubeVertexShaderSource, CubeFragShaderSource);
    if (Cube_program == 0) return;

    Attrib_vertex = glGetAttribLocation(Cube_program, "coord");
    Attrib_color = glGetAttribLocation(Cube_program, "ourColor");
    Attrib_texcoord = glGetAttribLocation(Cube_program, "TexCoord");

    Cube_uniform_aspect = glGetUniformLocation(Cube_program, "aspect");
    Cube_uniform_texture1 = glGetUniformLocation(Cube_program, "ourTexture1");
    Cube_uniform_texture2 = glGetUniformLocation(Cube_program, "ourTexture2");
    Cube_uniform_colorFactor = glGetUniformLocation(Cube_program, "colorFactor");
    Cube_uniform_useTwoTex = glGetUniformLocation(Cube_program, "useTwoTextures");
    Cube_uniform_mixFactor = glGetUniformLocation(Cube_program, "mixFactor");
    Cube_uniform_scaleX = glGetUniformLocation(Cube_program, "scaleX");
    Cube_uniform_scaleY = glGetUniformLocation(Cube_program, "scaleY");

    checkOpenGLerror();
}

void InitCircleShader() {
    Circle_program = BuildProgram(CircleVertexShaderSource, CircleFragShaderSource);
    if (Circle_program == 0) return;

    GLint circle_attrib_vertex = glGetAttribLocation(Circle_program, "coord");
    GLint circle_attrib_color = glGetAttribLocation(Circle_program, "ourColor");
    GLint circle_attrib_texcoord = glGetAttribLocation(Circle_program, "TexCoord");
    (void)circle_attrib_vertex; (void)circle_attrib_color; (void)circle_attrib_texcoord;

    Circle_uniform_aspect = glGetUniformLocation(Circle_program, "aspect");
    Circle_uniform_scaleX = glGetUniformLocation(Circle_program, "scaleX");
    Circle_uniform_scaleY = glGetUniformLocation(Circle_program, "scaleY");

    checkOpenGLerror();
}

void InitVBO(GLuint& VBO, const Vertex* data, GLsizei vertexCount) {
    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertexCount * sizeof(Vertex), data, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    checkOpenGLerror();
}

void InitTexture(const std::string& path, GLuint& texID) {
    sf::Texture texture;
    if (!texture.loadFromFile(path)) {
        std::cerr << "Failed to load texture: " << path << std::endl;
        return;
    }

    sf::Image image = texture.copyToImage();
    sf::Vector2u size = image.getSize();

    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, size.x, size.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.getPixelsPtr());
    glBindTexture(GL_TEXTURE_2D, 0);
    checkOpenGLerror();
}

// ---------------- Отрисовка ----------------

// Общая привязка VBO-атрибутов (локации — из конкретной программы)
static void BindVertexAttributes(GLint aVertex, GLint aColor, GLint aTexcoord, GLuint VBO) {
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glEnableVertexAttribArray(aVertex);
    glVertexAttribPointer(aVertex, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);

    glEnableVertexAttribArray(aColor);
    glVertexAttribPointer(aColor, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(3 * sizeof(GLfloat)));

    glEnableVertexAttribArray(aTexcoord);
    glVertexAttribPointer(aTexcoord, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(6 * sizeof(GLfloat)));
}

static void UnbindVertexAttributes(GLint aVertex, GLint aColor, GLint aTexcoord) {
    glDisableVertexAttribArray(aVertex);
    glDisableVertexAttribArray(aColor);
    glDisableVertexAttribArray(aTexcoord);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

// Отрисовка куба (использует Cube_program)
void DrawCube(GLuint VBO, GLsizei count, float aspect,
    int useTwoTex, float colorFact, float mixFact, float sX, float sY)
{
    if (Cube_program == 0 || VBO == 0) return;

    glUseProgram(Cube_program);

    glUniform1f(Cube_uniform_aspect, aspect);
    glUniform1f(Cube_uniform_colorFactor, colorFact);
    glUniform1f(Cube_uniform_mixFactor, mixFact);
    glUniform1i(Cube_uniform_useTwoTex, useTwoTex);
    glUniform1f(Cube_uniform_scaleX, sX);
    glUniform1f(Cube_uniform_scaleY, sY);

    // Текстура 1
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textureID1);
    glUniform1i(Cube_uniform_texture1, 0);

    // Текстура 2
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, textureID2);
    glUniform1i(Cube_uniform_texture2, 1);

    // Атрибуты: локации получаем из Cube_program (те же, что в Attrib_*)
    GLint aVertex = glGetAttribLocation(Cube_program, "coord");
    GLint aColor = glGetAttribLocation(Cube_program, "ourColor");
    GLint aTexcoord = glGetAttribLocation(Cube_program, "TexCoord");

    BindVertexAttributes(aVertex, aColor, aTexcoord, VBO);
    glDrawArrays(GL_TRIANGLES, 0, count);
    UnbindVertexAttributes(aVertex, aColor, aTexcoord);

    glUseProgram(0);
    checkOpenGLerror();
}

// Отрисовка круга (использует Circle_program)
void DrawCircle(GLuint VBO, GLsizei count, float aspect, float sX, float sY)
{
    if (Circle_program == 0 || VBO == 0) return;

    glUseProgram(Circle_program);

    glUniform1f(Circle_uniform_aspect, aspect);
    glUniform1f(Circle_uniform_scaleX, sX);
    glUniform1f(Circle_uniform_scaleY, sY);

    GLint aVertex = glGetAttribLocation(Circle_program, "coord");
    GLint aColor = glGetAttribLocation(Circle_program, "ourColor");
    GLint aTexcoord = glGetAttribLocation(Circle_program, "TexCoord");

    BindVertexAttributes(aVertex, aColor, aTexcoord, VBO);
    glDrawArrays(GL_TRIANGLES, 0, count);
    UnbindVertexAttributes(aVertex, aColor, aTexcoord);

    glUseProgram(0);
    checkOpenGLerror();
}

// ---------------- Освобождение ----------------

void ReleaseVBO(GLuint& VBO) {
    if (VBO != 0) { glDeleteBuffers(1, &VBO); VBO = 0; }
}

void ReleaseProgram(GLuint& Program) {
    if (Program != 0) { glUseProgram(0); glDeleteProgram(Program); Program = 0; }
}

// ---------------- Данные куба ----------------

Vertex cube[] = {
    // Передняя грань (+Z)
    { -0.5f, -0.5f, +0.5f,  0.1f, 0.8f, 0.3f,  0.0f, 1.0f },
    { +0.5f, -0.5f, +0.5f,  0.6f, 0.1f, 0.7f,  1.0f, 1.0f },
    { +0.5f, +0.5f, +0.5f,  0.6f, 0.1f, 0.7f,  1.0f, 0.0f },
    { +0.5f, +0.5f, +0.5f,  0.6f, 0.1f, 0.7f,  1.0f, 0.0f },
    { -0.5f, +0.5f, +0.5f,  0.1f, 0.8f, 0.3f,  0.0f, 0.0f },
    { -0.5f, -0.5f, +0.5f,  0.1f, 0.8f, 0.3f,  0.0f, 1.0f },

    // Задняя грань (-Z)
    { +0.5f, -0.5f, -0.5f,  0.6f, 0.1f, 0.7f,  1.0f, 1.0f },
    { -0.5f, -0.5f, -0.5f,  0.1f, 0.8f, 0.3f,  0.0f, 1.0f },
    { -0.5f, +0.5f, -0.5f,  0.1f, 0.8f, 0.3f,  0.0f, 0.0f },
    { -0.5f, +0.5f, -0.5f,  0.1f, 0.8f, 0.3f,  0.0f, 0.0f },
    { +0.5f, +0.5f, -0.5f,  0.6f, 0.1f, 0.7f,  1.0f, 0.0f },
    { +0.5f, -0.5f, -0.5f,  0.6f, 0.1f, 0.7f,  1.0f, 1.0f },

    // Верхняя грань (+Y)
    { -0.5f, +0.5f, -0.5f,  0.2f, 0.2f, 0.8f,  0.0f, 1.0f },
    { +0.5f, +0.5f, -0.5f,  0.8f, 0.2f, 0.2f,  1.0f, 1.0f },
    { +0.5f, +0.5f, +0.5f,  0.8f, 0.2f, 0.2f,  1.0f, 0.0f },
    { +0.5f, +0.5f, +0.5f,  0.8f, 0.2f, 0.2f,  1.0f, 0.0f },
    { -0.5f, +0.5f, +0.5f,  0.2f, 0.2f, 0.8f,  0.0f, 0.0f },
    { -0.5f, +0.5f, -0.5f,  0.2f, 0.2f, 0.8f,  0.0f, 1.0f },

    // Нижняя грань (-Y)
    { -0.5f, -0.5f, -0.5f,  0.8f, 0.2f, 0.2f,  0.0f, 1.0f },
    { +0.5f, -0.5f, +0.5f,  0.2f, 0.2f, 0.8f,  1.0f, 0.0f },
    { -0.5f, -0.5f, +0.5f,  0.8f, 0.2f, 0.2f,  0.0f, 0.0f },
    { +0.5f, -0.5f, +0.5f,  0.2f, 0.2f, 0.8f,  1.0f, 0.0f },
    { -0.5f, -0.5f, -0.5f,  0.8f, 0.2f, 0.2f,  0.0f, 1.0f },
    { +0.5f, -0.5f, -0.5f,  0.2f, 0.2f, 0.8f,  1.0f, 1.0f },

    // Правая грань (+X)
    { +0.5f, -0.5f, -0.5f,  0.1f, 0.8f, 0.3f,  0.0f, 1.0f },
    { +0.5f, +0.5f, -0.5f,  0.6f, 0.1f, 0.7f,  0.0f, 0.0f },
    { +0.5f, +0.5f, +0.5f,  0.6f, 0.1f, 0.7f,  1.0f, 0.0f },
    { +0.5f, +0.5f, +0.5f,  0.6f, 0.1f, 0.7f,  1.0f, 0.0f },
    { +0.5f, -0.5f, +0.5f,  0.1f, 0.8f, 0.3f,  1.0f, 1.0f },
    { +0.5f, -0.5f, -0.5f,  0.1f, 0.8f, 0.3f,  0.0f, 1.0f },

    // Левая грань (-X)
    { -0.5f, -0.5f, -0.5f,  0.8f, 0.2f, 0.2f,  1.0f, 1.0f },
    { -0.5f, -0.5f, +0.5f,  0.8f, 0.2f, 0.2f,  0.0f, 1.0f },
    { -0.5f, +0.5f, +0.5f,  0.8f, 0.2f, 0.2f,  0.0f, 0.0f },
    { -0.5f, +0.5f, +0.5f,  0.8f, 0.2f, 0.2f,  0.0f, 0.0f },
    { -0.5f, +0.5f, -0.5f,  0.8f, 0.2f, 0.2f,  1.0f, 0.0f },
    { -0.5f, -0.5f, -0.5f,  0.8f, 0.2f, 0.2f,  1.0f, 1.0f }
};

const GLsizei vertexCount = sizeof(cube) / sizeof(cube[0]);

// ---------------- Генерация вершин градиентного круга ----------------
// Окружность проходит Hue из HSV (S=1, V=1), центр — белый.
// Каждый сегмент — треугольник (центр, точка_i, точка_{i+1}).
std::vector<Vertex> generateGradientCircle(int segments) {
    std::vector<Vertex> verts;
    constexpr float PI = 3.14159265358979323846f;

    for (int i = 0; i < segments; ++i) {
        float a1 = 2.0f * PI * (float)i / (float)segments;
        float a2 = 2.0f * PI * (float)(i + 1) / (float)segments;

        // HSV -> RGB для Hue (S=1, V=1)
        auto hueToRGB = [](float h) -> std::tuple<float, float, float> {
            float hh = h * 6.0f;
            int sector = (int)hh;
            float f = hh - sector;
            float q = 1.0f - f;
            float t = f;
            switch (sector % 6) {
            case 0: return { 1.0f, t, 0.0f };
            case 1: return { q, 1.0f, 0.0f };
            case 2: return { 0.0f, 1.0f, t };
            case 3: return { 0.0f, q, 1.0f };
            case 4: return { t, 0.0f, 1.0f };
            default: return { 1.0f, 0.0f, q };
            }
            };

        float h1 = (float)i / (float)segments;
        float h2 = (float)(i + 1) / (float)segments;
        auto [r1, g1, b1] = hueToRGB(h1);
        auto [r2, g2, b2] = hueToRGB(h2);

        float x1 = cosf(a1), y1 = sinf(a1);
        float x2 = cosf(a2), y2 = sinf(a2);

        // Центр — белый
        Vertex center = { 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.5f, 0.5f };
        // Точка на окружности — Hue
        Vertex v1 = { x1, y1, 0.0f, r1, g1, b1, (x1 + 1.0f) * 0.5f, (y1 + 1.0f) * 0.5f };
        Vertex v2 = { x2, y2, 0.0f, r2, g2, b2, (x2 + 1.0f) * 0.5f, (y2 + 1.0f) * 0.5f };

        verts.push_back(center);
        verts.push_back(v1);
        verts.push_back(v2);
    }
    return verts;
}

// ---------------- main ----------------

int main() {
    sf::ContextSettings settings;
    settings.depthBits = 24;

    sf::Window window(
        sf::VideoMode({ 600, 600 }),
        "My OpenGL window",
        sf::Style::Default,
        sf::State::Windowed,
        settings
    );

    window.setVerticalSyncEnabled(true);
    window.setActive(true);

    glewExperimental = GL_TRUE;
    GLenum glewErr = glewInit();
    if (glewErr != GLEW_OK) {
        std::cerr << "glewInit failed: " << glewGetErrorString(glewErr) << std::endl;
        return 1;
    }
    while (glGetError() != GL_NO_ERROR) {}

    glViewport(0, 0, 600, 600);

    // Загрузка текстур
    InitTexture("sfedu.png", textureID1);
    InitTexture("mmcs.jpg", textureID2);

    // Инициализация шейдеров
    InitCubeShader();
    InitCircleShader();

    // VBO
    InitVBO(Cube1_VBO, cube, vertexCount);
    InitVBO(Cube2_VBO, cube, vertexCount);

    // Градиентный круг (VBO)
    std::vector<Vertex> circleVerts = generateGradientCircle(96);
    GLsizei circleVertexCount = (GLsizei)circleVerts.size();
    InitVBO(Circle_VBO, circleVerts.data(), circleVertexCount);

    glEnable(GL_DEPTH_TEST);

    while (window.isOpen()) {
        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                window.close();
            }
            else if (const auto* resized = event->getIf<sf::Event::Resized>()) {
                glViewport(0, 0, resized->size.x, resized->size.y);
            }
            else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
                if (key->code == sf::Keyboard::Key::Num1) {
                    currentMode = 1; // градиентный круг
                }
                else if (key->code == sf::Keyboard::Key::Num2) {
                    currentMode = 2;
                }
                else if (key->code == sf::Keyboard::Key::Num3) {
                    currentMode = 3;
                }
                else if (key->code == sf::Keyboard::Key::Up) {
                    if (currentMode == 2) {
                        colorFactor += 0.1f;
                        if (colorFactor > 1.0f) colorFactor = 1.0f;
                    }
                    else if (currentMode == 3) {
                        mixFactor += 0.1f;
                        if (mixFactor > 1.0f) mixFactor = 1.0f;
                    }
                }
                else if (key->code == sf::Keyboard::Key::Down) {
                    if (currentMode == 2) {
                        colorFactor -= 0.1f;
                        if (colorFactor < 0.0f) colorFactor = 0.0f;
                    }
                    else if (currentMode == 3) {
                        mixFactor -= 0.1f;
                        if (mixFactor < 0.0f) mixFactor = 0.0f;
                    }
                }
                // Масштабирование по осям (каждую ось — своей кнопкой)
                else if (key->code == sf::Keyboard::Key::A) { // X меньше
                    scaleX -= 0.1f;
                    if (scaleX < 0.1f) scaleX = 0.1f;
                }
                else if (key->code == sf::Keyboard::Key::D) { // X больше
                    scaleX += 0.1f;
                    if (scaleX > 3.0f) scaleX = 3.0f;
                }
                else if (key->code == sf::Keyboard::Key::S) { // Y меньше
                    scaleY -= 0.1f;
                    if (scaleY < 0.1f) scaleY = 0.1f;
                }
                else if (key->code == sf::Keyboard::Key::W) { // Y больше
                    scaleY += 0.1f;
                    if (scaleY > 3.0f) scaleY = 3.0f;
                }
            }
        }

        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        auto sz = window.getSize();
        float aspect = float(sz.x) / float(sz.y);

        // В зависимости от режима выбирается нужный шейдер
        if (currentMode == 1) {
            // Градиентный круг: свой шейдер (без текстур и поворотов)
            DrawCircle(Circle_VBO, circleVertexCount, aspect, scaleX, scaleY);
        }
        else if (currentMode == 2) {
            // одна текстура + влияние цвета — шейдер куба
            DrawCube(Cube1_VBO, vertexCount, aspect, 0, colorFactor, mixFactor, scaleX, scaleY);
        }
        else {
            // две текстуры, без влияния цвета (colorFactor = 0.0) — шейдер куба
            DrawCube(Cube2_VBO, vertexCount, aspect, 1, 0.0f, mixFactor, scaleX, scaleY);
        }

        window.display();
    }

    ReleaseProgram(Cube_program);
    ReleaseProgram(Circle_program);
    ReleaseVBO(Cube1_VBO);
    ReleaseVBO(Cube2_VBO);
    ReleaseVBO(Circle_VBO);
    if (textureID1) glDeleteTextures(1, &textureID1);
    if (textureID2) glDeleteTextures(1, &textureID2);

    return 0;
}