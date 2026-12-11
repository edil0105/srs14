// =====================================================================
//  КОМПЬЮТЕРЛІК ГРАФИКА — 14-апта, СӨЖ: «МАТЕРИАЛДАР СТЕНДІ»
//
//  Бір сахна — көрсеткіш стенд. 14-аптаның әр ұғымы көзбен көрінеді:
//      1-қатар (материал):  A B C D E — shininess 4 / 16 / 32 / 128 / 256
//      2-қатар (қашықтық):  1 2 3 4 5 — материал бірдей (C), z = −2 … −24
//      жарық көзі (ақ куб): 1-қатардың бойымен x = −4.5 … +4.5 жүреді
//
//  Негізі 13–14-апталар: нормальдар, normalMatrix, Блинн-Фонг, Material/Light
//  құрылымдары, жылтырлық картасы (1-бірлік), әлсіреу, прожектор.
//
//  Басқару:
//      W A S D, тінтуір        — камера (10-апта), Space / Ctrl — жоғары / төмен
//      B                       — Фонг ↔ Блинн-Фонг
//      M                       — жылтырлық картасын қосу / өшіру
//      N                       — әлсіреуді қосу / өшіру
//      P                       — нүктелік жарық ↔ прожектор
//      [ ]                     — бүкіл стендтің shininess-ін масштабтау (×0.5 … ×4)
//      G                       — жарық көзін тоқтату (тоқтағанда ← → көрсеткілермен)
//      R                       — бастапқы күй
//      Tab                     — тінтуір режимі (FPS ↔ сүйреу)
//      F12  Esc                — скриншот / шығу
//
//  Іске қосу:  ./build/bin/cg                — қалыпты режим
//              ./build/bin/cg --screenshots  — screenshots/ ішіндегі 7 сурет
//              ./build/bin/cg --measure      — әлсіреуді пиксельден өлшеу (README, 2-есеп)
//              ./build/bin/cg --video        — video/stand.avi (36 с, MJPEG)
// =====================================================================

#include <glad/gl.h>      // МІНДЕТТІ: glad әрқашан GLFW-дан БҰРЫН
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#ifndef ASSET_DIR
#define ASSET_DIR "assets"
#endif
#ifndef SCREENSHOT_DIR
#define SCREENSHOT_DIR "screenshots"
#endif
#ifndef VIDEO_DIR
#define VIDEO_DIR "video"
#endif

int gWidth = 800, gHeight = 600;

// =====================================================================
//  СТЕНД
// =====================================================================

// Кеңестегідей: материал пресеті — циклде ауыстырылады
struct MatPreset {
    float       shininess;
    glm::vec3   spec;
    const char* name;
};
const MatPreset row1[5] = {
    {   4.0f, glm::vec3(0.1f), "резеңке" },   // A
    {  16.0f, glm::vec3(0.3f), "ағаш"    },   // B — лакталған
    {  32.0f, glm::vec3(0.6f), "пластик" },   // C
    { 128.0f, glm::vec3(0.9f), "металл"  },   // D — жылтыратылған
    { 256.0f, glm::vec3(1.0f), "хром"    },   // E
};
const MatPreset& ROW2_MATERIAL = row1[2];     // 2-қатар: бәрі C кубының параметрлері

const float     ROW1_X[5] = { -4.0f, -2.0f, 0.0f, 2.0f, 4.0f };
const float     ROW1_Y    = 1.5f;             // 1-қатар жоғарыда, 2-қатар төменде
const float     ROW1_Z    = -2.0f;
const float     ROW2_Z[5] = { -2.0f, -6.0f, -10.0f, -16.0f, -24.0f };
const glm::vec3 SCENE_CENTER(0.0f, 0.5f, -6.0f);   // прожектор осы нүктеге қарайды

// Жарық көзі 1-қатардың биіктігінде (y = 1.5), алдыңғы жақтарынан 1.5 бірлік алда,
// x = −4.5 … +4.5 бойымен жүреді: қай кубтың алдынан өтсе, сол кубта дақ пайда болады.
// 2-қатар (y = 0) осы сызықтың астынан басталады; жарық ортада тұрғанда кубтардың
// центріне дейінгі қашықтық √(1.5² + z²) = 2.5, 6.18, 10.11, 16.07, 24.05.
const float LIGHT_Y = 1.5f;
const float LIGHT_RANGE = 4.5f;
const float LIGHT_SPEED = 0.35f;              // бір толық жүріс (бар-қайт) ≈ 18 с

glm::vec3 lightPathPos(float t) {
    return glm::vec3(LIGHT_RANGE * sin(t * LIGHT_SPEED), LIGHT_Y, 0.0f);
}

// Әлсіреу коэффициенттері (тапсырмадағы)
const float KC = 1.0f, KL = 0.09f, KQ = 0.032f;

// Еден — жалпақ созылған куб, үсті y = −0.8
const glm::vec3 FLOOR_POS (0.0f, -0.85f, -11.0f);
const glm::vec3 FLOOR_SIZE(16.0f, 0.1f, 34.0f);
const glm::vec2 FLOOR_UV  (8.0f, 17.0f);

// =====================================================================
//  КҮЙ: төрт ауыстырғыш + shininess масштабы
// =====================================================================
struct State {
    bool  blinn       = true;    // B
    bool  specMap     = true;    // M
    bool  attenuation = true;    // N
    bool  spotlight   = false;   // P
    float shinScale   = 1.0f;    // [ ]  ×0.5 … ×4
    bool  moving      = true;    // G
};
State     st;
glm::vec3 lightPos(0.0f);
float     lightTime = 0.0f;

// Тек --measure режимі үшін: бір ғана кубты сызу және specular-ды өшіру
int       gOnlyRow2     = -1;
bool      gNoSpec       = false;
bool      gSpecOnly     = false;      // ambient пен diffuse = 0, specular = 1
float     gShinOverride = 0.0f;
glm::vec3 gSpotDir(0.0f);             // нөл емес болса — прожектор бағыты осы

// =====================================================================
//  КАМЕРА (10-апта)
// =====================================================================
const glm::vec3 START_CAM_POS   (1.0f, 2.8f, 9.0f);
const glm::vec3 START_CAM_TARGET(0.0f, 0.8f, -5.0f);

glm::vec3 camPos   = START_CAM_POS;
glm::vec3 camFront(0.0f, 0.0f, -1.0f);
glm::vec3 camUp   (0.0f, 1.0f,  0.0f);
float yaw = -90.0f, pitch = 0.0f, fov = 45.0f;
float lastX = 400.0f, lastY = 300.0f;
bool  firstMouse = true;
// WSL-де (WSLg) курсорды ұстау дұрыс жұмыс істемейді — сүйреу режимінен бастаймыз
bool  dragMode = std::getenv("WSL_DISTRO_NAME") != nullptr;

void updateCameraFront() {
    glm::vec3 dir;
    dir.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    dir.y = sin(glm::radians(pitch));
    dir.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    camFront = glm::normalize(dir);
}

void aimCamera(const glm::vec3& pos, const glm::vec3& target) {
    camPos = pos;
    glm::vec3 d = glm::normalize(target - pos);
    pitch = glm::degrees(asin(d.y));
    yaw   = glm::degrees(atan2(d.z, d.x));
    updateCameraFront();
}

void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
    if (dragMode && glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) != GLFW_PRESS) {
        lastX = (float)xpos; lastY = (float)ypos; firstMouse = false;
        return;
    }
    if (firstMouse) { lastX = (float)xpos; lastY = (float)ypos; firstMouse = false; }
    float xoffset = (float)xpos - lastX;
    float yoffset = lastY - (float)ypos;
    lastX = (float)xpos; lastY = (float)ypos;
    yaw   += xoffset * 0.1f;
    pitch += yoffset * 0.1f;
    pitch = std::max(-89.0f, std::min(89.0f, pitch));
    updateCameraFront();
}

void scroll_callback(GLFWwindow*, double, double yoffset) {
    fov = std::max(1.0f, std::min(90.0f, fov - (float)yoffset));
}

void framebuffer_size_callback(GLFWwindow*, int width, int height) {
    if (width == 0 || height == 0) return;
    gWidth = width; gHeight = height;
    glViewport(0, 0, width, height);
}

void applyMouseMode(GLFWwindow* window) {
    glfwSetInputMode(window, GLFW_CURSOR, dragMode ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_DISABLED);
    firstMouse = true;
}

// =====================================================================
//  Скриншот және бейне
// =====================================================================
std::vector<unsigned char> readFramebuffer() {
    std::vector<unsigned char> px((size_t)gWidth * gHeight * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, gWidth, gHeight, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    return px;
}

void saveScreenshot(const std::string& path) {
    std::vector<unsigned char> px = readFramebuffer();
    stbi_flip_vertically_on_write(1);
    if (stbi_write_png(path.c_str(), gWidth, gHeight, 3, px.data(), gWidth * 3))
        std::cout << "Скриншот: " << path << "\n";
    else
        std::cerr << "Скриншот сақталмады: " << path << "\n";
}

// Кадрды JPEG-ке сығу (stb_image_write)
void jpgAppend(void* ctx, void* data, int size) {
    auto* v = (std::vector<unsigned char>*)ctx;
    v->insert(v->end(), (unsigned char*)data, (unsigned char*)data + size);
}

// Ең қарапайым MJPEG AVI: RIFF 'AVI ' → hdrl (avih, strl: strh + strf) → movi → idx1.
// Сыртқы кітапхана (ffmpeg) керек емес; VLC, Windows «Кино және ТВ» ашады.
void writeAvi(const std::string& path, int w, int h, int fps,
              const std::vector<std::vector<unsigned char>>& frames) {
    std::vector<unsigned char> b;
    auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; i++) b.push_back((v >> (8 * i)) & 0xFF); };
    auto u16 = [&](uint16_t v) { b.push_back(v & 0xFF); b.push_back(v >> 8); };
    auto cc  = [&](const char* s) { b.insert(b.end(), s, s + 4); };
    auto patch = [&](size_t at, uint32_t v) { for (int i = 0; i < 4; i++) b[at + i] = (v >> (8 * i)) & 0xFF; };

    uint32_t maxFrame = 0;
    for (auto& f : frames) maxFrame = std::max<uint32_t>(maxFrame, (uint32_t)f.size());
    uint32_t n = (uint32_t)frames.size();

    cc("RIFF"); size_t riffSize = b.size(); u32(0); cc("AVI ");
    cc("LIST"); size_t hdrlSize = b.size(); u32(0); cc("hdrl");
      cc("avih"); u32(56);
        u32(1000000 / fps); u32(maxFrame * fps); u32(0); u32(0x10);   // AVIF_HASINDEX
        u32(n); u32(0); u32(1); u32(maxFrame); u32(w); u32(h);
        u32(0); u32(0); u32(0); u32(0);
      cc("LIST"); size_t strlSize = b.size(); u32(0); cc("strl");
        cc("strh"); u32(56);
          cc("vids"); cc("MJPG"); u32(0); u16(0); u16(0); u32(0);
          u32(1); u32(fps); u32(0); u32(n); u32(maxFrame); u32(0xFFFFFFFF); u32(0);
          u16(0); u16(0); u16((uint16_t)w); u16((uint16_t)h);
        cc("strf"); u32(40);
          u32(40); u32(w); u32(h); u16(1); u16(24); cc("MJPG");
          u32(w * h * 3); u32(0); u32(0); u32(0); u32(0);
      patch(strlSize, (uint32_t)(b.size() - strlSize - 4));
    patch(hdrlSize, (uint32_t)(b.size() - hdrlSize - 4));

    cc("LIST"); size_t moviSize = b.size(); u32(0);
    size_t moviStart = b.size(); cc("movi");
    std::vector<uint32_t> offsets;
    for (auto& f : frames) {
        offsets.push_back((uint32_t)(b.size() - moviStart));
        cc("00dc"); u32((uint32_t)f.size());
        b.insert(b.end(), f.begin(), f.end());
        if (f.size() & 1) b.push_back(0);
    }
    patch(moviSize, (uint32_t)(b.size() - moviSize - 4));

    cc("idx1"); u32(n * 16);
    for (uint32_t i = 0; i < n; i++) {
        cc("00dc"); u32(0x10); u32(offsets[i]); u32((uint32_t)frames[i].size());
    }
    patch(riffSize, (uint32_t)(b.size() - 8));

    FILE* fp = std::fopen(path.c_str(), "wb");
    if (!fp) { std::cerr << "Бейне сақталмады: " << path << "\n"; return; }
    std::fwrite(b.data(), 1, b.size(), fp);
    std::fclose(fp);
    std::printf("Бейне: %s  (%u кадр, %d fps, %.1f МБ)\n", path.c_str(), n, fps, b.size() / 1048576.0);
}

// =====================================================================
//  Пернетақта
// =====================================================================
bool keyPressedOnce(GLFWwindow* window, int key) {
    static bool last[GLFW_KEY_LAST + 1] = {};
    bool now   = glfwGetKey(window, key) == GLFW_PRESS;
    bool fired = now && !last[key];
    last[key]  = now;
    return fired;
}

const char* onOff(bool b) { return b ? "ҚОСУЛЫ" : "ӨШІРУЛІ"; }

void processInput(GLFWwindow* window, float dt) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    float speed = 3.0f * dt;
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speed *= 3.0f;
    glm::vec3 right = glm::normalize(glm::cross(camFront, camUp));
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) camPos += speed * camFront;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) camPos -= speed * camFront;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) camPos -= speed * right;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) camPos += speed * right;
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)        camPos.y += speed;
    if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) camPos.y -= speed;

    // --- Төрт тексеру ауыстырғышы ---
    if (keyPressedOnce(window, GLFW_KEY_B)) {
        st.blinn = !st.blinn;
        std::cout << "B: " << (st.blinn ? "Блинн-Фонг" : "Фонг") << "\n";
    }
    if (keyPressedOnce(window, GLFW_KEY_M)) {
        st.specMap = !st.specMap;
        std::cout << "M: жылтырлық картасы " << onOff(st.specMap) << "\n";
    }
    if (keyPressedOnce(window, GLFW_KEY_N)) {
        st.attenuation = !st.attenuation;
        std::cout << "N: әлсіреу " << onOff(st.attenuation) << "\n";
    }
    if (keyPressedOnce(window, GLFW_KEY_P)) {
        st.spotlight = !st.spotlight;
        std::cout << "P: " << (st.spotlight ? "прожектор" : "нүктелік жарық") << "\n";
    }

    // --- [ ] — барлық кубтың shininess-і БІР коэффициентке көбейтіледі ---
    if (glfwGetKey(window, GLFW_KEY_RIGHT_BRACKET) == GLFW_PRESS)
        st.shinScale = std::min(4.0f, st.shinScale * (1.0f + 1.0f * dt));
    if (glfwGetKey(window, GLFW_KEY_LEFT_BRACKET) == GLFW_PRESS)
        st.shinScale = std::max(0.5f, st.shinScale / (1.0f + 1.0f * dt));

    // --- Жарық көзі ---
    if (keyPressedOnce(window, GLFW_KEY_G)) {
        st.moving = !st.moving;
        std::cout << "Жарық көзі " << (st.moving ? "жүріп тұр" : "тоқтады") << "\n";
    }
    if (!st.moving) {
        if (glfwGetKey(window, GLFW_KEY_LEFT)  == GLFW_PRESS) lightPos.x -= 2.0f * dt;
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) lightPos.x += 2.0f * dt;
    }

    if (keyPressedOnce(window, GLFW_KEY_R)) {
        st = State();
        lightTime = 0.0f;
        fov = 45.0f;
        aimCamera(START_CAM_POS, START_CAM_TARGET);
        std::cout << "Бастапқы күй\n";
    }
    if (keyPressedOnce(window, GLFW_KEY_TAB)) {
        dragMode = !dragMode;
        applyMouseMode(window);
        std::cout << "Тінтуір: " << (dragMode ? "сүйреу (ЛКМ басулы)" : "FPS") << "\n";
    }
    if (keyPressedOnce(window, GLFW_KEY_F12)) {
        static int shot = 1;
        saveScreenshot(std::string(SCREENSHOT_DIR) + "/shot-" + std::to_string(shot++) + ".png");
    }
}

// =====================================================================
//  ШЕЙДЕРЛЕР
// =====================================================================
const char* vertexSrc = R"glsl(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;
layout (location = 2) in vec3 aNormal;

out vec3 FragPos;
out vec3 Normal;
out vec2 vTexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat3 normalMatrix;
uniform vec2 uvScale;        // еденде текстура қайталанады (кубтарда 1, 1)

void main() {
    FragPos     = vec3(model * vec4(aPos, 1.0));
    Normal      = normalMatrix * aNormal;
    vTexCoord   = aTexCoord * uvScale;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)glsl";

// struct-тар uniform-нан ЖОҒАРЫ — GLSL жоғарыдан төмен оқиды
const char* fragmentSrc = R"glsl(
#version 330 core
in vec3 FragPos;
in vec3 Normal;
in vec2 vTexCoord;

out vec4 FragColor;

struct Material {
    vec3  ambient;
    vec3  diffuse;
    vec3  specular;
    float shininess;
};

// Нүктелік жарық пен прожектор бір құрылымды пайдаланады:
// прожекторға тек direction, cutOff, outerCutOff қосылады
struct Light {
    vec3  position;
    vec3  direction;
    float cutOff;
    float outerCutOff;

    vec3  ambient;
    vec3  diffuse;
    vec3  specular;

    float Kc, Kl, Kq;
};

uniform Material material;
uniform Light    light;
uniform vec3     viewPos;            // render циклінде әр кадр жаңарады

uniform sampler2D diffuseMap;        // 0-бірлік — container.png
uniform sampler2D specularMap;       // 1-бірлік — container_specular.png

uniform bool useBlinn;               // B
uniform bool useSpecMap;             // M
uniform bool useAttenuation;         // N
uniform bool spotlight;              // P

void main() {
    vec3 norm     = normalize(Normal);
    vec3 lightDir = normalize(light.position - FragPos);   // беттен жарыққа
    vec3 viewDir  = normalize(viewPos - FragPos);          // беттен камераға
    vec3 texColor = texture(diffuseMap, vTexCoord).rgb;

    // ambient
    vec3 ambient = light.ambient * material.ambient * texColor;

    // diffuse — Ламберт
    float diff   = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = light.diffuse * (diff * material.diffuse) * texColor;

    // specular — Блинн-Фонг немесе Фонг
    float spec;
    if (useBlinn) {
        vec3 halfway = normalize(lightDir + viewDir);       // ҚОСУ
        spec = pow(max(dot(norm, halfway), 0.0), material.shininess);
    } else {
        vec3 reflectDir = reflect(-lightDir, norm);
        spec = pow(max(dot(reflectDir, viewDir), 0.0), material.shininess);
    }
    if (diff <= 0.0) spec = 0.0;            // жарық беттің артында — дақ жоқ

    // M: карта if арқылы — өшірулі болса әр тексель толық жылтыр
    vec3 specMap  = useSpecMap ? texture(specularMap, vTexCoord).rgb : vec3(1.0);
    vec3 specular = light.specular * spec * material.specular * specMap;

    // P: прожектор — шеті clamp-пен жұмсақ. ambient-ке intensity ҚОЛДАНЫЛМАЙДЫ
    if (spotlight) {
        float theta     = dot(lightDir, normalize(-light.direction));
        float epsilon   = light.cutOff - light.outerCutOff;
        float intensity = clamp((theta - light.outerCutOff) / epsilon, 0.0, 1.0);
        diffuse  *= intensity;
        specular *= intensity;
    }

    // N: әлсіреу — ҮШ құраушыға да
    if (useAttenuation) {
        float d   = length(light.position - FragPos);
        float att = 1.0 / (light.Kc + light.Kl * d + light.Kq * d * d);
        ambient  *= att;
        diffuse  *= att;
        specular *= att;
    }

    FragColor = vec4(ambient + diffuse + specular, 1.0);
}
)glsl";

// Шам — бөлек, өте қарапайым шейдер: ол жарықтанбайды, әрқашан ақ
const char* lampVertexSrc = R"glsl(
#version 330 core
layout (location = 0) in vec3 aPos;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
void main() {
    gl_Position = projection * view * model * vec4(aPos, 1.0);
}
)glsl";

const char* lampFragmentSrc = R"glsl(
#version 330 core
out vec4 FragColor;
void main() { FragColor = vec4(1.0); }
)glsl";

GLuint compileShader(GLenum type, const char* src) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    GLint ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, 1024, nullptr, log);
        std::cerr << "Shader compile error:\n" << log << "\n";
    }
    return shader;
}

GLuint createShaderProgram(const char* vsSrc, const char* fsSrc) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc);
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    GLint ok;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(program, 1024, nullptr, log);
        std::cerr << "Program link error:\n" << log << "\n";
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

// 11-аптадағы loadTexture
unsigned int loadTexture(const char* path) {
    unsigned int id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    stbi_set_flip_vertically_on_load(true);
    int w, h, n;
    unsigned char* data = stbi_load(path, &w, &h, &n, 0);
    if (data) {
        GLenum fmt = (n == 4) ? GL_RGBA : (n == 1) ? GL_RED : GL_RGB;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        std::cout << path << "  " << w << "x" << h << "  арна: " << n << "\n";
    } else {
        std::cerr << "Сурет жүктелмеді: " << path << "\n";
    }
    stbi_image_free(data);
    return id;
}

// =====================================================================
//  ГЕОМЕТРИЯ — 13-аптадағы куб: поз + UV + нормаль (stride 8)
// =====================================================================
const float cubeVertices[] = {
    // алдыңғы (z = +0.5)
    -0.5f, -0.5f,  0.5f,  0.0f, 0.0f,   0.0f,  0.0f,  1.0f,
     0.5f, -0.5f,  0.5f,  1.0f, 0.0f,   0.0f,  0.0f,  1.0f,
     0.5f,  0.5f,  0.5f,  1.0f, 1.0f,   0.0f,  0.0f,  1.0f,
    -0.5f, -0.5f,  0.5f,  0.0f, 0.0f,   0.0f,  0.0f,  1.0f,
     0.5f,  0.5f,  0.5f,  1.0f, 1.0f,   0.0f,  0.0f,  1.0f,
    -0.5f,  0.5f,  0.5f,  0.0f, 1.0f,   0.0f,  0.0f,  1.0f,
    // артқы (z = -0.5)
     0.5f, -0.5f, -0.5f,  0.0f, 0.0f,   0.0f,  0.0f, -1.0f,
    -0.5f, -0.5f, -0.5f,  1.0f, 0.0f,   0.0f,  0.0f, -1.0f,
    -0.5f,  0.5f, -0.5f,  1.0f, 1.0f,   0.0f,  0.0f, -1.0f,
     0.5f, -0.5f, -0.5f,  0.0f, 0.0f,   0.0f,  0.0f, -1.0f,
    -0.5f,  0.5f, -0.5f,  1.0f, 1.0f,   0.0f,  0.0f, -1.0f,
     0.5f,  0.5f, -0.5f,  0.0f, 1.0f,   0.0f,  0.0f, -1.0f,
    // сол (x = -0.5)
    -0.5f, -0.5f, -0.5f,  0.0f, 0.0f,  -1.0f,  0.0f,  0.0f,
    -0.5f, -0.5f,  0.5f,  1.0f, 0.0f,  -1.0f,  0.0f,  0.0f,
    -0.5f,  0.5f,  0.5f,  1.0f, 1.0f,  -1.0f,  0.0f,  0.0f,
    -0.5f, -0.5f, -0.5f,  0.0f, 0.0f,  -1.0f,  0.0f,  0.0f,
    -0.5f,  0.5f,  0.5f,  1.0f, 1.0f,  -1.0f,  0.0f,  0.0f,
    -0.5f,  0.5f, -0.5f,  0.0f, 1.0f,  -1.0f,  0.0f,  0.0f,
    // оң (x = +0.5)
     0.5f, -0.5f,  0.5f,  0.0f, 0.0f,   1.0f,  0.0f,  0.0f,
     0.5f, -0.5f, -0.5f,  1.0f, 0.0f,   1.0f,  0.0f,  0.0f,
     0.5f,  0.5f, -0.5f,  1.0f, 1.0f,   1.0f,  0.0f,  0.0f,
     0.5f, -0.5f,  0.5f,  0.0f, 0.0f,   1.0f,  0.0f,  0.0f,
     0.5f,  0.5f, -0.5f,  1.0f, 1.0f,   1.0f,  0.0f,  0.0f,
     0.5f,  0.5f,  0.5f,  0.0f, 1.0f,   1.0f,  0.0f,  0.0f,
    // асты (y = -0.5)
    -0.5f, -0.5f, -0.5f,  0.0f, 0.0f,   0.0f, -1.0f,  0.0f,
     0.5f, -0.5f, -0.5f,  1.0f, 0.0f,   0.0f, -1.0f,  0.0f,
     0.5f, -0.5f,  0.5f,  1.0f, 1.0f,   0.0f, -1.0f,  0.0f,
    -0.5f, -0.5f, -0.5f,  0.0f, 0.0f,   0.0f, -1.0f,  0.0f,
     0.5f, -0.5f,  0.5f,  1.0f, 1.0f,   0.0f, -1.0f,  0.0f,
    -0.5f, -0.5f,  0.5f,  0.0f, 1.0f,   0.0f, -1.0f,  0.0f,
    // үсті (y = +0.5)
    -0.5f,  0.5f,  0.5f,  0.0f, 0.0f,   0.0f,  1.0f,  0.0f,
     0.5f,  0.5f,  0.5f,  1.0f, 0.0f,   0.0f,  1.0f,  0.0f,
     0.5f,  0.5f, -0.5f,  1.0f, 1.0f,   0.0f,  1.0f,  0.0f,
    -0.5f,  0.5f,  0.5f,  0.0f, 0.0f,   0.0f,  1.0f,  0.0f,
     0.5f,  0.5f, -0.5f,  1.0f, 1.0f,   0.0f,  1.0f,  0.0f,
    -0.5f,  0.5f, -0.5f,  0.0f, 1.0f,   0.0f,  1.0f,  0.0f,
};

// =====================================================================
//  САХНАНЫ СЫЗУ — бір VAO, кубтар тек model мен материал uniform-дарымен ерекшеленеді
// =====================================================================
struct GL {
    GLuint shader, lampShader, vao;
    GLuint diffuseTex, specularTex;
};

void setMaterial(GLuint shader, const MatPreset& m) {
    glm::vec3 spec = gNoSpec ? glm::vec3(0.0f) : gSpecOnly ? glm::vec3(1.0f) : m.spec;
    float     base = gSpecOnly ? 0.0f : 1.0f;      // --measure: тек specular қалады
    float     shin = gShinOverride > 0.0f ? gShinOverride : m.shininess;
    glUniform3f (glGetUniformLocation(shader, "material.ambient"), base, base, base);
    glUniform3f (glGetUniformLocation(shader, "material.diffuse"), base, base, base);
    glUniform3fv(glGetUniformLocation(shader, "material.specular"), 1, glm::value_ptr(spec));
    // [ ] — барлық материалдың shininess-і бірдей коэффициентке көбейтіледі
    glUniform1f (glGetUniformLocation(shader, "material.shininess"), shin * st.shinScale);
}

void drawCube(GLuint shader, const glm::mat4& model, const glm::vec2& uv) {
    glUniformMatrix4fv(glGetUniformLocation(shader, "model"), 1, GL_FALSE, glm::value_ptr(model));
    glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(model)));
    glUniformMatrix3fv(glGetUniformLocation(shader, "normalMatrix"), 1, GL_FALSE,
                       glm::value_ptr(normalMatrix));
    glUniform2fv(glGetUniformLocation(shader, "uvScale"), 1, glm::value_ptr(uv));
    glDrawArrays(GL_TRIANGLES, 0, 36);
}

void renderScene(const GL& g) {
    glm::mat4 view = glm::lookAt(camPos, camPos + camFront, camUp);
    glm::mat4 projection = glm::perspective(glm::radians(fov),
        (float)gWidth / (float)gHeight, 0.1f, 100.0f);

    glClearColor(0.04f, 0.05f, 0.08f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    GLuint s = g.shader;
    glUseProgram(s);
    glUniformMatrix4fv(glGetUniformLocation(s, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniformMatrix4fv(glGetUniformLocation(s, "view"), 1, GL_FALSE, glm::value_ptr(view));

    // viewPos — render циклінде, әр кадр
    glUniform3fv(glGetUniformLocation(s, "viewPos"), 1, glm::value_ptr(camPos));

    // Жарық. Прожектор бағыты — жарық көзінен сахнаның ортасына (әр кадр жаңарады)
    glm::vec3 dir = gSpotDir != glm::vec3(0.0f) ? gSpotDir
                                                : glm::normalize(SCENE_CENTER - lightPos);
    glUniform3fv(glGetUniformLocation(s, "light.position"),  1, glm::value_ptr(lightPos));
    glUniform3fv(glGetUniformLocation(s, "light.direction"), 1, glm::value_ptr(dir));
    glUniform1f (glGetUniformLocation(s, "light.cutOff"),      glm::cos(glm::radians(12.5f)));
    glUniform1f (glGetUniformLocation(s, "light.outerCutOff"), glm::cos(glm::radians(17.5f)));
    glUniform3f (glGetUniformLocation(s, "light.ambient"),  0.2f, 0.2f, 0.2f);
    glUniform3f (glGetUniformLocation(s, "light.diffuse"),  0.8f, 0.8f, 0.8f);
    glUniform3f (glGetUniformLocation(s, "light.specular"), 1.0f, 1.0f, 1.0f);
    glUniform1f (glGetUniformLocation(s, "light.Kc"), KC);
    glUniform1f (glGetUniformLocation(s, "light.Kl"), KL);
    glUniform1f (glGetUniformLocation(s, "light.Kq"), KQ);

    glUniform1i(glGetUniformLocation(s, "useBlinn"),       st.blinn);
    glUniform1i(glGetUniformLocation(s, "useSpecMap"),     st.specMap);
    glUniform1i(glGetUniformLocation(s, "useAttenuation"), st.attenuation);
    glUniform1i(glGetUniformLocation(s, "spotlight"),      st.spotlight);

    // Екі текстура — екі бөлек бірлік
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g.diffuseTex);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, g.specularTex);

    glBindVertexArray(g.vao);
    const glm::vec2 ONE(1.0f);

    if (gOnlyRow2 < 0) {
        // 1-қатар: материал циклде ауыстырылады
        for (int i = 0; i < 5; i++) {
            setMaterial(s, row1[i]);
            drawCube(s, glm::translate(glm::mat4(1.0f), glm::vec3(ROW1_X[i], ROW1_Y, ROW1_Z)), ONE);
        }
    }
    // 2-қатар: материал бірдей, тек қашықтық әртүрлі
    setMaterial(s, ROW2_MATERIAL);
    for (int i = 0; i < 5; i++) {
        if (gOnlyRow2 >= 0 && i != gOnlyRow2) continue;
        drawCube(s, glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, ROW2_Z[i])), ONE);
    }
    if (gOnlyRow2 >= 0) return;

    // Еден — C материалымен
    setMaterial(s, ROW2_MATERIAL);
    drawCube(s, glm::scale(glm::translate(glm::mat4(1.0f), FLOOR_POS), FLOOR_SIZE), FLOOR_UV);

    // Шам — кішкентай ақ куб, бөлек шейдер
    glUseProgram(g.lampShader);
    glm::mat4 lampModel = glm::scale(glm::translate(glm::mat4(1.0f), lightPos), glm::vec3(0.15f));
    glUniformMatrix4fv(glGetUniformLocation(g.lampShader, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniformMatrix4fv(glGetUniformLocation(g.lampShader, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(g.lampShader, "model"), 1, GL_FALSE, glm::value_ptr(lampModel));
    glDrawArrays(GL_TRIANGLES, 0, 36);
}

// =====================================================================
//  --screenshots
// =====================================================================
struct ShotStep {
    const char* file;
    glm::vec3   cam, target, light;
    void      (*setup)(State&);
};

const glm::vec3 CENTER_LIGHT(0.0f, LIGHT_Y, 0.0f);
const glm::vec3 V_ROW1(1.08f, 1.53f, 1.2f);       // C кубы: L-дің айнадағы бағыты
const glm::vec3 T_ROW1(0.0f, 1.5f, -1.5f);  
const glm::vec3 L_ROW1(-0.6f, LIGHT_Y, 0.0f);
// E кубы (4, 1.5, −2): дақ алдыңғы жақтың ортасындағы темір айқышқа түсетіндей
const glm::vec3 V_E(4.72f, 1.55f, 1.2f);
const glm::vec3 T_E(4.0f, 1.5f, -1.5f); 
const glm::vec3 L_E(3.6f, LIGHT_Y, 0.0f);

const ShotStep SHOTS[] = {
    {"01-stand.png",          START_CAM_POS, START_CAM_TARGET, CENTER_LIGHT, [](State&) {}},
    {"02-phong.png",          V_ROW1, T_ROW1, L_ROW1, [](State& s) { s.blinn = false; }},
    {"03-blinn.png",          V_ROW1, T_ROW1, L_ROW1, [](State&) {}},
    {"04-no-specmap.png",     START_CAM_POS, START_CAM_TARGET, CENTER_LIGHT, [](State& s) { s.specMap = false; }},
    {"05-no-attenuation.png", START_CAM_POS, START_CAM_TARGET, CENTER_LIGHT, [](State& s) { s.attenuation = false; }},
    {"06-spotlight.png",      START_CAM_POS, START_CAM_TARGET, glm::vec3(-2.0f, LIGHT_Y, 0.0f),
                                                               [](State& s) { s.spotlight = true; }},
    {"07-closeup-E.png",      V_E, T_E, L_E, [](State&) {}},
};
const int SHOT_COUNT = sizeof(SHOTS) / sizeof(SHOTS[0]);

// =====================================================================
//  --measure: 2-қатардағы әр кубтың алдыңғы жағының ортасын N қосулы/өшірулі
//  сызып, пиксель жарықтығының қатынасын алу → бағдарлама берген attenuation.
//  Камера жақтың ортасына тура қарайды → экранның ортасы = жақтың ортасы.
//  Жарық (0, 0, 0) → жақ нормалі L-ге параллель, diff = 1, specular өшірілген.
// =====================================================================
double centerBrightness() {
    const int R = 10;
    std::vector<unsigned char> px((size_t)(2 * R + 1) * (2 * R + 1) * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(gWidth / 2 - R, gHeight / 2 - R, 2 * R + 1, 2 * R + 1, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    double sum = 0;
    for (unsigned char c : px) sum += c;
    return sum;
}

void runMeasure(GLFWwindow* window, const GL& g) {
    lightPos = glm::vec3(0.0f);
    st = State();
    gNoSpec = true;
    fov = 30.0f;
    std::printf("\n  d (центр) | d (алдыңғы жақ) | att(жақ) есеп | өлшенген | қатынас\n");
    double first = 0;
    for (int i = 0; i < 5; i++) {
        glm::vec3 face(0.0f, 0.0f, ROW2_Z[i] + 0.5f);
        aimCamera(face + glm::vec3(0.6f, 0.4f, 2.0f), face);
        gOnlyRow2 = i;
        double v[2];
        for (int a = 0; a < 2; a++) {
            st.attenuation = (a == 0);
            renderScene(g);
            glFinish();
            v[a] = centerBrightness();
        }
        float  df   = -ROW2_Z[i] - 0.5f;
        double calc = 1.0 / (KC + KL * df + KQ * df * df);
        double meas = v[0] / v[1];
        if (i == 0) first = meas;
        std::printf("  %9.0f | %15.1f | %13.4f | %8.4f | 1 / %.1f\n",
                    -ROW2_Z[i], df, calc, meas, first / meas);
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // --- 1-есеп: cos(N, H) = 0.9 болғанда spec. Тек specular (ambient = diffuse = 0),
    // карта мен әлсіреу өшірулі → пиксель = 255 · 0.9ⁿ. L мен V H-тан ±12° бұрылған.
    glm::vec3 P(0.0f, 0.0f, ROW2_Z[0] + 0.5f);              // 1-кубтың алдыңғы жағы, N = (0,0,1)
    float th = acos(0.9f), beta = glm::radians(12.0f);
    auto onXZ = [](float a) { return glm::vec3(sin(a), 0.0f, cos(a)); };
    gOnlyRow2 = 0; gNoSpec = false; gSpecOnly = true;
    st = State(); st.specMap = false; st.attenuation = false;
    lightPos = P + 2.0f * onXZ(th + beta);
    aimCamera(P + 2.5f * onXZ(th - beta), P);
    std::printf("\n  1-есеп: cos θ = 0.9\n  shininess | 0.9ⁿ есеп    | өлшенген (пиксель / 255)\n");
    for (float n : { 4.0f, 16.0f, 32.0f, 128.0f, 256.0f }) {
        gShinOverride = n;
        renderScene(g);
        glFinish();
        double meas = centerBrightness() / (21.0 * 21.0 * 3.0) / 255.0;
        std::printf("  %9.0f | %.3e    | %.4f\n", n, pow(0.9, n), meas);
        glfwSwapBuffers(window);
        glfwPollEvents();
    }
    gShinOverride = 0.0f; gSpecOnly = false;

    // --- 5-есеп: прожектор осінен 10°, 15°, 20° бұрыштағы intensity.
    // Жарық (0,0,0), жақ ортасы P осі бойында; прожекторды α-ға бұрамыз.
    // Пиксель қатынасы (прожектор / нүктелік) = (0.2 + 0.8·I) / 1.0 → I = (қатынас − 0.2) / 0.8
    gNoSpec = true;
    st = State();
    lightPos = glm::vec3(0.0f);
    aimCamera(P + glm::vec3(0.6f, 0.4f, 2.0f), P);
    std::printf("\n  5-есеп: cutOff = cos 12.5°, outerCutOff = cos 17.5°\n  бұрыш | cos     | I есеп | I өлшенген\n");
    for (float a : { 10.0f, 15.0f, 20.0f }) {
        double v[2];
        for (int k = 0; k < 2; k++) {
            st.spotlight = (k == 0);
            gSpotDir = glm::vec3(sin(glm::radians(a)), 0.0f, -cos(glm::radians(a)));
            renderScene(g);
            glFinish();
            v[k] = centerBrightness();
        }
        double c = cos(glm::radians(a));
        double co = cos(glm::radians(12.5)), oc = cos(glm::radians(17.5));
        double calc = std::min(1.0, std::max(0.0, (c - oc) / (co - oc)));
        std::printf("  %5.0f° | %.5f | %.4f | %.4f\n", a, c, calc, (v[0] / v[1] - 0.2) / 0.8);
        glfwSwapBuffers(window);
        glfwPollEvents();
    }
    gSpotDir = glm::vec3(0.0f);
    gOnlyRow2 = -1;
    gNoSpec = false;
}

// =====================================================================
//  MAIN
// =====================================================================
int main(int argc, char** argv) {
    std::string mode = argc > 1 ? argv[1] : "";
    bool screenshotMode = mode == "--screenshots";
    bool measureMode    = mode == "--measure";
    bool videoMode      = mode == "--video";

    if (!glfwInit()) { std::cerr << "GLFW іске қосылмады\n"; return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
    if (screenshotMode || measureMode || videoMode)
        glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

    GLFWwindow* window = glfwCreateWindow(gWidth, gHeight, "СӨЖ 14 — материалдар стенді",
                                          nullptr, nullptr);
    if (!window) {
        std::cerr << "Терезе жасалмады. Видеокарта OpenGL 3.3-ті қолдамауы мүмкін.\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSwapInterval(1);

    if (gladLoadGL(glfwGetProcAddress) == 0) {
        std::cerr << "GLAD жүктелмеді\n";
        glfwTerminate();
        return -1;
    }

    applyMouseMode(window);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwGetFramebufferSize(window, &gWidth, &gHeight);
    glViewport(0, 0, gWidth, gHeight);
    aimCamera(START_CAM_POS, START_CAM_TARGET);

    std::cout << "OpenGL: " << glGetString(GL_VERSION) << "\n"
              << "B — Фонг/Блинн, M — карта, N — әлсіреу, P — прожектор, [ ] — shininess ×,\n"
                 "G — жарықты тоқтату, R — бастапқы күй, Tab — тінтуір, F12 — скриншот\n";

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    GL g;
    g.shader     = createShaderProgram(vertexSrc, fragmentSrc);
    g.lampShader = createShaderProgram(lampVertexSrc, lampFragmentSrc);

    // Бір VAO барлық кубқа (стенд, еден, шам)
    GLuint vbo;
    glGenVertexArrays(1, &g.vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(g.vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(cubeVertices), cubeVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(5 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);

    g.diffuseTex  = loadTexture((std::string(ASSET_DIR) + "/container.png").c_str());
    g.specularTex = loadTexture((std::string(ASSET_DIR) + "/container_specular.png").c_str());
    glUseProgram(g.shader);
    glUniform1i(glGetUniformLocation(g.shader, "diffuseMap"),  0);
    glUniform1i(glGetUniformLocation(g.shader, "specularMap"), 1);

    if (measureMode) {
        runMeasure(window, g);
        glfwTerminate();
        return 0;
    }

    // --video: 36 с, 15 кадр/с. 0–18 с нүктелік жарық бір толық жүріп шығады,
    // 18–36 с прожектор (P). Уақыт кадр нөмірінен — компьютер жылдамдығына тәуелсіз.
    const int VIDEO_FPS = 15, VIDEO_SECONDS = 36;
    std::vector<std::vector<unsigned char>> videoFrames;
    int videoFrame = 0;

    double lastFrame = glfwGetTime(), lastTitle = 0.0;
    int frame = 0, shotIndex = 0;

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float  dt  = (float)(now - lastFrame);
        lastFrame  = now;

        // ------------------------- ЖАҢАРТУ ---------------------------
        if (screenshotMode) {
            const ShotStep& s = SHOTS[shotIndex];
            st = State();
            s.setup(st);
            lightPos = s.light;
            fov = 45.0f;
            aimCamera(s.cam, s.target);
        } else if (videoMode) {
            float t = (float)videoFrame / VIDEO_FPS;
            st = State();
            st.spotlight = t >= VIDEO_SECONDS / 2.0f;
            // жарық x = 0-ден басталады; әр жартыда бір толық бар-қайт жүріс
            float period = 2.0f * 3.14159265f / LIGHT_SPEED;
            lightPos = lightPathPos(std::fmod(t, VIDEO_SECONDS / 2.0f) * (period / (VIDEO_SECONDS / 2.0f)));
            aimCamera(START_CAM_POS, START_CAM_TARGET);
        } else {
            processInput(window, dt);
            if (st.moving) {
                lightTime += dt;
                lightPos = lightPathPos(lightTime);
            }
        }

        // Ағымдағы күй — терезе тақырыбында
        if (!screenshotMode && !videoMode && now - lastTitle > 0.25) {
            lastTitle = now;
            char buf[256];
            std::snprintf(buf, sizeof(buf),
                          "B: %s | M: карта %s | N: әлсіреу %s | P: %s | shininess ×%.2f",
                          st.blinn ? "Блинн-Фонг" : "Фонг",
                          st.specMap ? "ҚОС" : "ӨШ",
                          st.attenuation ? "ҚОС" : "ӨШ",
                          st.spotlight ? "прожектор" : "нүктелік",
                          st.shinScale);
            glfwSetWindowTitle(window, buf);
        }

        // --------------------------- СЫЗУ ----------------------------
        renderScene(g);

        if (screenshotMode && ++frame % 10 == 0) {
            saveScreenshot(std::string(SCREENSHOT_DIR) + "/" + SHOTS[shotIndex].file);
            if (++shotIndex == SHOT_COUNT) glfwSetWindowShouldClose(window, true);
        }
        if (videoMode) {
            std::vector<unsigned char> px = readFramebuffer();
            std::vector<unsigned char> jpg;
            stbi_flip_vertically_on_write(1);
            stbi_write_jpg_to_func(jpgAppend, &jpg, gWidth, gHeight, 3, px.data(), 80);
            videoFrames.push_back(std::move(jpg));
            if (++videoFrame == VIDEO_FPS * VIDEO_SECONDS) {
                writeAvi(std::string(VIDEO_DIR) + "/stand.avi", gWidth, gHeight, VIDEO_FPS, videoFrames);
                glfwSetWindowShouldClose(window, true);
            }
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &g.vao);
    glDeleteBuffers(1, &vbo);
    glDeleteTextures(1, &g.diffuseTex);
    glDeleteTextures(1, &g.specularTex);
    glDeleteProgram(g.shader);
    glDeleteProgram(g.lampShader);
    glfwTerminate();
    return 0;
}
