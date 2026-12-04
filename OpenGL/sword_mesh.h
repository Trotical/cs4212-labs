// sword_mesh.h
#pragma once

#include <vector>
#include "glm/glm.hpp"
#include "mesh_object.h"

struct MeshObject;

void appendSwordParts(
    std::vector<MeshObject>& outObjects,
    const glm::mat4& rootMatrix = glm::mat4(1.0f)
);
void appendForestGroundAndRock(
    std::vector<MeshObject>& outObjects,
    const glm::vec3& rockCenter,
    const glm::mat4& sceneTransform = glm::mat4(1.0f)
);