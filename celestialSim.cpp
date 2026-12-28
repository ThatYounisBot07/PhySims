#include <iostream>
#include <vector>
#include <optional>

#include <GL/glew.h>
#include <glm.hpp>
#include <gtc/type_ptr.hpp>
//allows use of main() rather than SDL_main()
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include "colors.hpp"

#define PI 3.14159

SDL_Window* window;
glm::ivec2 windowDimensions{};
SDL_GLContext glContext;
float dT{1.0f / 60.0f};

const char* vertexShaderSource = R"(
    #version 330 core
    layout(location = 0) in vec3 aPos;
    layout(location = 1) in vec3 aNormal;
    
    out vec3 normal;
    out vec4 position;

    uniform mat4 passMat;
    uniform mat4 modelMat;
    void main()
    {
        normal = aNormal;
        
        position = modelMat * vec4(aPos.xyz, 1.0f);
        gl_Position = passMat *  position;
    }
)";

const char* fragmentShaderSource = R"(
    #version 330 core

    in vec3 normal;
    in vec4 position;

    out vec4 fragColor;
    
    #define MAX_LIGHTS 300
    layout(std140) uniform lights {
        vec4 lightPosition[MAX_LIGHTS];
        vec4 lightColor[MAX_LIGHTS];
        vec4 directionality[MAX_LIGHTS];
    };

    uniform vec3 color;
    uniform int numLights;
    uniform bool lightSource;
    uniform vec3 eyePos;

    void main()
    {
        if(lightSource)
        {
            fragColor = vec4(color.xyz, 1.0f);
        }
        else
        {
            vec3 diffuseColor;
            vec3 specularColor;
            vec3 viewVec = normalize(eyePos - position.xyz);

            for(int i = 0; i < numLights; i++)
            {
                vec3 lightDirection = normalize(lightPosition[i].xyz - position.xyz);
                diffuseColor += color * max(dot(lightDirection, normal), 0.0f);

                vec3 halfwayVec = normalize(lightDirection + viewVec);
                specularColor = lightColor[i].xyz * pow(max(dot(normal, halfwayVec), 0.0), 32);
            }

            fragColor = vec4((color.xyz * 0.1f) + diffuseColor.xyz + specularColor, 1.0f);
        }
    }
)";

#define MAX_LIGHTS 300

struct lights
{
    glm::vec4 position[MAX_LIGHTS];
    glm::vec4 color[MAX_LIGHTS];
    glm::vec4 directionality[MAX_LIGHTS];
};

class mesh
{
    public:
    std::vector<float> vertices{};
    std::vector<unsigned int> indices{};
    unsigned int VBO;
    unsigned int EBO;

    mesh(std::vector<float> &vertices_, std::vector<unsigned int> &indices_,) : vertices(vertices_), indices(indices_)
    {
        glGenBuffers(1, &VBO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

        glGenBuffers(1, &EBO);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);     
    }
};

class object
{
    private:
    void genMatrix()
    {
        modelMatrix[0][0] = scale.x;
        modelMatrix[1][1] = scale.y;
        modelMatrix[2][2] = scale.z;

        modelMatrix[3][0] = position.x;
        modelMatrix[3][1] = position.y;
        modelMatrix[3][2] = position.z;
    }

    public:
    std::vector<float> vertices{};
    std::vector<unsigned int> indices{};
    unsigned int VBO;
    unsigned int EBO;

    glm::vec3 scale{1.0f, 1.0f, 1.0f};
    glm::vec3 position{0, 0, 0};
    glm::vec3 velocity{0, 0, 0};

    glm::vec3 color{0.5f, 0.5f, 0.5f};
    bool lightSource{0};

    glm::mat4 modelMatrix{
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };

    object(std::vector<float> &vertices_, std::vector<unsigned int> &indices_,
           glm::vec3 scale_, glm::vec3 position_, glm::vec3 velocity_, glm::vec3 color_, bool lightSource_): 
           vertices(vertices_), indices(indices_), scale(scale_), position(position_), velocity(velocity_), color(color_), lightSource(lightSource_)
    {
        genMatrix();

        glGenBuffers(1, &VBO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

        glGenBuffers(1, &EBO);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
    }
};


class camera
{
    private:
    glm::vec3 front{};

    void genViewMatrix()
    {
        const glm::vec3 worldUp{0, 1, 0};

        front.x = cos(cameraRotation.x) * cos(cameraRotation.y);
        front.y = sin(cameraRotation.y);
        front.z = sin(cameraRotation.x) * cos(cameraRotation.y);

        glm::vec3 f, r, u;
        
        f = -front;
        r = glm::normalize(glm::cross(worldUp, f));
        u = glm::cross(f, r);

        viewMatrix[0][0] = r.x; viewMatrix[1][0] = r.y; viewMatrix[2][0] = r.z;
        viewMatrix[0][1] = u.x; viewMatrix[1][1] = u.y; viewMatrix[2][1] = u.z;
        viewMatrix[0][2] = f.x; viewMatrix[1][2] = f.y; viewMatrix[2][2] = f.z;

        viewMatrix[3][0] = -glm::dot(r, cameraPosition);
        viewMatrix[3][1] = -glm::dot(u, cameraPosition);
        viewMatrix[3][2] = -glm::dot(f, cameraPosition);
    }

    void genPerspectiveMatrix()
    {
        aspect = (float)windowDimensions.x / (float)windowDimensions.y;

        float t = tan(FOV / 2);
        projectionMatrix[0][0] = 1 / (aspect * t);
        projectionMatrix[1][1] = 1 / t;
        projectionMatrix[2][2] = -(farPlane + nearPlane) / (farPlane - nearPlane);
        projectionMatrix[3][2] = -2 * (farPlane * nearPlane) / (farPlane - nearPlane);
        projectionMatrix[2][3] = -1.0f;
    }

    public:
    glm::vec3 cameraPosition{};
    glm::vec3 cameraVelocity{};
    const float velocityDamping = 0.97f;
    glm::vec3 cameraRotation{0, 0, 0};
    glm::mat4 viewMatrix{
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };

    float FOV{PI / 2.01f};
    float aspect;
    const float nearPlane = 0.1f; 
    const float farPlane = 100;
    glm::mat4 projectionMatrix{
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, -1, 1
    };

    glm::mat4 passMatrix = projectionMatrix * viewMatrix;

    camera(glm::vec3 cameraPosition_, glm::vec3 cameraRotation_) : cameraPosition(cameraPosition_), cameraRotation(cameraRotation_)
    {
        genViewMatrix();
        genPerspectiveMatrix();

        passMatrix = projectionMatrix * viewMatrix;
    }

    void tickCamera()
    {
        glm::vec3 front{};
        glm::vec3 worldUp{0, 1, 0};
        front.x = cos(cameraRotation.x) * cos(cameraRotation.y);
        front.y = sin(cameraRotation.y);
        front.z = sin(cameraRotation.x) * cos(cameraRotation.y);

        constexpr float SENS{1.0f};
        constexpr float SPEED{0.1f};

        const uint8_t* keys = SDL_GetKeyboardState(NULL);
        if(keys[SDL_SCANCODE_RIGHT]) cameraRotation.x += SENS * dT;
        if(keys[SDL_SCANCODE_LEFT]) cameraRotation.x -= SENS * dT;
        if(keys[SDL_SCANCODE_UP]) cameraRotation.y += SENS * dT;
        if(keys[SDL_SCANCODE_DOWN]) cameraRotation.y -= SENS * dT;

        if(keys[SDL_SCANCODE_W]) cameraVelocity += SPEED * front;
        if(keys[SDL_SCANCODE_S]) cameraVelocity += SPEED * -front;
        if(keys[SDL_SCANCODE_A]) cameraVelocity += SPEED * -glm::normalize(glm::cross(front, worldUp));
        if(keys[SDL_SCANCODE_D]) cameraVelocity += SPEED * glm::normalize(glm::cross(front, worldUp));
        if(keys[SDL_SCANCODE_SPACE]) cameraVelocity.y += -SPEED;
        if(keys[SDL_SCANCODE_LSHIFT]) cameraVelocity.y += SPEED;
        cameraPosition += cameraVelocity * dT;
        cameraVelocity *= velocityDamping;

        if(cameraRotation.y > PI / 3) cameraRotation.y = PI / 3;
        if(cameraRotation.y < -PI / 3) cameraRotation.y = -PI / 3;
        genViewMatrix();
        genPerspectiveMatrix();
        
        passMatrix = projectionMatrix * viewMatrix;
    }
};

class renderer
{
    std::vector<float> vertices = {
        // Back face (-Z)
        -0.5f, -0.5f, -0.5f,   0.0f,  0.0f, -1.0f, // 0: far bottom left
        -0.5f,  0.5f, -0.5f,   0.0f,  0.0f, -1.0f, // 1: far top left
        0.5f,  0.5f, -0.5f,   0.0f,  0.0f, -1.0f, // 2: far top right
        0.5f, -0.5f, -0.5f,   0.0f,  0.0f, -1.0f, // 3: far bottom right

        // Front face (+Z)
        -0.5f, -0.5f,  0.5f,   0.0f,  0.0f,  1.0f, // 4: near bottom left
        0.5f, -0.5f,  0.5f,   0.0f,  0.0f,  1.0f, // 5: near bottom right
        0.5f,  0.5f,  0.5f,   0.0f,  0.0f,  1.0f, // 6: near top right
        -0.5f,  0.5f,  0.5f,   0.0f,  0.0f,  1.0f, // 7: near top left

        // Left face (-X)
        -0.5f, -0.5f,  0.5f,  -1.0f,  0.0f,  0.0f, // 8: near bottom left
        -0.5f,  0.5f,  0.5f,  -1.0f,  0.0f,  0.0f, // 9: near top left
        -0.5f,  0.5f, -0.5f,  -1.0f,  0.0f,  0.0f, // 10: far top left
        -0.5f, -0.5f, -0.5f,  -1.0f,  0.0f,  0.0f, // 11: far bottom left

        // Right face (+X)
        0.5f, -0.5f, -0.5f,   1.0f,  0.0f,  0.0f, // 12: far bottom right
        0.5f,  0.5f, -0.5f,   1.0f,  0.0f,  0.0f, // 13: far top right
        0.5f,  0.5f,  0.5f,   1.0f,  0.0f,  0.0f, // 14: near top right
        0.5f, -0.5f,  0.5f,   1.0f,  0.0f,  0.0f, // 15: near bottom right

        // Top face (+Y)
        -0.5f,  0.5f, -0.5f,   0.0f,  1.0f,  0.0f, // 16: far top left
        -0.5f,  0.5f,  0.5f,   0.0f,  1.0f,  0.0f, // 17: near top left
        0.5f,  0.5f,  0.5f,   0.0f,  1.0f,  0.0f, // 18: near top right
        0.5f,  0.5f, -0.5f,   0.0f,  1.0f,  0.0f, // 19: far top right

        // Bottom face (-Y)
        -0.5f, -0.5f,  0.5f,   0.0f, -1.0f,  0.0f, // 20: near bottom left
        -0.5f, -0.5f, -0.5f,   0.0f, -1.0f,  0.0f, // 21: far bottom left
        0.5f, -0.5f, -0.5f,   0.0f, -1.0f,  0.0f, // 22: far bottom right
        0.5f, -0.5f,  0.5f,   0.0f, -1.0f,  0.0f  // 23: near bottom right
    };
    
    std::vector<unsigned int> indices = {
        0,  1,  2,   0,  2,  3, // Back (-Z)
        4,  5,  6,   4,  6,  7, // Front (+Z)
        8,  9, 10,   8, 10, 11, // Left (-X)
        12, 13, 14,  12, 14, 15, // Right (+X)
        16, 17, 18,  16, 18, 19, // Top (+Y)
        20, 21, 22,  20, 22, 23  // Bottom (-Y)
    };
    unsigned int VBO;
    unsigned int VAO;
    unsigned int EBO;
    unsigned int UBO;

    unsigned int vertexShader;
    unsigned int fragmentShader;
    unsigned int shaderProgram;

    unsigned int numLights;
    lights lightsData{};
    std::vector<object> objects{};

    unsigned int compileShader(unsigned int shaderType, const char* source)
    {
        constexpr int infoLogSize = 1024;
        int success;
        char infoLog[infoLogSize]{};
        unsigned int tempShader{};

        tempShader = glCreateShader(shaderType);
        glShaderSource(tempShader, 1, &source, NULL);
        glCompileShader(tempShader);

        glGetShaderiv(tempShader, GL_COMPILE_STATUS, &success);
        if(success) return tempShader;
        else
        {
            glGetShaderInfoLog(tempShader, infoLogSize, NULL, infoLog);
            if(shaderType == GL_VERTEX_SHADER) std::cerr << "vertex shader compilation failed:\n";
            if(shaderType == GL_FRAGMENT_SHADER) std::cerr << "fragment shader compilation failed:\n";
            if(shaderType == GL_GEOMETRY_SHADER) std::cerr << "geometry shader compilation failed:\n";
            
            std::cerr << infoLog << "\n";
        }
        return 0;
    }

    unsigned int linkShader(unsigned int &vertexShader_, unsigned int &fragmentShader_)
    {
        unsigned int tempProgram{};
        constexpr int infoLogSize = 1024;
        int success;
        char infoLog[infoLogSize]{};

        tempProgram = glCreateProgram();
        glAttachShader(tempProgram, vertexShader_);
        glAttachShader(tempProgram, fragmentShader_);
        glLinkProgram(tempProgram);

        glGetProgramiv(tempProgram, GL_LINK_STATUS, &success);
        if(success) return tempProgram;
        else
        {
            std::cerr << "shader linking failed\n" << infoLog << "\n";
        }

        return 0;
    }

    void renderInit()
    {   
        glGenVertexArrays(1, &VAO);
        glBindVertexArray(VAO);

        glGenBuffers(1, &VBO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

        vertexShader = compileShader(GL_VERTEX_SHADER, vertexShaderSource);
        fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);
        shaderProgram = linkShader(vertexShader, fragmentShader);

        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);

        glGenBuffers(1, &EBO);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(float), indices.data(), GL_STATIC_DRAW);

        glGenBuffers(1, &UBO);
        glBindBuffer(GL_UNIFORM_BUFFER, UBO);
        glBufferData(GL_UNIFORM_BUFFER, sizeof(lights), nullptr, GL_DYNAMIC_DRAW);
        glBindBufferBase(GL_UNIFORM_BUFFER, 0, UBO);
        glBindBuffer(GL_UNIFORM_BUFFER, 0);

        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(unsigned int), (void*)0);
        glEnableVertexAttribArray(0);
    }
    
    void cameraInit(glm::vec3 position, glm::vec3 rotation)
    {
        eye.emplace(camera{position, rotation});
    }

    void worldInit()
    {
        objects.push_back(object{vertices, indices, glm::vec3{1, 1, 1}, glm::vec3{0, 1, 0}, glm::vec3{0, 0, 0}, glm::vec3{BLUE}, 0});
        objects.push_back(object{vertices, indices, glm::vec3{0.1f, 0.1f, 0.1f}, glm::vec3{2, 1.5, -1}, glm::vec3{0, 0, 0}, glm::vec3{WHITE}, 1});

        numLights = 0;
        for(uint64_t i = 0; i < objects.size(); i++)
        {
            if(objects[i].lightSource)
            {
                lightsData.position[numLights] = (glm::vec4{objects[i].position.x, objects[i].position.y, objects[i].position.z, 1});
                lightsData.color[numLights] = (glm::vec4{objects[i].color.x, objects[i].color.y, objects[i].color.z, 1});
                lightsData.directionality[numLights] = (glm::vec4{0, 0, 0, 0});
                numLights++;
            }
        }

        glBindBuffer(GL_UNIFORM_BUFFER, UBO);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(lightsData), &lightsData);
        glBindBuffer(GL_UNIFORM_BUFFER, 0);
    }

    void passUniformInt(unsigned int program_, const char* name, int value)
    {
        glUniform1i(glGetUniformLocation(program_, name), value);
    }

    void passUniformFloat(unsigned int program_, const char* name, float value)
    {
        glUniform1f(glGetUniformLocation(program_, name), value);
    }

    void passUniformVec3(unsigned int program_, const char* name, glm::vec3 value)
    {
        glUniform3f(glGetUniformLocation(program_, name), value.x, value.y, value.z);
    }

    void passUniformMat4(unsigned int program_, const char* name, glm::mat4 value)
    {
        glUniformMatrix4fv(glGetUniformLocation(program_, name), 1, GL_FALSE, glm::value_ptr(value));
    }
    public:

    std::optional<camera> eye;

    renderer(int winWidth, int winHeight)
    {
        SDL_Init(SDL_INIT_VIDEO);

        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

        
        window = SDL_CreateWindow("celestial modeler", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 
                                  winWidth, winHeight, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
        
        glContext = SDL_GL_CreateContext(window);
        SDL_GL_MakeCurrent(window, glContext);

        glewExperimental = GL_TRUE;
        if(glewInit() != GLEW_OK) {std::cerr << "failed to create GL context!\n";}

        SDL_GL_GetDrawableSize(window, &windowDimensions.x, &windowDimensions.y);
        glViewport(0, 0, (GLint)windowDimensions.x, (GLint)windowDimensions.y);
        std::cerr << windowDimensions.x << ", " << windowDimensions.y << "\n";
        
        glEnable(GL_DEPTH_TEST);

        cameraInit(glm::vec3{0, 0, 3}, glm::vec3{PI / -2.0f, 0, 0});
        renderInit();
        worldInit();
    }

    void testRender()
    {
        eye->tickCamera();
        glUseProgram(shaderProgram);
        passUniformMat4(shaderProgram, "passMat", eye->passMatrix);
        passUniformVec3(shaderProgram, "color", glm::vec3{RED});
        
        glBindVertexArray(VAO);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
    }

    void renderObjects()
    {
        eye->tickCamera();

        glUseProgram(shaderProgram);
        passUniformMat4(shaderProgram, "passMat", eye->passMatrix);
        passUniformInt(shaderProgram, "numLights", numLights);
        passUniformVec3(shaderProgram, "eyePos", eye->cameraPosition);
        glBindVertexArray(VAO);

        for(uint64_t i = 0; i < objects.size(); i++)
        {
            passUniformVec3(shaderProgram, "color", objects[i].color);
            passUniformMat4(shaderProgram, "modelMat", objects[i].modelMatrix);
            passUniformInt(shaderProgram, "lightSource", objects[i].lightSource);
            
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, objects[i].EBO);
            glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);

            //FIX normals not working correctly (all undefined)
        }
    }
};

class eventHandler
{
    public:
    bool running{true};
    SDL_Event event;

    eventHandler() {}

    void pollEvents()
    {
        while(SDL_PollEvent(&event))
        {
            switch (event.type)
            {
                case SDL_QUIT:
                {
                    running = 0;
                }
            }

            if(event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
            {
                SDL_GL_GetDrawableSize(window, &windowDimensions.x, &windowDimensions.y);
                glViewport(0, 0, (GLint)windowDimensions.x, (GLint)windowDimensions.y);
            }
        }
    }
};

int main()
{
    renderer vShader{1920, 1080};
    eventHandler eHandler{};

    while(eHandler.running == true)
    {
        uint64_t startTime = SDL_GetPerformanceCounter();

        glClearColor(BLACK, 255);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        eHandler.pollEvents();
        vShader.renderObjects();
        SDL_GL_SwapWindow(window);
        
        uint64_t endTime = SDL_GetPerformanceCounter();

        dT = float(endTime - startTime) / SDL_GetPerformanceFrequency();
    }

    return 0;
}
