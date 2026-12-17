#include <iostream>
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <cstdlib>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
const double GC = 6.67430e-11;
double SCALE = 1e9;//scale 
double BASE_SCALE = SCALE;
inline double zoomFactor() { return SCALE / BASE_SCALE; }
inline float toRender(double m) { return static_cast<float>(m / SCALE); }
//texture load
GLuint loadTexture(const char* path) {
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    int w, h, channels;
    unsigned char* data = stbi_load(path, &w, &h, &channels, 0);
    if (!data) {
        std::cout << "Failed to load texture\n";
        return 0;
    }
    GLenum format = (channels == 3) ? GL_RGB : GL_RGBA;
    glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, format, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    stbi_image_free(data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    return tex;
}
//  Camera
struct Camera {
    float yaw  = 0.0f;
    float pitch = 30.0f;
    float distance = 600.0f;
    float sensitivity = 0.3f;
    float panSpeed = 1.0f;
    // focus point
    glm::vec3 target = glm::vec3(0.0f);
    bool  orbiting = false;
    bool  panning = false;
    double lastX= 0;
    double lastY = 0;

    glm::vec3 getEye() const {
        float p = glm::radians(pitch);
        float y = glm::radians(yaw);
        return target + glm::vec3(
            distance * std::cos(p) * std::sin(y),
            distance * std::sin(p),
            distance * std::cos(p) * std::cos(y)
        );
    }

    glm::mat4 getView() const {
        return glm::lookAt(getEye(), target, glm::vec3(0, 1, 0));
    }

    // right and up vectors of the current view (for panning)
    glm::vec3 getRight() const {
        glm::vec3 forward = glm::normalize(target - getEye());
        glm::vec3 worldUp = glm::vec3(0, 1, 0);
        return glm::normalize(glm::cross(forward, worldUp));
    }

    glm::vec3 getUp() const {
        glm::vec3 forward = glm::normalize(target - getEye());
        glm::vec3 right   = getRight();
        return glm::normalize(glm::cross(right, forward));
    }

    void pan(float dx, float dy) {
        // scale pan speed with distance
        float speed = distance * 0.001f;
        target -= getRight() * dx * speed;
        target += getUp()    * dy * speed;
    }
};

//  sphere helper
void drawSphere(float cx, float cy, float cz, float r, int stacks = 18, int slices = 36) {
    const float PI = 3.14159265f;
    for (int i = 0; i < stacks; ++i) {
        float lat0 = PI * (-0.5f + (float)i       / stacks);
        float lat1 = PI * (-0.5f + (float)(i + 1) / stacks);
        float z0 = std::sin(lat0), zr0 = std::cos(lat0);
        float z1 = std::sin(lat1), zr1 = std::cos(lat1);
        glBegin(GL_TRIANGLE_STRIP);
for (int j = 0; j <= slices; ++j) {
    float lng = 2 * PI * (float)j / slices;
    float x = std::cos(lng), y = std::sin(lng);

    float u = (float)j / slices; 
    float v0 = 1.0f - (float)i / stacks;
    float v1 = 1.0f - (float)(i + 1) / stacks;

    // top vertex
    glTexCoord2f(u, v0);
    glNormal3f(x * zr0, y * zr0, z0);
    glVertex3f(cx + r * x * zr0, cy + r * y * zr0, cz + r * z0);

    // bottom vertex
    glTexCoord2f(u, v1);
    glNormal3f(x * zr1, y * zr1, z1);
    glVertex3f(cx + r * x * zr1, cy + r * y * zr1, cz + r * z1);
}
glEnd();
    }
}

// Orbit ring helper 
void drawOrbitRing(float radiusM, int segments = 200) {
    float r = toRender(radiusM);
    const float PI = 3.14159265f;
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < segments; ++i) {
        float a = 2 * PI * i / segments;
        glVertex3f(r * std::cos(a), 0.0f, r * std::sin(a));
    }
    glEnd();
}

// Star 
struct Star {
    glm::dvec3 position;
    double mass;
    float radius_px_base = 20.f;
    GLuint textureID; 
    float rotationAngle = 0.0f;
    float rotationSpeed = 0.3f;
    Star(glm::dvec3 pos, double m) : position(pos), mass(m) {}

    void draw(double zoom) const {
        float r = radius_px_base / float(zoom);
        if (r < 3.f) r = 3.f;
        glColor3f(1.0f, 0.9f, 0.2f);   // yellow sun

        // Simple lighting: emissive-ish by disabling lighting for the sun
        glDisable(GL_LIGHTING);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, textureID);
        glColor3f(1,1,1); 
        glPushMatrix();
        glTranslatef(toRender(position.x), toRender(position.y), toRender(position.z));
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
        glRotatef(rotationAngle, 0.0f, 0.0f, 1.0f);
        drawSphere(0, 0, 0, r);
        glPopMatrix();
        glDisable(GL_TEXTURE_2D); 
        glEnable(GL_LIGHTING);
    }
};

// planet 
struct Planet {
    double mass;
    glm::dvec3 position;// meters
    glm::dvec3 vel;// m/s
    float radius_px;
    glm::vec3 color;
    double orbitRadius; // for drawing ring (meters)
    GLuint textureID; 
    float rotationAngle = 0.0f;
    float rotationSpeed = 10.0f;

    void draw(double zoom) const {
        float r = radius_px / float(zoom);
        if (r < 1.5f) r = 1.5f;
        glEnable(GL_TEXTURE_2D);   
        glBindTexture(GL_TEXTURE_2D, textureID); 
        glColor3f(1,1,1);
        glPushMatrix(); 
        glTranslatef(toRender(position.x), toRender(position.y), toRender(position.z));
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);       // stand the poles upright
        glRotatef(rotationAngle, 0.0f, 0.0f, 1.0f); // spin around
        drawSphere(0, 0, 0, r);
        glPopMatrix();
        glDisable(GL_TEXTURE_2D);
    }
    void drawOrbit() const {
        glColor4f(1.0f, 1.0f, 1.0f, 0.18f);
        drawOrbitRing(static_cast<float>(orbitRadius));
    }
};
//moon
struct Moon {
    double mass;
    glm::dvec3 position;// meters
    glm::dvec3 vel;//m/s
    float radius_px;
    GLuint textureID;
    float rotationAngle = 0.0f;
    float rotationSpeed = 100.0f;
    double orbitAngle = 0.0;

    void draw(double zoom) const {
        float r = radius_px / float(zoom);
        if (r < 3.0f) r = 3.0f;
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, textureID);
        glColor3f(1, 1, 1);
        glPushMatrix();
        glTranslatef(toRender(position.x), toRender(position.y), toRender(position.z));
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);          // poles upright
        glRotatef(rotationAngle, 0.0f, 0.0f, 1.0f);   // face locked toward Earth
        drawSphere(0, 0, 0, r);
        glPopMatrix();
        glDisable(GL_TEXTURE_2D);
    }
};
// Engine
struct Engine {
    GLFWwindow* window;
    static const int WIDTH  = 1920;
    static const int HEIGHT = 1080;
    bool showOrbits;
    Camera camera;
    //space objects
    Star sun{ glm::dvec3(0.0), 1.9885e30 };
    Planet mercury{ 3.3011e23, {5.79e10,    0, 0}, {0, 0,  47870.0},  4.0f, {0.7f,0.7f,0.7f},  5.79e10   };
    Planet venus  { 4.867e24,  {1.08209e11, 0, 0}, {0, 0,  35021.44}, 7.5f, {0.9f,0.7f,0.3f},  1.08209e11};
    Planet earth  { 5.972e24,  {1.496e11,   0, 0}, {0, 0,  29780.0},  8.0f, {0.2f,0.5f,1.0f},  1.496e11  };
    Moon moon {0,earth.position ,glm::dvec3(0, 0, 0),1.5f};
    Planet mars   { 6.4171e23, {2.27939e11, 0, 0}, {0, 0,  24129.94}, 6.0f, {0.8f,0.3f,0.1f},  2.27939e11};
    Planet jupiter{ 5.6834e26, {7.7857e11,  0, 0}, {0, 0,  13056.22},13.0f, {0.8f,0.6f,0.4f},  7.7857e11 };
    Planet saturn { 1.8982e27, {1.43354e12, 0, 0}, {0, 0,   9621.91},14.0f, {0.9f,0.85f,0.6f}, 1.43354e12};
    Planet uranus { 8.6810e25, {2.87100e12, 0, 0}, {0, 0,   6799.10}, 9.0f, {0.5f,0.85f,0.9f}, 2.87100e12};
    Planet neptune{ 1.02413e26,{4.49841e12, 0, 0}, {0, 0,   5431.71}, 9.0f, {0.2f,0.3f,0.9f},  4.49841e12};
    std::vector<Planet*> planets;

    Engine() {
        moon.position = earth.position + glm::dvec3(3.844e8, 0, 0);
         moon.vel = earth.vel + glm::dvec3(0, 0, 1022.0);
    
        planets = { &mercury, &venus, &earth, &mars, &jupiter, &saturn, &uranus, &neptune };

        if (!glfwInit()) { std::cerr << "GLFW init failed\n"; exit(EXIT_FAILURE); }

        glfwWindowHint(GLFW_SAMPLES, 4);   // MSAA
        window = glfwCreateWindow(WIDTH, HEIGHT, "Solar System 3D", nullptr, nullptr);
        if (!window) { std::cerr << "Window creation failed\n"; exit(EXIT_FAILURE); }

        glfwMakeContextCurrent(window);
        glewExperimental = GL_TRUE;
        glewInit();
        //load textures
        mercury.textureID = loadTexture("textures/mercury.jpg");
        venus.textureID   = loadTexture("textures/venus.jpg");
        earth.textureID   = loadTexture("textures/earth.jpg");
        mars.textureID    = loadTexture("textures/mars.jpg");
        jupiter.textureID = loadTexture("textures/jupiter.jpg");
        saturn.textureID  = loadTexture("textures/saturn.jpg");
        uranus.textureID  = loadTexture("textures/uranus.jpg");
        neptune.textureID = loadTexture("textures/neptune.jpg");
        sun.textureID     = loadTexture("textures/sun.jpg");
        moon.textureID = loadTexture("textures/moon.jpg");
        glViewport(0, 0, WIDTH, HEIGHT);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_MULTISAMPLE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        // Basic lighting
        glEnable(GL_LIGHTING);
        glEnable(GL_LIGHT0);
        glEnable(GL_COLOR_MATERIAL);
        glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
        GLfloat lightPos[] = { 0.0f, 0.0f, 0.0f, 1.0f };
        GLfloat lightDiff[]= { 1.0f, 1.0f, 0.9f, 1.0f };
        GLfloat lightAmb[] = { 0.08f,0.08f,0.08f,1.0f };
        glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
        glLightfv(GL_LIGHT0, GL_DIFFUSE,  lightDiff);
        glLightfv(GL_LIGHT0, GL_AMBIENT,  lightAmb);

        glfwSetWindowUserPointer(window, this);

        glfwSetScrollCallback(window, [](GLFWwindow* w, double, double yoff) {
            auto* e = static_cast<Engine*>(glfwGetWindowUserPointer(w));
            if (yoff > 0) e->camera.distance *= 0.9f;
            else          e->camera.distance *= 1.1f;
            e->camera.distance = glm::clamp(e->camera.distance, 10.0f, 5000.0f);
        });

        // Mouse button orbit left or right
        glfwSetMouseButtonCallback(window, [](GLFWwindow* w, int btn, int action, int) {
            auto* e = static_cast<Engine*>(glfwGetWindowUserPointer(w));
            if (btn == GLFW_MOUSE_BUTTON_LEFT) {
                e->camera.orbiting = (action == GLFW_PRESS);
                glfwGetCursorPos(w, &e->camera.lastX, &e->camera.lastY);
            }
            if (btn == GLFW_MOUSE_BUTTON_RIGHT) {
                e->camera.panning = (action == GLFW_PRESS);
                glfwGetCursorPos(w, &e->camera.lastX, &e->camera.lastY);
            }
        });

        // Mouse move orbit 
        glfwSetCursorPosCallback(window, [](GLFWwindow* w, double x, double y) {
            auto* e = static_cast<Engine*>(glfwGetWindowUserPointer(w));
            float dx = float(x - e->camera.lastX);
            float dy = float(y - e->camera.lastY);
            e->camera.lastX = x;
            e->camera.lastY = y;

            if (e->camera.orbiting) {
                e->camera.yaw   += dx * e->camera.sensitivity;
                e->camera.pitch -= dy * e->camera.sensitivity;
                e->camera.pitch  = glm::clamp(e->camera.pitch, -89.0f, 89.0f);
            }
            if (e->camera.panning) {
                e->camera.pan(dx, dy);
            }
        });
        //space bar to hide orbits
        glfwSetKeyCallback(window, [](GLFWwindow* w, int key, int scancode, int action, int mods) {
            auto* e = static_cast<Engine*>(glfwGetWindowUserPointer(w));
            if (action == GLFW_PRESS && key==GLFW_KEY_SPACE) {
                e->showOrbits = !e->showOrbits;
            }
        });
    }

    //physics
    void updateP(Planet& p) {
        const int    STEPS = 8;
        const double dt    = 100.0;
        const double soft3 = 1e9;   // softening^3

        for (int s = 0; s < STEPS; ++s) {
            auto acc = [&](glm::dvec3 pos) {
                glm::dvec3 d  = pos - sun.position;
                double r2 = glm::dot(d, d);
                double r  = std::sqrt(r2);
                double r3 = r * r2 + soft3;
                return -(GC * sun.mass) * (d / r3);
            };

            glm::dvec3 a0   = acc(p.position);
            glm::dvec3 vhalf = p.vel + 0.5 * a0 * dt;
            p.position += vhalf * dt;
            glm::dvec3 a1   = acc(p.position);
            p.vel = vhalf + 0.5 * a1 * dt;
        }
    }
void updateMoon() {
    moon.orbitAngle += 0.02;
    moon.position = earth.position + glm::dvec3(
        20.0e9  * std::cos(moon.orbitAngle),  
        0,
        20.0e9  * std::sin(moon.orbitAngle)
    );
}
    //rotations 
    void update() {
        for (auto* p : planets){ updateP(*p);
        p->rotationAngle += p->rotationSpeed * 0.016f;
        if (p->rotationAngle > 360.0f) p->rotationAngle -= 360.0f;
        }
        sun.rotationAngle += sun.rotationSpeed * 0.016f;
        if (sun.rotationAngle > 360.0f) sun.rotationAngle -= 360.0f;
        moon.rotationAngle += moon.rotationSpeed * 0.016f;
        if (moon.rotationAngle > 360.0f) moon.rotationAngle -= 360.0f;

        updateMoon();
    }
    // ── Render 
    void run() {
        double zoom = zoomFactor();
        glClearColor(0.0f, 0.0f, 0.05f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        // Projection
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        float aspect = float(WIDTH) / float(HEIGHT);
        glm::mat4 proj = glm::perspective(glm::radians(45.0f), aspect, 0.1f, 20000.0f);
        glLoadMatrixf(glm::value_ptr(proj));
        // View (orbit camera)
        glMatrixMode(GL_MODELVIEW);
        glm::mat4 view = camera.getView();
        glLoadMatrixf(glm::value_ptr(view));
        // Update light position in view space 
        GLfloat lp[] = { 0,0,0,1 };
        glLightfv(GL_LIGHT0, GL_POSITION, lp);
        // Orbit rings 
        glDisable(GL_LIGHTING);
        if(showOrbits){
            for (auto* p : planets) p->drawOrbit();
        }
        glEnable(GL_LIGHTING);
        // Sun + planets
        sun.draw(zoom);
        for (auto* p : planets) p->draw(zoom);
        moon.draw(zoom);
    }
};

int main() {
    Engine engine;
    while (!glfwWindowShouldClose(engine.window)) {
        engine.update();
        engine.run();
        glfwSwapBuffers(engine.window);
        glfwPollEvents();
    }
    glfwDestroyWindow(engine.window);
    glfwTerminate();
    return 0;
}