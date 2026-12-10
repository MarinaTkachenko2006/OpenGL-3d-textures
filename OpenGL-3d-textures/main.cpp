#include <GL/glew.h>
#include <SFML/Graphics.hpp>
#include <SFML/OpenGL.hpp>
#include <SFML/Graphics/Texture.hpp>
#include <iostream>
#include <vector>
#include <optional>
#include <cmath>

// Глобальные переменные
GLuint Cube_program;

GLint Attrib_vertex = -1;
GLint Attrib_color = -1;
GLint Attrib_texcoord = -1;

GLint Uniform_aspect = -1;
GLint Uniform_texture1 = -1;
GLint Uniform_texture2 = -1;
GLint Uniform_colorFactor = -1;
GLint Uniform_useTwoTex = -1;
GLint Uniform_mixFactor = -1;

GLuint Cube1_VBO = 0;
GLuint Cube2_VBO = 0;

GLuint textureID1 = 0;
GLuint textureID2 = 0;

float colorFactor = 1.0f; // Влияние цвета (для первого куба)
float mixFactor = 0.5f; // Пропорция смешивания текстур (для второго куба)
int   currentMode = 2;    // Режимы работы: 2 = старый куб, 3 = новый куб с двумя текстурами, 1,4 - добавить

struct Vertex {
    GLfloat x, y, z;
    GLfloat r, g, b;
    GLfloat u, v;
};

// ---------------- Шейдеры ----------------

const char* VertexShaderSource = R"(
 #version 330 core
 in vec3 coord;
 in vec3 ourColor;
 in vec2 TexCoord;

 out vec3 vColor;
 out vec2 vTexCoord;

 uniform float aspect;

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

     // Ортографическая проекция
     float scale = 0.8;
     gl_Position = vec4(q.x * scale / aspect, q.y * scale, q.z * 0.5, 1.0);

     vColor = ourColor;
     vTexCoord = TexCoord;
 }
)";

const char* FragShaderSource = R"(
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
     if (useTwoTextures == 0) {
         baseColor = tex1;
     }

     vec4 tinted = baseColor * vec4(vColor, 1.0);

     // Плавное влияние цвета
     FragColor = mix(baseColor, tinted, colorFactor);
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

void InitShader(GLuint& Program) {
    GLuint vShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vShader, 1, &VertexShaderSource, NULL);
    glCompileShader(vShader);
    ShaderLog(vShader);

    GLuint fShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fShader, 1, &FragShaderSource, NULL);
    glCompileShader(fShader);
    ShaderLog(fShader);

    Program = glCreateProgram();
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
        Program = 0;
        return;
    }

    Attrib_vertex = glGetAttribLocation(Program, "coord");
    Attrib_color = glGetAttribLocation(Program, "ourColor");
    Attrib_texcoord = glGetAttribLocation(Program, "TexCoord");

    Uniform_aspect = glGetUniformLocation(Program, "aspect");
    Uniform_texture1 = glGetUniformLocation(Program, "ourTexture1");
    Uniform_texture2 = glGetUniformLocation(Program, "ourTexture2");
    Uniform_colorFactor = glGetUniformLocation(Program, "colorFactor");
    Uniform_useTwoTex = glGetUniformLocation(Program, "useTwoTextures");
    Uniform_mixFactor = glGetUniformLocation(Program, "mixFactor");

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

void Init(GLuint& Program, GLuint& VBO, const Vertex* data, GLsizei vertexCount) {
    InitShader(Program);
    InitVBO(VBO, data, vertexCount);
    glEnable(GL_DEPTH_TEST);
}

void Draw(GLuint Program, GLuint VBO, GLenum mode, GLsizei count, float aspect,
    int useTwoTex, float colorFact, float mixFact)
{
    if (Program == 0 || VBO == 0) return;

    glUseProgram(Program);
    glUniform1f(Uniform_aspect, aspect);
    glUniform1f(Uniform_colorFactor, colorFact);
    glUniform1f(Uniform_mixFactor, mixFact);
    glUniform1i(Uniform_useTwoTex, useTwoTex);

    // Текстура 1
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textureID1);
    glUniform1i(Uniform_texture1, 0);

    // Текстура 2
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, textureID2);
    glUniform1i(Uniform_texture2, 1);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glEnableVertexAttribArray(Attrib_vertex);
    glVertexAttribPointer(Attrib_vertex, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);

    glEnableVertexAttribArray(Attrib_color);
    glVertexAttribPointer(Attrib_color, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(3 * sizeof(GLfloat)));

    glEnableVertexAttribArray(Attrib_texcoord);
    glVertexAttribPointer(Attrib_texcoord, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(6 * sizeof(GLfloat)));

    glDrawArrays(mode, 0, count);

    glDisableVertexAttribArray(Attrib_vertex);
    glDisableVertexAttribArray(Attrib_color);
    glDisableVertexAttribArray(Attrib_texcoord);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUseProgram(0);

    checkOpenGLerror();
}

void ReleaseVBO(GLuint& VBO) {
    if (VBO != 0) { glDeleteBuffers(1, &VBO); VBO = 0; }
}

void ReleaseShader(GLuint& Program) {
    if (Program != 0) { glUseProgram(0); glDeleteProgram(Program); Program = 0; }
}

void Release(GLuint& Program, GLuint& VBO) {
    ReleaseShader(Program);
    ReleaseVBO(VBO);
}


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

    InitShader(Cube_program);
    InitVBO(Cube1_VBO, cube, vertexCount);
    InitVBO(Cube2_VBO, cube, vertexCount);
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
                if (key->code == sf::Keyboard::Key::Num2) {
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
                    else {
                        mixFactor += 0.1f;
                        if (mixFactor > 1.0f) mixFactor = 1.0f;
                    }
                }
                else if (key->code == sf::Keyboard::Key::Down) {
                    if (currentMode == 2) {
                        colorFactor -= 0.1f;
                        if (colorFactor < 0.0f) colorFactor = 0.0f;
                    }
                    else {
                        mixFactor -= 0.1f;
                        if (mixFactor < 0.0f) mixFactor = 0.0f;
                    }
                }
            }
        }

        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        auto sz = window.getSize();
        float aspect = float(sz.x) / float(sz.y);

        if (currentMode == 2) {
            // одна текстура + влияние цвета
            Draw(Cube_program, Cube1_VBO, GL_TRIANGLES, vertexCount, aspect,
                0, colorFactor, mixFactor);
        }
        else {
            // две текстуры, без влияния цвета (colorFactor = 0.0)
            Draw(Cube_program, Cube2_VBO, GL_TRIANGLES, vertexCount, aspect,
                1, 0.0f, mixFactor);
        }

        window.display();
    }

    Release(Cube_program, Cube1_VBO);
    ReleaseVBO(Cube2_VBO);
    if (textureID1) glDeleteTextures(1, &textureID1);
    if (textureID2) glDeleteTextures(1, &textureID2);

    return 0;
}