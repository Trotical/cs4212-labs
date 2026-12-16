// sword_mesh.cpp
#include "sword_mesh.h"

#include <cmath>
#include <GL/glew.h>
#include "glm/gtc/matrix_transform.hpp"

namespace {

void pushVert(
    std::vector<float>& buf,
    const glm::vec3& p,
    const glm::vec3& n,
    const glm::vec2& uv = glm::vec2(0.0f, 0.0f)
) {
    buf.push_back(p.x);
    buf.push_back(p.y);
    buf.push_back(p.z);
    buf.push_back(n.x);
    buf.push_back(n.y);
    buf.push_back(n.z);
    buf.push_back(uv.x);
    buf.push_back(uv.y);
}

void pushTri(
    std::vector<float>& buf,
    const glm::vec3& a,
    const glm::vec3& b,
    const glm::vec3& c,
    const glm::vec2& uva = glm::vec2(0.0f),
    const glm::vec2& uvb = glm::vec2(1.0f, 0.0f),
    const glm::vec2& uvc = glm::vec2(0.5f, 1.0f)
) {
    glm::vec3 n = glm::cross(b - a, c - a);
    if (glm::length(n) < 1e-6f) return;
    n = glm::normalize(n);
    pushVert(buf, a, n, uva);
    pushVert(buf, b, n, uvb);
    pushVert(buf, c, n, uvc);
}

// Planar/tiled UV mapping for a quad so larger surfaces repeat textures cleanly
void pushTiledQuad(
    std::vector<float>& buf,
    const glm::vec3& a,
    const glm::vec3& b,
    const glm::vec3& c,
    const glm::vec3& d,
    float uvScale = 1.0f
) {
    glm::vec3 n = glm::cross(b - a, c - a);
    if (glm::length(n) < 1e-6f) return;
    n = glm::normalize(n);

    glm::vec3 absN = glm::abs(n);
    auto makeUV = [&](const glm::vec3& p) -> glm::vec2 {
        if (absN.y >= absN.x && absN.y >= absN.z) {
            return glm::vec2(p.x, p.z) * uvScale;
        } else if (absN.x >= absN.z) {
            return glm::vec2(p.z, p.y) * uvScale;
        } else {
            return glm::vec2(p.x, p.y) * uvScale;
        }
    };

    glm::vec2 uva = makeUV(a);
    glm::vec2 uvb = makeUV(b);
    glm::vec2 uvc = makeUV(c);
    glm::vec2 uvd = makeUV(d);

    pushTri(buf, a, b, c, uva, uvb, uvc);
    pushTri(buf, a, c, d, uva, uvc, uvd);
}

std::vector<float> makeBoxBuffer(const glm::vec3& lo, const glm::vec3& hi, float uvScale = 1.0f) {
    std::vector<float> buf;
    buf.reserve(36 * 8);

    // +Z (front)
    pushTiledQuad(buf, {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}, uvScale);
    // -Z (back)
    pushTiledQuad(buf, {hi.x, lo.y, lo.z}, {lo.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, uvScale);
    // +X (right)
    pushTiledQuad(buf, {hi.x, lo.y, hi.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, uvScale);
    // -X (left)
    pushTiledQuad(buf, {lo.x, lo.y, lo.z}, {lo.x, lo.y, hi.z}, {lo.x, hi.y, hi.z}, {lo.x, hi.y, lo.z}, uvScale);
    // +Y (top)
    pushTiledQuad(buf, {lo.x, hi.y, hi.z}, {hi.x, hi.y, hi.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z}, uvScale);
    // -Y (bottom)
    pushTiledQuad(buf, {lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z}, uvScale);

    return buf;
}

std::vector<float> makePointedBladeBuffer(
    float yBottom,
    float yTop,
    float halfWBottom,
    float halfWTop,
    float halfT,
    float tipLength = 0.52f
) {
    std::vector<float> buf;
    buf.reserve(54 * 8);

    float yBodyBottom = yBottom + tipLength;

    glm::vec3 t0L(-halfWTop,    yTop,        halfT), t0R(halfWTop,    yTop,        halfT);
    glm::vec3 b0L(-halfWBottom, yBodyBottom, halfT), b0R(halfWBottom, yBodyBottom, halfT);

    glm::vec3 t1L(-halfWTop,    yTop,        -halfT), t1R(halfWTop,    yTop,        -halfT);
    glm::vec3 b1L(-halfWBottom, yBodyBottom, -halfT), b1R(halfWBottom, yBodyBottom, -halfT);

    pushTiledQuad(buf, b0L, b0R, t0R, t0L, 1.0f);
    pushTiledQuad(buf, b1R, b1L, t1L, t1R, 1.0f);
    pushTiledQuad(buf, b1L, b0L, t0L, t1L, 1.0f);
    pushTiledQuad(buf, b0R, b1R, t1R, t0R, 1.0f);

    glm::vec3 tip(0.0f, yBottom, 0.0f);
    pushTri(buf, b0L, tip, b0R);
    pushTri(buf, b1R, tip, b1L);
    pushTri(buf, b1L, tip, b0L);
    pushTri(buf, b0R, tip, b1R);

    return buf;
}

// Inward-facing sky sphere so camera sees vertical gradient + horizon from inside
std::vector<float> makeSkyDomeBuffer(float radius = 55.0f, int stacks = 18, int sectors = 36) {
    std::vector<float> buf;
    buf.reserve(static_cast<size_t>(stacks) * sectors * 6 * 8);

    const float pi = 3.14159265359f;
    for (int i = 0; i < stacks; ++i) {
        float v0 = static_cast<float>(i) / stacks;
        float v1 = static_cast<float>(i + 1) / stacks;
        float phi0 = (v0 - 0.5f) * pi;
        float phi1 = (v1 - 0.5f) * pi;

        for (int j = 0; j < sectors; ++j) {
            float u0 = static_cast<float>(j) / sectors;
            float u1 = static_cast<float>(j + 1) / sectors;
            float theta0 = u0 * 2.0f * pi;
            float theta1 = u1 * 2.0f * pi;

            auto spherePt = [&](float phi, float theta) {
                return glm::vec3(
                    radius * std::cos(phi) * std::cos(theta),
                    radius * std::sin(phi),
                    radius * std::cos(phi) * std::sin(theta)
                );
            };

            glm::vec3 p00 = spherePt(phi0, theta0);
            glm::vec3 p10 = spherePt(phi0, theta1);
            glm::vec3 p11 = spherePt(phi1, theta1);
            glm::vec3 p01 = spherePt(phi1, theta0);

            // Inward normals for sky dome interior rendering
            glm::vec3 n00 = -glm::normalize(p00);
            glm::vec3 n10 = -glm::normalize(p10);
            glm::vec3 n11 = -glm::normalize(p11);
            glm::vec3 n01 = -glm::normalize(p01);

            auto emit = [&](const glm::vec3& p, const glm::vec3& n, float u, float v) {
                pushVert(buf, p, n, glm::vec2(u, v));
            };

            emit(p00, n00, u0, v0);
            emit(p11, n11, u1, v1);
            emit(p10, n10, u1, v0);

            emit(p00, n00, u0, v0);
            emit(p01, n01, u0, v1);
            emit(p11, n11, u1, v1);
        }
    }
    return buf;
}

MeshObject uploadSwordMesh(const std::vector<float>& buf) {
    MeshObject mesh;
    mesh.vertexCount = static_cast<GLsizei>(buf.size() / 8);

    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);

    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(buf.size() * sizeof(float)),
        buf.data(),
        GL_STATIC_DRAW
    );

    const GLsizei stride = 8 * sizeof(GLfloat);

    // location 0: position
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);

    // location 1: normal
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(GLfloat)));

    // location 2: texCoord (u, v)
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(GLfloat)));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return mesh;
}

MeshObject makeStyledPart(
    const std::vector<float>& buf,
    const glm::mat4& transform,
    const glm::vec3& diffuse,
    const glm::vec3& specular = glm::vec3(0.88f, 0.92f, 1.00f),
    float phongExp = 180.0f
) {
    MeshObject obj = uploadSwordMesh(buf);
    obj.modelMatrix = transform;
    obj.diffuse = diffuse;
    obj.specular = specular;
    obj.phongExp = phongExp;
    obj.useBlinnPhong = 1;
    return obj;
}

void appendCanopyCluster(
    std::vector<MeshObject>& outObjects,
    const glm::mat4& baseTransform,
    const glm::vec3& center,
    float scaleXZ,
    float scaleY,
    const glm::vec3& foliageColor
) {
    glm::mat4 mat =
        baseTransform *
        glm::translate(glm::mat4(1.0f), center) *
        glm::scale(glm::mat4(1.0f), glm::vec3(scaleXZ, scaleY, scaleXZ));

    MeshObject canopy = uploadSwordMesh(makeBoxBuffer({-0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}, 1.2f));
    canopy.modelMatrix = mat;
    canopy.diffuse = foliageColor;
    canopy.specular = glm::vec3(0.08f, 0.12f, 0.07f);
    canopy.phongExp = 18.0f;
    canopy.useBlinnPhong = 1;
    canopy.useTexture = 0;
    outObjects.push_back(canopy);
}

} // namespace

void appendSwordParts(std::vector<MeshObject>& outObjects, const glm::mat4& rootMatrix) {
    // 1. Blade pointing along -Y with a shimmery metallic central fuller strip
    MeshObject blade = makeStyledPart(
        makePointedBladeBuffer(-3.05f, 0.0f, 0.19f, 0.34f, 0.045f, 0.55f),
        rootMatrix,
        glm::vec3(0.32f, 0.54f, 0.92f),
        glm::vec3(0.98f, 0.98f, 1.0f),
        128.0f
    );
    blade.emissive = 1.4f;
    outObjects.push_back(blade);

    outObjects.push_back(makeStyledPart(
        makeBoxBuffer({-0.05f, -2.45f, -0.055f}, {0.05f, -0.02f, 0.055f}),
        rootMatrix,
        glm::vec3(0.30f, 0.34f, 0.40f),
        glm::vec3(0.96f, 0.98f, 1.00f),
        220.0f
    ));

    // 2. Ornate central crossguard housing + 3x3 grid studs on front and back
    // Central fuller strip: bright cool grey metallic strip
    outObjects.push_back(makeStyledPart(
        makeBoxBuffer({-0.05f, -2.45f, -0.055f}, {0.05f, -0.02f, 0.055f}),
        rootMatrix,
        glm::vec3(0.55f, 0.59f, 0.65f),
        glm::vec3(0.96f, 0.98f, 1.00f),
        220.0f
    ));

    // 2. Ornate central crossguard housing + 3x3 grid studs on front and back
    outObjects.push_back(makeStyledPart(
        makeBoxBuffer({-0.42f, -0.22f, -0.15f}, {0.42f, 0.24f, 0.15f}),
        rootMatrix,
        glm::vec3(0.45f, 0.49f, 0.55f),
        glm::vec3(0.86f, 0.90f, 0.98f),
        175.0f
    ));

    const float gridOffsets[3] = {-0.23f, 0.0f, 0.23f};
    for (int gx = 0; gx < 3; ++gx) {
        for (int gy = 0; gy < 3; ++gy) {
            bool isCenter = (gx == 1 && gy == 1);
            float halfSize = isCenter ? 0.065f : 0.055f;
            float zProtrude = isCenter ? 0.025f : 0.045f;

            glm::vec3 pos(gridOffsets[gx], gridOffsets[gy] + 0.01f, 0.0f);
            glm::mat4 studMat = rootMatrix * glm::translate(glm::mat4(1.0f), pos);

            glm::vec3 studDiff = isCenter
                ? glm::vec3(0.36f, 0.40f, 0.46f)
                : glm::vec3(0.58f, 0.62f, 0.68f);
            glm::vec3 studSpec = isCenter
                ? glm::vec3(0.80f, 0.86f, 0.96f)
                : glm::vec3(0.96f, 0.98f, 1.00f);
            float studShininess = isCenter ? 165.0f : 225.0f;

            outObjects.push_back(makeStyledPart(
                makeBoxBuffer({-halfSize, -halfSize, 0.14f}, {halfSize, halfSize, 0.14f + zProtrude}),
                studMat,
                studDiff,
                studSpec,
                studShininess
            ));
            outObjects.push_back(makeStyledPart(
                makeBoxBuffer({-halfSize, -halfSize, -0.14f - zProtrude}, {halfSize, halfSize, -0.14f}),
                studMat,
                studDiff,
                studSpec,
                studShininess
            ));
        }
    }

    // 3. Symmetrical feathered / ribbed wing guards
    const int numRibs = 4;
    for (int i = 0; i < 2; ++i) {
        float dir = (i == 0) ? -1.0f : 1.0f;

        for (int r = 0; r < numRibs; ++r) {
            float t = static_cast<float>(r) / static_cast<float>(numRibs - 1);
            float ribLen = 0.70f - 0.12f * t;
            float ribHalfH = 0.032f;
            float ribHalfZ = 0.065f - 0.012f * t;

            float baseSweep = glm::radians(24.0f + 10.0f * t);
            float zAngle = -dir * baseSweep;
            float yFanAngle = dir * glm::radians((t - 0.45f) * 14.0f);

            glm::vec3 anchor(
                dir * (0.36f + 0.03f * t),
                0.08f - 0.13f * t,
                (t - 0.45f) * 0.04f
            );

            glm::mat4 wingMat =
                rootMatrix *
                glm::translate(glm::mat4(1.0f), anchor) *
                glm::rotate(glm::mat4(1.0f), zAngle, glm::vec3(0.0f, 0.0f, 1.0f)) *
                glm::rotate(glm::mat4(1.0f), yFanAngle, glm::vec3(0.0f, 1.0f, 0.0f));

            std::vector<float> ribBuf = (dir < 0.0f)
                ? makeBoxBuffer({-ribLen, -ribHalfH, -ribHalfZ}, {0.0f, ribHalfH, ribHalfZ})
                : makeBoxBuffer({0.0f, -ribHalfH, -ribHalfZ}, {ribLen, ribHalfH, ribHalfZ});

            // Inside the wing rib loop:
            glm::vec3 ribColor = glm::mix(
                glm::vec3(0.54f, 0.58f, 0.64f),
                glm::vec3(0.42f, 0.46f, 0.52f),
                t
            );

            outObjects.push_back(makeStyledPart(
                ribBuf,
                wingMat,
                ribColor,
                glm::vec3(0.90f, 0.94f, 1.00f),
                195.0f
            ));
        }
    }

    // 4. Grip collar + leather-toned grip
    // Grip collar:
    outObjects.push_back(makeStyledPart(
        makeBoxBuffer({-0.14f, 0.24f, -0.14f}, {0.14f, 0.34f, 0.14f}),
        rootMatrix,
        glm::vec3(0.48f, 0.52f, 0.58f),
        glm::vec3(0.88f, 0.92f, 1.00f),
        185.0f
    ));

    outObjects.push_back(makeStyledPart(
        makeBoxBuffer({-0.085f, 0.34f, -0.085f}, {0.085f, 1.06f, 0.085f}),
        rootMatrix,
        glm::vec3(0.48f, 0.25f, 0.16f),
        glm::vec3(0.25f, 0.22f, 0.2f),
        20.0f
    ));

    // 5. Multi-tiered flared pommel + finial tip
    const float pommelY[4][2] = {
        {1.06f, 1.18f},
        {1.18f, 1.32f},
        {1.32f, 1.44f},
        {1.44f, 1.58f}
    };
    const float pommelRadii[4] = {0.17f, 0.12f, 0.14f, 0.065f};

    // Pommel tiers:
    for (int i = 0; i < 4; ++i) {
        float r = pommelRadii[i];
        outObjects.push_back(makeStyledPart(
            makeBoxBuffer({-r, pommelY[i][0], -r}, {r, pommelY[i][1], r}),
            rootMatrix,
            glm::vec3(0.50f, 0.54f, 0.60f),
            glm::vec3(0.92f, 0.96f, 1.00f),
            195.0f
        ));
    }
}


void appendForestGroundAndRock(
    std::vector<MeshObject>& outObjects,
    const glm::vec3& rockCenter,
    const glm::mat4& sceneTransform
) {
    auto addPart = [&](const std::vector<float>& buf,
                       const glm::mat4& localMat,
                       const glm::vec3& diff,
                       const glm::vec3& spec,
                       float shininess,
                       int textured = 0) {
        MeshObject obj = uploadSwordMesh(buf);
        obj.modelMatrix = sceneTransform * localMat;
        obj.diffuse = diff;
        obj.specular = spec;
        obj.phongExp = shininess;
        obj.useBlinnPhong = 1;
        obj.useTexture = textured;
        outObjects.push_back(obj);
    };

    // 0. Sky dome (uses useGradient flag for vertical sky shader; unlit by Blinn-Phong)
    MeshObject skyDome = uploadSwordMesh(makeSkyDomeBuffer(55.0f, 18, 36));
    skyDome.modelMatrix = glm::translate(glm::mat4(1.0f), rockCenter);
    skyDome.useBlinnPhong = 0;
    skyDome.useGradient = 1;
    skyDome.useTexture = 0;
    outObjects.push_back(skyDome);

    // 1. Tiled forest floor base
    addPart(
        makeBoxBuffer({-28.0f, -0.4f, -28.0f}, {28.0f, 0.0f, 28.0f}, 0.65f),
        glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, rockCenter.y - 1.1f, 0.0f)),
        glm::vec3(0.11f, 0.20f, 0.10f),
        glm::vec3(0.06f, 0.09f, 0.05f),
        12.0f,
        1
    );

    // 2. Stepped rock outcrop + layered mossy cap where the sword is embedded
    glm::mat4 rockBase = glm::translate(glm::mat4(1.0f), rockCenter);

    // Lower wide stone base
    addPart(
        makeBoxBuffer({-2.25f, -3.15f, -1.75f}, {2.05f, -0.45f, 2.25f}, 1.35f),
        rockBase * glm::rotate(glm::mat4(1.0f), glm::radians(6.0f), glm::vec3(0.0f, 1.0f, 0.0f)),
        glm::vec3(0.20f, 0.22f, 0.25f),
        glm::vec3(0.28f, 0.30f, 0.34f),
        28.0f,
        1
    );

    // Upper stepped rock core
    addPart(
        makeBoxBuffer({-1.65f, -0.55f, -1.30f}, {1.45f, 0.72f, 1.65f}, 1.50f),
        rockBase *
        glm::translate(glm::mat4(1.0f), glm::vec3(-0.10f, 0.0f, 0.08f)) *
        glm::rotate(glm::mat4(1.0f), glm::radians(-9.0f), glm::vec3(0.0f, 1.0f, 0.0f)),
        glm::vec3(0.27f, 0.29f, 0.33f),
        glm::vec3(0.36f, 0.38f, 0.42f),
        36.0f,
        1
    );

    // Main mossy cap across the top of the outcrop
    addPart(
        makeBoxBuffer({-1.55f, 0.66f, -1.20f}, {1.38f, 0.96f, 1.52f}, 1.65f),
        rockBase *
        glm::translate(glm::mat4(1.0f), glm::vec3(-0.10f, 0.0f, 0.08f)) *
        glm::rotate(glm::mat4(1.0f), glm::radians(-9.0f), glm::vec3(0.0f, 1.0f, 0.0f)),
        glm::vec3(0.22f, 0.44f, 0.14f),
        glm::vec3(0.12f, 0.18f, 0.08f),
        16.0f,
        1
    );

    // 3. Scattered stones around the rock pedestal (grounded at floor height rockCenter.y - 1.1f)
    struct StoneSpec {
        glm::vec3 offset;
        glm::vec3 halfExtents;
        float yawDeg;
        glm::vec3 tint;
    };

    const StoneSpec stones[] = {
        { {-2.55f, -1.10f,  1.35f}, {0.42f, 0.26f, 0.36f},  19.0f, {0.21f, 0.23f, 0.26f} },
        { {-2.15f, -1.10f,  2.25f}, {0.30f, 0.19f, 0.28f}, -28.0f, {0.19f, 0.21f, 0.24f} },
        { { 2.35f, -1.10f,  1.50f}, {0.46f, 0.28f, 0.38f}, -16.0f, {0.22f, 0.24f, 0.27f} },
        { { 2.75f, -1.10f,  0.45f}, {0.34f, 0.22f, 0.30f},  34.0f, {0.18f, 0.20f, 0.23f} },
        { {-2.60f, -1.10f, -0.85f}, {0.38f, 0.24f, 0.34f},  11.0f, {0.20f, 0.22f, 0.25f} },
        { { 1.45f, -1.10f,  2.55f}, {0.32f, 0.18f, 0.26f},  25.0f, {0.19f, 0.21f, 0.24f} }
    };

    for (const auto& s : stones) {
        glm::mat4 stoneMat =
            glm::translate(glm::mat4(1.0f), rockCenter + s.offset) *
            glm::rotate(glm::mat4(1.0f), glm::radians(s.yawDeg), glm::vec3(0.0f, 1.0f, 0.0f));

        addPart(
            makeBoxBuffer(-s.halfExtents, s.halfExtents, 1.6f),
            stoneMat,
            s.tint,
            glm::vec3(0.24f, 0.26f, 0.30f),
            24.0f,
            1
        );
    }

    // 4. Low foliage tufts / shrubs near the rock base and around select trunks
    struct ShrubSpec {
        glm::vec3 offset;
        glm::vec3 scale;
        float yawDeg;
        glm::vec3 color;
    };

    const ShrubSpec shrubs[] = {
        { {-1.85f, -0.92f,  1.85f}, {0.68f, 0.34f, 0.62f},  15.0f, {0.10f, 0.24f, 0.08f} },
        { { 1.95f, -0.92f,  1.95f}, {0.74f, 0.38f, 0.66f}, -22.0f, {0.11f, 0.26f, 0.09f} },
        { {-2.45f, -0.92f,  0.25f}, {0.62f, 0.32f, 0.58f},  38.0f, {0.09f, 0.22f, 0.08f} },
        { { 2.50f, -0.92f, -0.65f}, {0.66f, 0.36f, 0.60f}, -14.0f, {0.10f, 0.25f, 0.09f} },
        { {-4.60f, -0.92f, -4.55f}, {0.85f, 0.42f, 0.75f},  20.0f, {0.09f, 0.21f, 0.08f} },
        { { 4.90f, -0.92f, -4.15f}, {0.82f, 0.40f, 0.72f}, -27.0f, {0.10f, 0.23f, 0.08f} }
    };

    for (const auto& sh : shrubs) {
        glm::mat4 baseShrub =
            glm::translate(glm::mat4(1.0f), rockCenter + sh.offset) *
            glm::rotate(glm::mat4(1.0f), glm::radians(sh.yawDeg), glm::vec3(0.0f, 1.0f, 0.0f));

        addPart(
            makeBoxBuffer(
                glm::vec3(-0.5f, -0.5f, -0.5f) * sh.scale,
                glm::vec3(0.5f, 0.5f, 0.5f) * sh.scale,
                1.4f
            ),
            baseShrub,
            sh.color,
            glm::vec3(0.06f, 0.10f, 0.05f),
            14.0f,
            0
        );

        // Smaller overlapping leaf tuft on top for a fuller cluster silhouette
        glm::mat4 topTuft =
            baseShrub *
            glm::translate(glm::mat4(1.0f), glm::vec3(0.08f * sh.scale.x, 0.22f * sh.scale.y, -0.05f * sh.scale.z)) *
            glm::rotate(glm::mat4(1.0f), glm::radians(26.0f), glm::vec3(0.0f, 1.0f, 0.0f));

        addPart(
            makeBoxBuffer(
                glm::vec3(-0.36f, -0.32f, -0.36f) * sh.scale,
                glm::vec3(0.36f, 0.32f, 0.36f) * sh.scale,
                1.4f
            ),
            topTuft,
            sh.color * 1.15f,
            glm::vec3(0.06f, 0.10f, 0.05f),
            14.0f,
            0
        );
    }

    // 5. Multi-depth forest trees (midground flankers + deeper background layer for stronger depth)
    struct TreeSpec {
        glm::vec3 pos;
        float radius;
        float height;
        glm::vec3 barkTint;
        glm::vec3 leafTint;
    };

    const TreeSpec trees[] = {
        // Midground left & right framing trees
        { {-4.6f, -1.1f, -5.2f}, 0.36f, 6.4f, {0.14f, 0.10f, 0.07f}, {0.14f, 0.32f, 0.12f} },
        { { 4.9f, -1.1f, -4.8f}, 0.34f, 6.0f, {0.15f, 0.11f, 0.08f}, {0.17f, 0.35f, 0.14f} },
        { {-7.6f, -1.1f, -2.8f}, 0.32f, 5.7f, {0.12f, 0.09f, 0.06f}, {0.11f, 0.26f, 0.10f} },
        { { 7.8f, -1.1f, -2.4f}, 0.33f, 5.9f, {0.12f, 0.09f, 0.07f}, {0.12f, 0.28f, 0.11f} },

        // Deeper background trees for stronger aerial perspective & fog contrast
        { {-2.1f, -1.1f, -8.6f}, 0.44f, 7.6f, {0.10f, 0.07f, 0.05f}, {0.10f, 0.25f, 0.11f} },
        { { 1.8f, -1.1f, -9.2f}, 0.42f, 7.4f, {0.11f, 0.08f, 0.06f}, {0.12f, 0.27f, 0.12f} },
        { {-6.2f, -1.1f, -10.5f}, 0.46f, 8.0f, {0.09f, 0.07f, 0.05f}, {0.09f, 0.22f, 0.10f} },
        { { 6.0f, -1.1f, -10.0f}, 0.45f, 7.8f, {0.10f, 0.07f, 0.05f}, {0.10f, 0.24f, 0.11f} }
    };

    for (size_t idx = 0; idx < sizeof(trees) / sizeof(trees[0]); ++idx) {
        const auto& t = trees[idx];
        glm::mat4 trunkMat = glm::translate(
            glm::mat4(1.0f),
            glm::vec3(t.pos.x, rockCenter.y + t.pos.y, t.pos.z)
        );
        addPart(
            makeBoxBuffer({-t.radius, 0.0f, -t.radius}, {t.radius, t.height, t.radius}, 0.90f),
            trunkMat,
            t.barkTint,
            glm::vec3(0.06f, 0.06f, 0.06f),
            10.0f,
            1
        );

        float sway = (idx % 2 == 0) ? 1.0f : -1.0f;

        // Layered stylized canopy clusters near top of trunk
        appendCanopyCluster(
            outObjects,
            trunkMat,
            glm::vec3(sway * t.radius * 0.4f, t.height * 0.80f, 0.0f),
            t.radius * 5.4f,
            1.45f,
            t.leafTint * 0.88f
        );
        appendCanopyCluster(
            outObjects,
            trunkMat,
            glm::vec3(-sway * t.radius * 1.5f, t.height * 0.95f, t.radius * 0.65f),
            t.radius * 4.2f,
            1.20f,
            t.leafTint * 1.15f
        );
        appendCanopyCluster(
            outObjects,
            trunkMat,
            glm::vec3(sway * t.radius * 1.6f, t.height * 0.88f, -t.radius * 0.55f),
            t.radius * 3.9f,
            1.15f,
            t.leafTint * 0.82f
        );
    }
}