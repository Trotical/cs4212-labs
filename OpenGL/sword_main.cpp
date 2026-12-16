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
#include "textureLoader.h"
#include "bloom_pass.h"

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
    appendForestGroundAndRock(swordObjects, rockCenter, glm::mat4(1.0f));

    // Load textures after OpenGL context + GLEW are initialized
    GLuint texMossID  = loadTextureFromImage("moss.jpg");
    GLuint texRockID  = loadTextureFromImage("stone.jpg");
    GLuint texBarkID  = loadTextureFromImage("bark.jpg");
    GLuint texFloorID = loadTextureFromImage("ground.jpg");
    GLuint texSkyID   = loadTextureFromImage("sky.jpg");

    for (auto& obj : swordObjects) {
        if (obj.useTexture == 0) {
            continue;
        }

        if (obj.useGradient != 0) {
            if (texSkyID != 0) {
                obj.textureID = texSkyID;
            } else {
                obj.useTexture = 0;
            }
        } else if (obj.diffuse.g > obj.diffuse.r * 1.35f) {
            // Wide floor mesh vs. mossy rock cap / moss cushion
            GLuint chosen = (obj.modelMatrix[0][0] > 10.0f && texFloorID != 0) ? texFloorID : texMossID;
            if (chosen != 0) {
                obj.textureID = chosen;
            } else {
                obj.useTexture = 0;
            }
        } else if (obj.diffuse.r > obj.diffuse.b * 1.25f) {
            // Tree trunks
            if (texBarkID != 0) {
                obj.textureID = texBarkID;
            } else {
                obj.useTexture = 0;
            }
        } else {
            // Rock base & upper stone
            if (texRockID != 0) {
                obj.textureID = texRockID;
            } else {
                obj.useTexture = 0;
            }
        }
    }

    std::cout << "Sword loaded | Triangles: " << countSwordTriangles(swordObjects) << std::endl;

    sivelab::GLSLObject shader;
    shader.addShader("vertexShader_scene.glsl", sivelab::GLSLObject::VERTEX_SHADER);
    shader.addShader("fragmentShader_scene.glsl", sivelab::GLSLObject::FRAGMENT_SHADER);
    shader.createProgram();

    GLint projMatrixID       = shader.createUniform("projMatrix");
    GLint viewMatrixID       = shader.createUniform("viewMatrix");
    GLint modelMatrixID      = shader.createUniform("modelMatrix");
    GLint normalMatrixID     = shader.createUniform("normalMatrix");
    GLint light1PosID        = shader.createUniform("light1Pos");
    GLint light1IntensityID  = shader.createUniform("light1Intensity");
    GLint light2PosID        = shader.createUniform("light2Pos");
    GLint light2IntensityID  = shader.createUniform("light2Intensity");
    GLint camPosID           = shader.createUniform("camPosWorld");
    GLint diffuseColorID     = shader.createUniform("diffuseColor");
    GLint specularColorID    = shader.createUniform("specularColor");
    GLint phongExpID         = shader.createUniform("phongExp");
    GLint useBlinnPhongID    = shader.createUniform("useBlinnPhong");
    GLint useGradientID      = shader.createUniform("useGradient");
    GLint useTextureID       = shader.createUniform("useTexture");
    GLint texUnitID          = shader.createUniform("texUnit");
    GLint reflectStrengthID  = shader.createUniform("reflectStrength");
    GLint emissiveStrengthID = shader.createUniform("emissiveStrength");
    GLint fogColorID         = shader.createUniform("fogColor");
    GLint fogStartID         = shader.createUniform("fogStart");
    GLint fogEndID           = shader.createUniform("fogEnd");

    // Post-process bloom pipeline + shaders
    BloomPipeline bloom;

    sivelab::GLSLObject brightShader;
    brightShader.addShader("quad_vert.glsl", sivelab::GLSLObject::VERTEX_SHADER);
    brightShader.addShader("bright_frag.glsl", sivelab::GLSLObject::FRAGMENT_SHADER);
    brightShader.createProgram();
    GLint brightSceneTexID = brightShader.createUniform("sceneTex");
    GLint bloomThresholdID = brightShader.createUniform("bloomThreshold");

    sivelab::GLSLObject blurShader;
    blurShader.addShader("quad_vert.glsl", sivelab::GLSLObject::VERTEX_SHADER);
    blurShader.addShader("blur_frag.glsl", sivelab::GLSLObject::FRAGMENT_SHADER);
    blurShader.createProgram();
    GLint blurImageTexID = blurShader.createUniform("imageTex");
    GLint texelOffsetID  = blurShader.createUniform("texelOffset");

    sivelab::GLSLObject compositeShader;
    compositeShader.addShader("quad_vert.glsl", sivelab::GLSLObject::VERTEX_SHADER);
    compositeShader.addShader("bloom_composite_frag.glsl", sivelab::GLSLObject::FRAGMENT_SHADER);
    compositeShader.createProgram();
    GLint compSceneTexID  = compositeShader.createUniform("sceneTex");
    GLint compBloomTexID  = compositeShader.createUniform("bloomTex");
    GLint bloomStrengthID = compositeShader.createUniform("bloomStrength");

    // Diagonal shaft-of-light feel from upper-left/front-top across the sword & mossy rock
    glm::vec3 light1Pos(-10.5f, 8.5f, -6.0f);
    // Key light aligned with the sun direction, kept moderate so the sky doesn't over-brighten
glm::vec3 light1Intensity(0.68f, 0.74f, 0.82f);

// Front-angled light aimed toward the sword to bring out crossguard, studs, and pommel
glm::vec3 light2Pos(1.8f, 1.4f, 3.4f);
glm::vec3 light2Intensity(0.55f, 0.60f, 0.68f);

    glm::vec3 fogColor(0.14f, 0.23f, 0.22f);
    float fogStart = 7.0f;
    float fogEnd = 23.0f;

    const int blurIterations = 6; // 2 horizontal + 2 vertical passes
    const float bloomThreshold = 0.55f;
    const float bloomStrength = 0.85f;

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

        glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
        if (fbWidth == 0 || fbHeight == 0) {
            glfwPollEvents();
            continue;
        }
        bloom.resize(fbWidth, fbHeight);

        // --- PASS 1: Render 3D scene into offscreen sceneFBO ---
        glBindFramebuffer(GL_FRAMEBUFFER, bloom.sceneFBO);
        glViewport(0, 0, bloom.width, bloom.height);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glClearColor(fogColor.r, fogColor.g, fogColor.b, 1.0f);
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
        glUniform1i(texUnitID, 0);
        glUniform3fv(fogColorID, 1, glm::value_ptr(fogColor));
        glUniform1f(fogStartID, fogStart);
        glUniform1f(fogEndID, fogEnd);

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
            glUniform1f(emissiveStrengthID, obj.emissive);

            int boundTex = (obj.useTexture != 0 && obj.textureID != 0) ? 1 : 0;
            glUniform1i(useTextureID, boundTex);
            if (boundTex) {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, obj.textureID);
            } else {
                glBindTexture(GL_TEXTURE_2D, 0);
            }

            glBindVertexArray(obj.vao);
            glDrawArrays(GL_TRIANGLES, 0, obj.vertexCount);
        }

        glBindTexture(GL_TEXTURE_2D, 0);
        glBindVertexArray(0);

        // --- PASS 2: Bright-pass extract into blurFBO[0] ---
        glDisable(GL_DEPTH_TEST);
        glBindFramebuffer(GL_FRAMEBUFFER, bloom.blurFBO[0]);
        glViewport(0, 0, bloom.blurWidth, bloom.blurHeight);
        glClear(GL_COLOR_BUFFER_BIT);

        brightShader.activate();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, bloom.sceneColorTex);
        glUniform1i(brightSceneTexID, 0);
        glUniform1f(bloomThresholdID, bloomThreshold);
        bloom.drawQuad();

        // --- PASS 3: Separable ping-pong blur ---
        bool horizontal = true;
        GLuint inputTex = bloom.blurColorTex[0];

        blurShader.activate();
        glUniform1i(blurImageTexID, 0);
        for (int i = 0; i < blurIterations; ++i) {
            int targetIdx = horizontal ? 1 : 0;
            glBindFramebuffer(GL_FRAMEBUFFER, bloom.blurFBO[targetIdx]);
            glViewport(0, 0, bloom.blurWidth, bloom.blurHeight);
            glClear(GL_COLOR_BUFFER_BIT);

            glm::vec2 offset = horizontal
                ? glm::vec2(1.0f / static_cast<float>(bloom.blurWidth), 0.0f)
                : glm::vec2(0.0f, 1.0f / static_cast<float>(bloom.blurHeight));
            glUniform2fv(texelOffsetID, 1, glm::value_ptr(offset));

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, inputTex);
            bloom.drawQuad();

            inputTex = bloom.blurColorTex[targetIdx];
            horizontal = !horizontal;
        }

        // --- PASS 4: Composite sharp scene + bloom halo onto default screen ---
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, fbWidth, fbHeight);
        glClear(GL_COLOR_BUFFER_BIT);

        compositeShader.activate();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, bloom.sceneColorTex);
        glUniform1i(compSceneTexID, 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, inputTex);
        glUniform1i(compBloomTexID, 1);

        glUniform1f(bloomStrengthID, bloomStrength);
        bloom.drawQuad();

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glEnable(GL_DEPTH_TEST);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    bloom.cleanup();
    glfwTerminate();
    return 0;
}