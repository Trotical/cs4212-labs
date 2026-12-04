// sword_mesh.cpp
#include "sword_mesh.h"

#include <cmath>
#include <GL/glew.h>
#include "glm/gtc/matrix_transform.hpp"

namespace {

void pushVert(std::vector<float>& buf, const glm::vec3& p, const glm::vec3& n) {
    buf.push_back(p.x);
    buf.push_back(p.y);
    buf.push_back(p.z);
    buf.push_back(n.x);
    buf.push_back(n.y);
    buf.push_back(n.z);
}

void pushTri(std::vector<float>& buf, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
    glm::vec3 n = glm::cross(b - a, c - a);
    if (glm::length(n) < 1e-6f) return;
    n = glm::normalize(n);
    pushVert(buf, a, n);
    pushVert(buf, b, n);
    pushVert(buf, c, n);
}

void pushQuad(
    std::vector<float>& buf,
    const glm::vec3& a,
    const glm::vec3& b,
    const glm::vec3& c,
    const glm::vec3& d
) {
    pushTri(buf, a, b, c);
    pushTri(buf, a, c, d);
}

std::vector<float> makeBoxBuffer(const glm::vec3& lo, const glm::vec3& hi) {
    std::vector<float> buf;
    buf.reserve(36 * 6);

    // +Z (front)
    pushQuad(buf, {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z});
    // -Z (back)
    pushQuad(buf, {hi.x, lo.y, lo.z}, {lo.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z});
    // +X (right)
    pushQuad(buf, {hi.x, lo.y, hi.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z});
    // -X (left)
    pushQuad(buf, {lo.x, lo.y, lo.z}, {lo.x, lo.y, hi.z}, {lo.x, hi.y, hi.z}, {lo.x, hi.y, lo.z});
    // +Y (top)
    pushQuad(buf, {lo.x, hi.y, hi.z}, {hi.x, hi.y, hi.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z});
    // -Y (bottom)
    pushQuad(buf, {lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z});

    return buf;
}

// Beveled / diamond-section blade segment from y0 to y1
std::vector<float> makeBeveledBladeBuffer(
    float yBottom,
    float yTop,
    float halfWBottom,
    float halfWTop,
    float halfT,
    float tipLength = 0.55f
) {
    std::vector<float> buf;
    buf.reserve(48 * 6);

    float yBody = yBottom + tipLength;

    // Top section vertices (ridge along z = 0, edges at x = +-halfWTop, z = 0)
    glm::vec3 tTop(0.0f, yTop, halfT);
    glm::vec3 tBot(0.0f, yTop, -halfT);
    glm::vec3 tLeft(-halfWTop, yTop, 0.0f);
    glm::vec3 tRight(halfWTop, yTop, 0.0f);

    // Lower body section vertices (just above the tip)
    glm::vec3 bTop(0.0f, yBody, halfT);
    glm::vec3 bBot(0.0f, yBody, -halfT);
    glm::vec3 bLeft(-halfWBottom, yBody, 0.0f);
    glm::vec3 bRight(halfWBottom, yBody, 0.0f);

    // 4 bevel faces along the blade body
    pushQuad(buf, bLeft, bTop, tTop, tLeft);
    pushQuad(buf, bTop, bRight, tRight, tTop);
    pushQuad(buf, bRight, bBot, tBot, tRight);
    pushQuad(buf, bBot, bLeft, tLeft, tBot);

    // 4 bevel faces converging to the tip
    glm::vec3 tip(0.0f, yBottom, 0.0f);
    pushTri(buf, bLeft, tip, bTop);
    pushTri(buf, bTop, tip, bRight);
    pushTri(buf, bRight, tip, bBot);
    pushTri(buf, bBot, tip, bLeft);

    return buf;
}

// Tapered feather rib extending along +X (from x = 0 to length) before mirroring
std::vector<float> makeFeatherRibBuffer(float length, float rootHalfH, float rootHalfZ) {
    std::vector<float> buf;
    buf.reserve(36 * 6);

    float tipHalfH = rootHalfH * 0.35f;
    float tipHalfZ = rootHalfZ * 0.45f;

    glm::vec3 r0(-rootHalfZ, -rootHalfH, 0.0f);
    glm::vec3 r1( rootHalfZ, -rootHalfH, 0.0f);
    glm::vec3 r2( rootHalfZ,  rootHalfH, 0.0f);
    glm::vec3 r3(-rootHalfZ,  rootHalfH, 0.0f);

    glm::vec3 t0(-tipHalfZ, -tipHalfH, length);
    glm::vec3 t1( tipHalfZ, -tipHalfH, length);
    glm::vec3 t2( tipHalfZ,  tipHalfH, length);
    glm::vec3 t3(-tipHalfZ,  tipHalfH, length);

    // Note: built along +Z in local space, then rotated into -X/+X wing plane
    pushQuad(buf, r0, r1, t1, t0);
    pushQuad(buf, r1, r2, t2, t1);
    pushQuad(buf, r2, r3, t3, t2);
    pushQuad(buf, r3, r0, t0, t3);
    pushQuad(buf, t3, t2, t1, t0); // tip cap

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
    buf.reserve(54 * 6);

    float yBodyBottom = yBottom + tipLength;

    glm::vec3 t0L(-halfWTop,    yTop,        halfT), t0R(halfWTop,    yTop,        halfT);
    glm::vec3 b0L(-halfWBottom, yBodyBottom, halfT), b0R(halfWBottom, yBodyBottom, halfT);

    glm::vec3 t1L(-halfWTop,    yTop,        -halfT), t1R(halfWTop,    yTop,        -halfT);
    glm::vec3 b1L(-halfWBottom, yBodyBottom, -halfT), b1R(halfWBottom, yBodyBottom, -halfT);

    pushQuad(buf, b0L, b0R, t0R, t0L);
    pushQuad(buf, b1R, b1L, t1L, t1R);

    pushQuad(buf, b1L, b0L, t0L, t1L);
    pushQuad(buf, b0R, b1R, t1R, t0R);

    glm::vec3 tip(0.0f, yBottom, 0.0f);

    pushTri(buf, b0L, tip, b0R);
    pushTri(buf, b1R, tip, b1L);
    pushTri(buf, b1L, tip, b0L);
    pushTri(buf, b0R, tip, b1R);

    return buf;
}

MeshObject uploadSwordMesh(const std::vector<float>& buf) {
    MeshObject mesh;
    mesh.vertexCount = static_cast<GLsizei>(buf.size() / 6);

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

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(GLfloat), (void*)0);

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(GLfloat), (void*)(3 * sizeof(GLfloat)));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return mesh;
}

MeshObject makeStyledPart(
    const std::vector<float>& buf,
    const glm::mat4& transform,
    const glm::vec3& diffuse,
    const glm::vec3& specular = glm::vec3(0.8f, 0.82f, 0.86f),
    float phongExp = 64.0f
) {
    MeshObject obj = uploadSwordMesh(buf);
    obj.modelMatrix = transform;
    obj.diffuse = diffuse;
    obj.specular = specular;
    obj.phongExp = phongExp;
    obj.useBlinnPhong = 1;
    return obj;
}

// Example helper sketch using your existing makeBoxBuffer & MeshObject style


} // namespace

void appendSwordParts(std::vector<MeshObject>& outObjects, const glm::mat4& rootMatrix) {
    // 1. Blade pointing along -Y with a subtle central ridge/fuller strip
    outObjects.push_back(makeStyledPart(
        makePointedBladeBuffer(-3.05f, 0.0f, 0.19f, 0.34f, 0.045f, 0.55f),
        rootMatrix,
        glm::vec3(0.30f, 0.50f, 0.86f),
        glm::vec3(0.95f, 0.95f, 1.0f),
        112.0f
    ));

    outObjects.push_back(makeStyledPart(
        makeBoxBuffer({-0.05f, -2.45f, -0.055f}, {0.05f, -0.02f, 0.055f}),
        rootMatrix,
        glm::vec3(0.56f, 0.60f, 0.65f),
        glm::vec3(0.9f, 0.9f, 0.95f),
        96.0f
    ));

    // 2. Ornate central crossguard housing + 3x3 grid studs on front and back
    outObjects.push_back(makeStyledPart(
        makeBoxBuffer({-0.42f, -0.22f, -0.15f}, {0.42f, 0.24f, 0.15f}),
        rootMatrix,
        glm::vec3(0.42f, 0.46f, 0.52f)
    ));

    const float gridOffsets[3] = {-0.23f, 0.0f, 0.23f};
    for (int gx = 0; gx < 3; ++gx) {
        for (int gy = 0; gy < 3; ++gy) {
            bool isCenter = (gx == 1 && gy == 1);
            float halfSize = isCenter ? 0.065f : 0.055f;
            float zProtrude = isCenter ? 0.025f : 0.045f;

            glm::vec3 pos(gridOffsets[gx], gridOffsets[gy] + 0.01f, 0.0f);
            glm::mat4 studMat = rootMatrix * glm::translate(glm::mat4(1.0f), pos);

            // Front (+Z) and back (-Z) studs
            outObjects.push_back(makeStyledPart(
                makeBoxBuffer({-halfSize, -halfSize, 0.14f}, {halfSize, halfSize, 0.14f + zProtrude}),
                studMat,
                isCenter ? glm::vec3(0.28f, 0.31f, 0.36f) : glm::vec3(0.62f, 0.66f, 0.72f)
            ));
            outObjects.push_back(makeStyledPart(
                makeBoxBuffer({-halfSize, -halfSize, -0.14f - zProtrude}, {halfSize, halfSize, -0.14f}),
                studMat,
                isCenter ? glm::vec3(0.28f, 0.31f, 0.36f) : glm::vec3(0.62f, 0.66f, 0.72f)
            ));
        }
    }

    // 3. Symmetrical feathered / ribbed wing guards sweeping outward and downward
    const int numRibs = 4;
    for (int i = 0; i < 2; ++i) {
        float dir = (i == 0) ? -1.0f : 1.0f; // -1 = left (-X), +1 = right (+X)

        for (int r = 0; r < numRibs; ++r) {
            float t = static_cast<float>(r) / static_cast<float>(numRibs - 1); // 0 (top/inner) to 1 (bottom/outer)
            float ribLen = 0.70f - 0.12f * t;
            float ribHalfH = 0.032f;
            float ribHalfZ = 0.065f - 0.012f * t;

            // Fan ribs slightly in Z/Y so they read as layered feathers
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

            glm::vec3 ribColor = glm::mix(
                glm::vec3(0.58f, 0.62f, 0.68f),
                glm::vec3(0.44f, 0.48f, 0.54f),
                t
            );

            outObjects.push_back(makeStyledPart(ribBuf, wingMat, ribColor));
        }
    }

    // 4. Grip collar + leather-toned grip
    outObjects.push_back(makeStyledPart(
        makeBoxBuffer({-0.14f, 0.24f, -0.14f}, {0.14f, 0.34f, 0.14f}),
        rootMatrix,
        glm::vec3(0.54f, 0.58f, 0.64f)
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

    for (int i = 0; i < 4; ++i) {
        float r = pommelRadii[i];
        outObjects.push_back(makeStyledPart(
            makeBoxBuffer({-r, pommelY[i][0], -r}, {r, pommelY[i][1], r}),
            rootMatrix,
            glm::vec3(0.55f, 0.59f, 0.65f)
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
                       float shininess) {
        MeshObject obj = uploadSwordMesh(buf); // or a shared makeMeshFromBuffer helper
        obj.modelMatrix = sceneTransform * localMat;
        obj.diffuse = diff;
        obj.specular = spec;
        obj.phongExp = shininess;
        obj.useBlinnPhong = 1;
        outObjects.push_back(obj);
    };

    // 1. Forest floor base
    addPart(
        makeBoxBuffer({-18.0f, -0.4f, -18.0f}, {18.0f, 0.0f, 18.0f}),
        glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, rockCenter.y - 1.1f, 0.0f)),
        glm::vec3(0.08f, 0.15f, 0.07f),
        glm::vec3(0.12f, 0.16f, 0.10f),
        16.0f
    );

    // 2. Layered rock core + mossy cap where the sword is embedded
    glm::mat4 rockBase = glm::translate(glm::mat4(1.0f), rockCenter);
    addPart(
        makeBoxBuffer({-1.85f, -3.15f, -1.35f}, {1.55f, 0.85f, 1.95f}),
        rockBase * glm::rotate(glm::mat4(1.0f), glm::radians(8.0f), glm::vec3(0.0f, 1.0f, 0.0f)),
        glm::vec3(0.18f, 0.20f, 0.22f),
        glm::vec3(0.35f, 0.35f, 0.38f),
        32.0f
    );

    // Mossy cap on top of the rock
    addPart(
        makeBoxBuffer({-1.65f, 0.15f, -1.25f}, {1.55f, 1.10f, 1.55f}),
        rockBase * glm::rotate(glm::mat4(1.0f), glm::radians(1.0f), glm::vec3(0.0f, 1.0f, 0.0f)),
        glm::vec3(0.20f, 0.39f, 0.13f),
        glm::vec3(0.18f, 0.25f, 0.12f),
        20.0f
    );

    // 3. Background forest trunks framing the scene
    const glm::vec3 trunkCoords[] = {
        {-4.2f, -1.1f, -5.5f},
        {-1.5f, -1.1f, -7.2f},
        { 2.4f, -1.1f, -6.4f},
        { 5.1f, -1.1f, -4.8f}
    };
    for (const auto& tPos : trunkCoords) {
        addPart(
            makeBoxBuffer({-0.38f, 0.0f, -0.38f}, {0.38f, 9.0f, 0.38f}),
            glm::translate(glm::mat4(1.0f), glm::vec3(tPos.x, rockCenter.y + tPos.y, tPos.z)),
            glm::vec3(0.11f, 0.08f, 0.06f),
            glm::vec3(0.08f, 0.08f, 0.08f),
            12.0f
        );
    }
}