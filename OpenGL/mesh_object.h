// mesh_object.h
#pragma once

#include <GL/glew.h>
#include "glm/glm.hpp"

struct MeshObject {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLsizei vertexCount = 0;
    glm::mat4 modelMatrix = glm::mat4(1.0f);
    glm::vec3 diffuse = glm::vec3(0.6f);
    glm::vec3 specular = glm::vec3(0.0f);
    float phongExp = 32.0f;
    int useBlinnPhong = 0;
    int useGradient = 0;
    int useTexture = 0;
    GLuint textureID = 0;
    float reflectStrength = 0.0f;
    float emissive = 0.0f;
};