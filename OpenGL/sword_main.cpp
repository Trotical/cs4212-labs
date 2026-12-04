// sword_main.cpp
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#define GLM_FORCE_RADIANS
#include "glm/glm.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/type_ptr.hpp"

#include "GLSL.h"
#include "camera.h"
#include "mesh_object.h"
#include "sword_mesh.h"

static size_t countSwordTriangles(const std::vector<MeshObject>& objs) {
    size_t totalVerts = 0;
    for (const auto& obj : objs) {
        totalVerts += static_cast<size_t>(obj.vertexCount);
    }
    return totalVerts / 3;
}

int main(void) {
    if (!glfwInit()) {
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

    int winWidth = 1000;
    float aspectRatio = 1.0f;
    int winHeight = static_cast<int>(winWidth / aspectRatio);

    GLFWwindow* window = glfwCreateWindow(winWidth, winHeight, "Sword Model Viewer", NULL, NULL);
    if (!window) {
        std::cerr << "GLFW did not create a window!" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cerr << "GLEW Error! glewInit failed, exiting." << std::endl;
        glfwTerminate();
        return -1;
    }

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    int fbWidth = 0;
    int fbHeight = 0;
    glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
    glViewport(0, 0, fbWidth, fbHeight);

    float nearPlane = 0.1f;
    float farPlane = 100.0f;

    PerspectiveCamera cam;
    cam.origin = glm::vec3(0.0f, 0.2f, 4.5f);
    cam.viewDir = glm::normalize(glm::vec3(0.0f, -0.05f, -1.0f));
    cam.upDir = glm::vec3(0.0f, 1.0f, 0.0f);
    cam.focal_length = 0.5f;
    cam.plane_width = 0.5f;

    glm::vec3 initOrigin = cam.origin;
    glm::vec3 initViewDir = cam.viewDir;
    float yaw = std::atan2(cam.viewDir.z, cam.viewDir.x);
    float pitch = std::asin(glm::clamp(cam.viewDir.y, -1.0f, 1.0f));

    glm::mat4 M_proj = cam.getPerspectiveMatrix(aspectRatio, nearPlane, farPlane);

    // Position and tilt the sword so the blade, guard, and pommel sit clearly in view
    glm::mat4 swordRoot =
        glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.45f, -1.2f)) *
        glm::rotate(glm::mat4(1.0f), glm::radians(-28.0f), glm::vec3(0.0f, 0.0f, 1.0f));

    std::vector<MeshObject> swordObjects;
    appendSwordParts(swordObjects, swordRoot);

    glm::vec3 rockCenter(-0.50f, -2.35f, -1.2f);
    appendForestGroundAndRock(swordObjects, rockCenter);

    std::cout << "Sword loaded | Triangles: " << countSwordTriangles(swordObjects) << std::endl;

    sivelab::GLSLObject shader;
    shader.addShader("vertexShader_scene.glsl", sivelab::GLSLObject::VERTEX_SHADER);
    shader.addShader("fragmentShader_scene.glsl", sivelab::GLSLObject::FRAGMENT_SHADER);
    shader.createProgram();

    GLint projMatrixID      = shader.createUniform("projMatrix");
    GLint viewMatrixID      = shader.createUniform("viewMatrix");
    GLint modelMatrixID     = shader.createUniform("modelMatrix");
    GLint normalMatrixID    = shader.createUniform("normalMatrix");
    GLint light1PosID       = shader.createUniform("light1Pos");
    GLint light1IntensityID = shader.createUniform("light1Intensity");
    GLint light2PosID       = shader.createUniform("light2Pos");
    GLint light2IntensityID = shader.createUniform("light2Intensity");
    GLint camPosID          = shader.createUniform("camPosWorld");
    GLint diffuseColorID    = shader.createUniform("diffuseColor");
    GLint specularColorID   = shader.createUniform("specularColor");
    GLint phongExpID        = shader.createUniform("phongExp");
    GLint useBlinnPhongID   = shader.createUniform("useBlinnPhong");
    GLint useGradientID     = shader.createUniform("useGradient");
    GLint reflectStrengthID = shader.createUniform("reflectStrength");

    glm::vec3 light1Pos(4.0f, 6.0f, 5.0f);
    glm::vec3 light1Intensity(1.0f, 1.0f, 1.0f);
    glm::vec3 light2Pos(-5.0f, 3.0f, 3.0f);
    glm::vec3 light2Intensity(0.45f, 0.45f, 0.5f);

    double lastTime = glfwGetTime();

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = static_cast<float>(now - lastTime);
        lastTime = now;

        if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS) {
            cam.origin = initOrigin;
            cam.viewDir = initViewDir;
            yaw = std::atan2(cam.viewDir.z, cam.viewDir.x);
            pitch = std::asin(glm::clamp(cam.viewDir.y, -1.0f, 1.0f));
        }

        float moveSpeed = 3.5f * dt;
        glm::vec3 forwardXZ = glm::normalize(glm::vec3(cam.viewDir.x, 0.0f, cam.viewDir.z));
        if (glm::length(forwardXZ) < 1e-5f) {
            forwardXZ = glm::vec3(0.0f, 0.0f, -1.0f);
        }
        glm::vec3 rightXZ = glm::normalize(glm::cross(forwardXZ, cam.upDir));

        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
            cam.origin += forwardXZ * moveSpeed;
        }
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
            cam.origin -= forwardXZ * moveSpeed;
        }
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
            cam.origin -= rightXZ * moveSpeed;
        }
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
            cam.origin += rightXZ * moveSpeed;
        }

        if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) {
            cam.origin += cam.upDir * moveSpeed;
        }
        if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) {
            cam.origin -= cam.upDir * moveSpeed;
        }

        float turnSpeed = 1.8f * dt;
        if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) {
            yaw -= turnSpeed;
        }
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) {
            yaw += turnSpeed;
        }

        if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) {
            pitch += turnSpeed;
            pitch = glm::clamp(pitch, -1.5f, 1.5f);
        }
        if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) {
            pitch -= turnSpeed;
            pitch = glm::clamp(pitch, -1.5f, 1.5f);
        }

        cam.viewDir = glm::normalize(glm::vec3(
            std::cos(pitch) * std::cos(yaw),
            std::sin(pitch),
            std::cos(pitch) * std::sin(yaw)
        ));

        glClearColor(0.16f, 0.18f, 0.22f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 M_view = cam.getViewMatrix();

        shader.activate();
        glUniformMatrix4fv(projMatrixID, 1, GL_FALSE, glm::value_ptr(M_proj));
        glUniformMatrix4fv(viewMatrixID, 1, GL_FALSE, glm::value_ptr(M_view));
        glUniform3fv(light1PosID, 1, glm::value_ptr(light1Pos));
        glUniform3fv(light1IntensityID, 1, glm::value_ptr(light1Intensity));
        glUniform3fv(light2PosID, 1, glm::value_ptr(light2Pos));
        glUniform3fv(light2IntensityID, 1, glm::value_ptr(light2Intensity));
        glUniform3fv(camPosID, 1, glm::value_ptr(cam.origin));

        for (const auto& obj : swordObjects) {
            glm::mat4 normalMatrix = glm::transpose(glm::inverse(obj.modelMatrix));
            glUniformMatrix4fv(modelMatrixID, 1, GL_FALSE, glm::value_ptr(obj.modelMatrix));
            glUniformMatrix4fv(normalMatrixID, 1, GL_FALSE, glm::value_ptr(normalMatrix));
            glUniform3fv(diffuseColorID, 1, glm::value_ptr(obj.diffuse));
            glUniform3fv(specularColorID, 1, glm::value_ptr(obj.specular));
            glUniform1f(phongExpID, obj.phongExp);
            glUniform1i(useBlinnPhongID, obj.useBlinnPhong);
            glUniform1i(useGradientID, obj.useGradient);
            glUniform1f(reflectStrengthID, obj.reflectStrength);

            glBindVertexArray(obj.vao);
            glDrawArrays(GL_TRIANGLES, 0, obj.vertexCount);
        }

        glBindVertexArray(0);
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}