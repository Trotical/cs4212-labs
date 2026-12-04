#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#define GLM_FORCE_RADIANS
#include "glm/glm.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/type_ptr.hpp"

#include "GLSL.h"
#include "camera.h"

#include <png++/png.hpp>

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
    float reflectStrength = 0.0f;
    GLuint textureID = 0;
    int useTexture = 0;
};

static void appendVertex(
    std::vector<float>& buf,
    const glm::vec3& pos,
    const glm::vec3& norm,
    const glm::vec2& uv = glm::vec2(0.0f, 0.0f)
) {
    buf.push_back(pos.x);
    buf.push_back(pos.y);
    buf.push_back(pos.z);
    buf.push_back(norm.x);
    buf.push_back(norm.y);
    buf.push_back(norm.z);
    buf.push_back(uv.x);
    buf.push_back(uv.y);
}


static std::vector<float> makeTexturedTriangleBuffer(
    const glm::vec3& v0, const glm::vec3& v1, const glm::vec3& v2,
    const glm::vec2& uv0, const glm::vec2& uv1, const glm::vec2& uv2
) {
    glm::vec3 n = glm::normalize(glm::cross(v1 - v0, v2 - v0));
    std::vector<float> buf;
    buf.reserve(24);
    appendVertex(buf, v0, n, uv0);
    appendVertex(buf, v1, n, uv1);
    appendVertex(buf, v2, n, uv2);
    return buf;
}

static std::vector<float> makeTriangleBuffer(const glm::vec3& v0, const glm::vec3& v1, const glm::vec3& v2) {
    glm::vec3 n = glm::normalize(glm::cross(v1 - v0, v2 - v0));
    std::vector<float> buf;
    buf.reserve(24);
    appendVertex(buf, v0, n);
    appendVertex(buf, v1, n);
    appendVertex(buf, v2, n);
    return buf;
}

static std::vector<float> makeDiscBuffer(int segments = 36) {
    std::vector<float> buf;
    buf.reserve(static_cast<size_t>(segments) * 3 * 8);

    const glm::vec3 center(0.0f, 0.0f, 0.0f);
    const glm::vec3 normal(0.0f, 1.0f, 0.0f);
    const float twoPi = 6.28318530718f;

    for (int i = 0; i < segments; ++i) {
        float a0 = (twoPi * i) / segments;
        float a1 = (twoPi * (i + 1)) / segments;

        glm::vec3 p0(std::cos(a0), 0.0f, std::sin(a0));
        glm::vec3 p1(std::cos(a1), 0.0f, std::sin(a1));

        appendVertex(buf, center, normal);
        appendVertex(buf, p1, normal);
        appendVertex(buf, p0, normal);
    }
    return buf;
}

static void appendTriWithOutwardNormal(
    std::vector<float>& buf,
    const glm::vec3& a,
    const glm::vec3& b,
    const glm::vec3& c,
    const glm::vec3& referenceOutwardDir
) {
    glm::vec3 n = glm::cross(b - a, c - a);
    if (glm::length(n) < 1e-6f) return;
    n = glm::normalize(n);
    if (glm::dot(n, referenceOutwardDir) < 0.0f) {
        n = -n;
        appendVertex(buf, a, n);
        appendVertex(buf, c, n);
        appendVertex(buf, b, n);
    } else {
        appendVertex(buf, a, n);
        appendVertex(buf, b, n);
        appendVertex(buf, c, n);
    }
}

static std::vector<float> make3DTriangleBuffer(
    const glm::vec3& v0,
    const glm::vec3& v1,
    const glm::vec3& v2,
    const glm::vec3& extrusionOffset
) {
    std::vector<float> buf;
    buf.reserve(8 * 24);

    glm::vec3 centroid = (v0 + v1 + v2) / 3.0f;

    appendTriWithOutwardNormal(buf, v0, v1, v2, -extrusionOffset);
    appendTriWithOutwardNormal(
        buf,
        v0 + extrusionOffset,
        v1 + extrusionOffset,
        v2 + extrusionOffset,
        extrusionOffset
    );

    const glm::vec3 verts[3] = { v0, v1, v2 };
    for (int i = 0; i < 3; ++i) {
        int next = (i + 1) % 3;
        glm::vec3 a = verts[i];
        glm::vec3 b = verts[next];
        glm::vec3 bBack = b + extrusionOffset;
        glm::vec3 aBack = a + extrusionOffset;

        glm::vec3 edgeMid = 0.5f * (a + b);
        glm::vec3 outwardHint = (edgeMid - centroid) + 0.5f * extrusionOffset;

        appendTriWithOutwardNormal(buf, a, b, bBack, outwardHint);
        appendTriWithOutwardNormal(buf, a, bBack, aBack, outwardHint);
    }

    return buf;
}

static glm::vec2 sphericalUV(const glm::vec3& n) {
    const float pi = 3.14159265359f;
    float u = 0.5f + std::atan2(n.z, n.x) / (2.0f * pi);
    float v = 0.5f - std::asin(glm::clamp(n.y, -1.0f, 1.0f)) / pi;
    return glm::vec2(u, v);
}

static void subdivideTri(
    std::vector<float>& buf,
    const glm::vec3& a,
    const glm::vec3& b,
    const glm::vec3& c,
    int depth
) {
    if (depth == 0) {
        glm::vec3 na = glm::normalize(a);
        glm::vec3 nb = glm::normalize(b);
        glm::vec3 nc = glm::normalize(c);
        appendVertex(buf, na, na, sphericalUV(na));
        appendVertex(buf, nb, nb, sphericalUV(nb));
        appendVertex(buf, nc, nc, sphericalUV(nc));
        return;
    }

    glm::vec3 ab = glm::normalize(0.5f * (a + b));
    glm::vec3 bc = glm::normalize(0.5f * (b + c));
    glm::vec3 ca = glm::normalize(0.5f * (c + a));

    subdivideTri(buf, a,  ab, ca, depth - 1);
    subdivideTri(buf, ab, b,  bc, depth - 1);
    subdivideTri(buf, ca, bc, c,  depth - 1);
    subdivideTri(buf, ab, bc, ca, depth - 1);
}

static std::vector<float> makeUnitSphereBuffer(int subdivisions = 3) {
    const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;
    std::vector<glm::vec3> v = {
        glm::normalize(glm::vec3(-1.0f,  t,    0.0f)),
        glm::normalize(glm::vec3( 1.0f,  t,    0.0f)),
        glm::normalize(glm::vec3(-1.0f, -t,    0.0f)),
        glm::normalize(glm::vec3( 1.0f, -t,    0.0f)),

        glm::normalize(glm::vec3( 0.0f, -1.0f,  t)),
        glm::normalize(glm::vec3( 0.0f,  1.0f,  t)),
        glm::normalize(glm::vec3( 0.0f, -1.0f, -t)),
        glm::normalize(glm::vec3( 0.0f,  1.0f, -t)),

        glm::normalize(glm::vec3( t,    0.0f, -1.0f)),
        glm::normalize(glm::vec3( t,    0.0f,  1.0f)),
        glm::normalize(glm::vec3(-t,    0.0f, -1.0f)),
        glm::normalize(glm::vec3(-t,    0.0f,  1.0f))
    };

    const int faces[20][3] = {
        {0, 11, 5}, {0, 5, 1},  {0, 1, 7},   {0, 7, 10}, {0, 10, 11},
        {1, 5, 9},  {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
        {3, 9, 4},  {3, 4, 2},  {3, 2, 6},   {3, 6, 8},  {3, 8, 9},
        {4, 9, 5},  {2, 4, 11}, {6, 2, 10},  {8, 6, 7},  {9, 8, 1}
    };

    std::vector<float> buf;
    buf.reserve(static_cast<size_t>(20) * std::pow(4, subdivisions) * 24);
    for (int i = 0; i < 20; ++i) {
        subdivideTri(buf, v[faces[i][0]], v[faces[i][1]], v[faces[i][2]], subdivisions);
    }
    return buf;
}

static std::vector<float> makeWaveGridBuffer(int gridRes = 300, float size = 8.0f) {
    std::vector<std::vector<glm::vec3>> posGrid(
        gridRes + 1, std::vector<glm::vec3>(gridRes + 1)
    );

    float half = size * 0.5f;
    float step = size / static_cast<float>(gridRes);

    for (int z = 0; z <= gridRes; ++z) {
        for (int x = 0; x <= gridRes; ++x) {
            float wx = -half + x * step;
            float wz = -half + z * step;
            float wy = 0.25f * std::sin(wx * 2.0f) * std::cos(wz * 2.0f);
            posGrid[z][x] = glm::vec3(wx, wy, wz);
        }
    }

    std::vector<float> buf;
    buf.reserve(static_cast<size_t>(gridRes) * gridRes * 6 * 8);

    for (int z = 0; z < gridRes; ++z) {
        for (int x = 0; x < gridRes; ++x) {
            glm::vec3 p00 = posGrid[z][x];
            glm::vec3 p10 = posGrid[z][x + 1];
            glm::vec3 p01 = posGrid[z + 1][x];
            glm::vec3 p11 = posGrid[z + 1][x + 1];

            glm::vec3 n1 = glm::normalize(glm::cross(p11 - p00, p10 - p00));
            appendVertex(buf, p00, n1);
            appendVertex(buf, p11, n1);
            appendVertex(buf, p10, n1);

            glm::vec3 n2 = glm::normalize(glm::cross(p01 - p00, p11 - p00));
            appendVertex(buf, p00, n2);
            appendVertex(buf, p01, n2);
            appendVertex(buf, p11, n2);
        }
    }

    return buf;
}

static bool parseObjIndex(const std::string& token, int numPos, int numNorm, int& outPos, int& outNorm) {
    outPos = -1;
    outNorm = -1;

    size_t firstSlash = token.find('/');
    std::string posStr = (firstSlash == std::string::npos) ? token : token.substr(0, firstSlash);
    if (posStr.empty()) return false;

    int p = std::stoi(posStr);
    outPos = (p > 0) ? (p - 1) : (numPos + p);
    if (outPos < 0 || outPos >= numPos) return false;

    if (firstSlash != std::string::npos) {
        size_t secondSlash = token.find('/', firstSlash + 1);
        if (secondSlash != std::string::npos && secondSlash + 1 < token.size()) {
            std::string normStr = token.substr(secondSlash + 1);
            if (!normStr.empty()) {
                int n = std::stoi(normStr);
                outNorm = (n > 0) ? (n - 1) : (numNorm + n);
                if (outNorm < 0 || outNorm >= numNorm) outNorm = -1;
            }
        }
    }
    return true;
}

static std::vector<float> loadObjBuffer(const std::string& filepath) {
    std::ifstream file(filepath);
    std::vector<float> buf;
    if (!file.is_open()) {
        std::cerr << "Failed to open OBJ file: " << filepath << std::endl;
        return buf;
    }

    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string prefix;
        iss >> prefix;

        if (prefix == "v") {
            glm::vec3 p;
            if (iss >> p.x >> p.y >> p.z) positions.push_back(p);
        } else if (prefix == "vn") {
            glm::vec3 n;
            if (iss >> n.x >> n.y >> n.z) normals.push_back(glm::normalize(n));
        } else if (prefix == "f") {
            struct FaceVert { int posIdx; int normIdx; };
            std::vector<FaceVert> poly;
            std::string tok;
            while (iss >> tok) {
                FaceVert fv{};
                if (parseObjIndex(tok, static_cast<int>(positions.size()), static_cast<int>(normals.size()), fv.posIdx, fv.normIdx)) {
                    poly.push_back(fv);
                }
            }

            for (size_t i = 1; i + 1 < poly.size(); ++i) {
                const FaceVert& v0 = poly[0];
                const FaceVert& v1 = poly[i];
                const FaceVert& v2 = poly[i + 1];

                glm::vec3 p0 = positions[v0.posIdx];
                glm::vec3 p1 = positions[v1.posIdx];
                glm::vec3 p2 = positions[v2.posIdx];

                glm::vec3 edgeCross = glm::cross(p1 - p0, p2 - p0);
                glm::vec3 faceNormal = (glm::length(edgeCross) > 1e-6f)
                    ? glm::normalize(edgeCross)
                    : glm::vec3(0.0f, 1.0f, 0.0f);

                auto getNorm = [&](const FaceVert& fv) {
                    return (fv.normIdx >= 0) ? normals[fv.normIdx] : faceNormal;
                };

                appendVertex(buf, p0, getNorm(v0));
                appendVertex(buf, p1, getNorm(v1));
                appendVertex(buf, p2, getNorm(v2));
            }
        }
    }

    return buf;
}

static MeshObject createMeshFromBuffer(const std::vector<float>& buf) {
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

static size_t countTriangles(const std::vector<MeshObject>& objs) {
    size_t totalVerts = 0;
    for (const auto& obj : objs) {
        totalVerts += static_cast<size_t>(obj.vertexCount);
    }
    return totalVerts / 3;
}

static GLuint loadTextureFromPNG(const std::string& texFilename) {
    std::cout << "Reading texture map data from file: " << texFilename << std::endl;
    png::image<png::rgb_pixel> texPNGImage;
    texPNGImage.read(texFilename);

    int pngWidth = static_cast<int>(texPNGImage.get_width());
    int pngHeight = static_cast<int>(texPNGImage.get_height());

    std::vector<float> texData(static_cast<size_t>(pngHeight) * pngWidth * 3);
    size_t idx = 0;
    for (int row = 0; row < pngHeight; ++row) {
        for (int col = 0; col < pngWidth; ++col) {
            png::rgb_pixel pixel = texPNGImage[pngHeight - row - 1][col];
            texData[idx++] = pixel.red / 255.0f;
            texData[idx++] = pixel.green / 255.0f;
            texData[idx++] = pixel.blue / 255.0f;
        }
    }

    GLuint texID = 0;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_RGB,
        pngWidth, pngHeight, 0,
        GL_RGB, GL_FLOAT, texData.data()
    );
    glBindTexture(GL_TEXTURE_2D, 0);
    return texID;
}

static void addQuad(
    std::vector<MeshObject>& objects,
    const glm::vec3& a,
    const glm::vec3& b,
    const glm::vec3& c,
    const glm::vec3& d,
    const glm::vec3& diffuse,
    const glm::vec3& specular = glm::vec3(0.0f),
    float phongExp = 32.0f,
    int useBlinnPhong = 0
) {
    MeshObject t1 = createMeshFromBuffer(makeTriangleBuffer(a, b, c));
    t1.diffuse = diffuse;
    t1.specular = specular;
    t1.phongExp = phongExp;
    t1.useBlinnPhong = useBlinnPhong;
    objects.push_back(t1);

    MeshObject t2 = createMeshFromBuffer(makeTriangleBuffer(a, c, d));
    t2.diffuse = diffuse;
    t2.specular = specular;
    t2.phongExp = phongExp;
    t2.useBlinnPhong = useBlinnPhong;
    objects.push_back(t2);
}


static void addTexturedQuad(
    std::vector<MeshObject>& objects,
    const glm::vec3& a,
    const glm::vec3& b,
    const glm::vec3& c,
    const glm::vec3& d,
    const glm::vec2& uvMin,
    const glm::vec2& uvMax,
    const glm::vec3& diffuse = glm::vec3(1.0f),
    const glm::vec3& specular = glm::vec3(0.25f),
    float phongExp = 64.0f,
    int useBlinnPhong = 1
) {
    // a = bottom-left, b = bottom-right, c = top-right, d = top-left
    glm::vec2 uvA(uvMin.x, uvMin.y);
    glm::vec2 uvB(uvMax.x, uvMin.y);
    glm::vec2 uvC(uvMax.x, uvMax.y);
    glm::vec2 uvD(uvMin.x, uvMax.y);

    MeshObject t1 = createMeshFromBuffer(makeTexturedTriangleBuffer(a, b, c, uvA, uvB, uvC));
    t1.diffuse = diffuse;
    t1.specular = specular;
    t1.phongExp = phongExp;
    t1.useBlinnPhong = useBlinnPhong;
    objects.push_back(t1);

    MeshObject t2 = createMeshFromBuffer(makeTexturedTriangleBuffer(a, c, d, uvA, uvC, uvD));
    t2.diffuse = diffuse;
    t2.specular = specular;
    t2.phongExp = phongExp;
    t2.useBlinnPhong = useBlinnPhong;
    objects.push_back(t2);
}

static void addFloorShadow(
    std::vector<MeshObject>& objects,
    const MeshObject& sharedDisc,
    const glm::vec3& spherePos,
    float sphereRadius,
    float floorY = 0.004f,
    const glm::vec2& offsetXZ = glm::vec2(-0.18f, -0.15f),
    float scaleXZ = 1.05f,
    const glm::vec3& shadowColor = glm::vec3(0.08f, 0.09f, 0.11f)
) {
    MeshObject shadow = sharedDisc;
    float r = sphereRadius * scaleXZ;
    shadow.modelMatrix =
        glm::translate(glm::mat4(1.0f), glm::vec3(spherePos.x + offsetXZ.x, floorY, spherePos.z + offsetXZ.y)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(r, 1.0f, r));
    shadow.diffuse = shadowColor;
    shadow.specular = glm::vec3(0.0f);
    shadow.useBlinnPhong = 0;
    shadow.useGradient = 0;
    shadow.reflectStrength = 0.0f;
    objects.push_back(shadow);
}

// Scene 1: Pink-banded room, dark triangles, matte green, glossy red, gradient & reflective spheres
static std::vector<MeshObject> buildBandRoomScene() {
    std::vector<MeshObject> objects;

    const glm::vec3 hotPink(0.95f, 0.22f, 0.45f);
    const glm::vec3 slateWall(0.32f, 0.34f, 0.38f);
    const glm::vec3 floorGrey(0.45f, 0.46f, 0.49f);
    const glm::vec3 darkTri(0.05f, 0.08f, 0.09f);

    addQuad(
        objects,
        glm::vec3(-8.0f, 0.0f,  4.0f),
        glm::vec3( 8.0f, 0.0f,  4.0f),
        glm::vec3( 8.0f, 0.0f, -8.0f),
        glm::vec3(-8.0f, 0.0f, -8.0f),
        floorGrey
    );

    addQuad(
        objects,
        glm::vec3(-8.0f, 0.0f, -7.5f),
        glm::vec3( 8.0f, 0.0f, -7.5f),
        glm::vec3( 8.0f, 7.5f, -7.5f),
        glm::vec3(-8.0f, 7.5f, -7.5f),
        slateWall
    );

    addQuad(
        objects,
        glm::vec3(-8.0f, 2.2f, -7.3f),
        glm::vec3( 8.0f, 2.2f, -7.3f),
        glm::vec3( 8.0f, 3.3f, -7.3f),
        glm::vec3(-8.0f, 3.3f, -7.3f),
        hotPink
    );

    addQuad(
        objects,
        glm::vec3(-8.0f, 5.4f, -7.3f),
        glm::vec3( 8.0f, 5.4f, -7.3f),
        glm::vec3( 8.0f, 6.6f, -7.3f),
        glm::vec3(-8.0f, 6.6f, -7.3f),
        hotPink
    );

    MeshObject triUp = createMeshFromBuffer(makeTriangleBuffer(
        glm::vec3(-0.9f, 2.4f, -4.2f),
        glm::vec3( 0.9f, 2.4f, -4.2f),
        glm::vec3( 0.0f, 4.1f, -4.2f)
    ));
    triUp.diffuse = darkTri;
    objects.push_back(triUp);

    MeshObject triDown = createMeshFromBuffer(makeTriangleBuffer(
        glm::vec3(-0.8f, 6.5f, -4.2f),
        glm::vec3( 0.8f, 6.5f, -4.2f),
        glm::vec3( 0.0f, 4.9f, -4.2f)
    ));
    triDown.diffuse = darkTri;
    objects.push_back(triDown);

    std::vector<float> sphereBuf = makeUnitSphereBuffer(4);
    MeshObject sharedSphere = createMeshFromBuffer(sphereBuf);

    for (float xPos : { -1.15f, 1.15f }) {
        MeshObject mirrorOrb = sharedSphere;
        mirrorOrb.modelMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(xPos, 1.45f, -2.6f)) *
                                glm::scale(glm::mat4(1.0f), glm::vec3(0.95f));
        mirrorOrb.diffuse = glm::vec3(0.75f, 0.78f, 0.82f);
        mirrorOrb.specular = glm::vec3(1.0f, 1.0f, 1.0f);
        mirrorOrb.phongExp = 256.0f;
        mirrorOrb.useBlinnPhong = 1;
        mirrorOrb.reflectStrength = 0.88f;
        objects.push_back(mirrorOrb);
    }

    MeshObject greenMatte = sharedSphere;
    greenMatte.modelMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(-1.85f, 0.95f, -0.4f)) *
                             glm::scale(glm::mat4(1.0f), glm::vec3(0.95f));
    greenMatte.diffuse = glm::vec3(0.16f, 0.58f, 0.14f);
    greenMatte.useBlinnPhong = 0;
    objects.push_back(greenMatte);

    MeshObject redGlossy = sharedSphere;
    redGlossy.modelMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(1.85f, 0.95f, -0.4f)) *
                            glm::scale(glm::mat4(1.0f), glm::vec3(0.95f));
    redGlossy.diffuse = glm::vec3(0.72f, 0.08f, 0.10f);
    redGlossy.specular = glm::vec3(1.0f, 1.0f, 1.0f);
    redGlossy.phongExp = 128.0f;
    redGlossy.useBlinnPhong = 1;
    redGlossy.reflectStrength = 0.18f;
    objects.push_back(redGlossy);

    MeshObject gradSphere = sharedSphere;
    gradSphere.modelMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.78f, 0.65f)) *
                             glm::scale(glm::mat4(1.0f), glm::vec3(0.78f));
    gradSphere.diffuse = glm::vec3(0.6f, 0.8f, 0.95f);
    gradSphere.specular = glm::vec3(0.4f, 0.4f, 0.4f);
    gradSphere.phongExp = 64.0f;
    gradSphere.useBlinnPhong = 1;
    gradSphere.useGradient = 1;
    objects.push_back(gradSphere);

    MeshObject sharedDisc = createMeshFromBuffer(makeDiscBuffer(36));

    addFloorShadow(objects, sharedDisc, glm::vec3(-1.15f, 1.45f, -2.6f), 0.95f, 0.003f, glm::vec2(-0.22f, -0.18f), 1.05f);
    addFloorShadow(objects, sharedDisc, glm::vec3( 1.15f, 1.45f, -2.6f), 0.95f, 0.003f, glm::vec2(-0.22f, -0.18f), 1.05f);
    addFloorShadow(objects, sharedDisc, glm::vec3(-1.85f, 0.95f, -0.4f), 0.95f, 0.004f, glm::vec2(-0.20f, -0.15f), 1.02f);
    addFloorShadow(objects, sharedDisc, glm::vec3( 1.85f, 0.95f, -0.4f), 0.95f, 0.004f, glm::vec2(-0.20f, -0.15f), 1.02f);
    addFloorShadow(objects, sharedDisc, glm::vec3( 0.0f,  0.78f,  0.65f), 0.78f, 0.005f, glm::vec2(-0.14f, -0.12f), 1.00f);

    return objects;
}

// Scene 2: Creative showcase scene
static std::vector<MeshObject> buildShowcaseScene(const std::string& objPath) {
    std::vector<MeshObject> objects;

    // 1. Base terrain (blue wave mesh)
    std::vector<float> waveBuf = makeWaveGridBuffer(350, 16.0f);
    if (!waveBuf.empty()) {
        MeshObject terrain = createMeshFromBuffer(waveBuf);
        terrain.modelMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.6f, -2.5f)) *
                              glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, 1.8f, 1.0f));
        terrain.diffuse = glm::vec3(0.10f, 0.35f, 0.85f);
        terrain.specular = glm::vec3(0.35f, 0.35f, 0.4f);
        terrain.phongExp = 64.0f;
        terrain.useBlinnPhong = 1;
        objects.push_back(terrain);
    }

    MeshObject backWall1 = createMeshFromBuffer(makeTriangleBuffer(
        glm::vec3(-6.0f, -0.5f, -5.5f),
        glm::vec3( 1.0f, -0.5f, -6.5f),
        glm::vec3(-2.5f,  4.2f, -6.0f)
    ));
    backWall1.diffuse = glm::vec3(0.35f, 0.22f, 0.45f);
    backWall1.specular = glm::vec3(0.4f, 0.4f, 0.4f);
    backWall1.phongExp = 32.0f;
    backWall1.useBlinnPhong = 1;
    objects.push_back(backWall1);

    MeshObject backWall2 = createMeshFromBuffer(makeTriangleBuffer(
        glm::vec3( 1.0f, -0.5f, -6.5f),
        glm::vec3( 6.5f, -0.5f, -4.0f),
        glm::vec3( 3.5f,  3.5f, -5.2f)
    ));
    backWall2.diffuse = glm::vec3(0.18f, 0.48f, 0.45f);
    objects.push_back(backWall2);

    struct BgTriSpec {
        glm::vec3 v0, v1, v2;
        glm::vec3 depthOffset;
        glm::vec3 diffuse;
        glm::vec3 specular;
        float phongExp;
        int useBlinnPhong;
    };

    const std::vector<BgTriSpec> bgTriangles = {
        {
            glm::vec3(-9.5f, -0.4f, -7.5f),
            glm::vec3(-5.2f, -0.4f, -8.2f),
            glm::vec3(-7.4f,  4.8f, -8.8f),
            glm::vec3(-0.35f, 0.0f, -0.8f),
            glm::vec3(0.22f, 0.28f, 0.46f),
            glm::vec3(0.25f, 0.25f, 0.30f),
            32.0f, 1
        },
        {
            glm::vec3(-4.5f, -0.2f, -9.2f),
            glm::vec3( 0.8f, -0.2f, -9.8f),
            glm::vec3(-1.6f,  5.4f, -10.5f),
            glm::vec3(0.0f, 0.0f, -0.9f),
            glm::vec3(0.28f, 0.19f, 0.38f),
            glm::vec3(0.2f, 0.2f, 0.25f),
            24.0f, 1
        },
        {
            glm::vec3( 4.8f, -0.4f, -7.8f),
            glm::vec3( 9.8f, -0.4f, -6.5f),
            glm::vec3( 7.6f,  4.5f, -8.4f),
            glm::vec3(0.35f, 0.0f, -0.8f),
            glm::vec3(0.16f, 0.34f, 0.42f),
            glm::vec3(0.25f, 0.25f, 0.30f),
            32.0f, 1
        },
        {
            glm::vec3( 0.2f, -0.3f, -8.5f),
            glm::vec3( 5.2f, -0.3f, -8.0f),
            glm::vec3( 2.5f,  2.6f, -9.0f),
            glm::vec3(0.0f, 0.15f, -0.7f),
            glm::vec3(0.30f, 0.33f, 0.42f),
            glm::vec3(0.0f, 0.0f, 0.0f),
            32.0f, 0
        }
    };

    for (const auto& tri : bgTriangles) {
        MeshObject bgTri = createMeshFromBuffer(
            make3DTriangleBuffer(tri.v0, tri.v1, tri.v2, tri.depthOffset)
        );
        bgTri.diffuse = tri.diffuse;
        bgTri.specular = tri.specular;
        bgTri.phongExp = tri.phongExp;
        bgTri.useBlinnPhong = tri.useBlinnPhong;
        objects.push_back(bgTri);
    }

    std::vector<float> sphereBuf = makeUnitSphereBuffer(3);
    MeshObject sharedSphereMesh = createMeshFromBuffer(sphereBuf);

    const int ringCount = 12;
    const float ringRadius = 1.6f;
    const glm::vec3 ringCenter(-0.5f, 1.5f, -1.8f);

    for (int i = 0; i < ringCount; ++i) {
        float angle = (2.0f * 3.14159265f * i) / ringCount;
        glm::vec3 pos = ringCenter + glm::vec3(
            std::cos(angle) * ringRadius,
            std::sin(angle) * ringRadius,
            0.0f
        );

        MeshObject node = sharedSphereMesh;
        node.modelMatrix = glm::translate(glm::mat4(1.0f), pos) *
                           glm::scale(glm::mat4(1.0f), glm::vec3(0.28f));
        node.diffuse = (i % 2 == 0)
            ? glm::vec3(0.95f, 0.45f, 0.15f)
            : glm::vec3(0.2f, 0.75f, 0.95f);
        node.specular = glm::vec3(1.0f, 1.0f, 1.0f);
        node.phongExp = 128.0f;
        node.useBlinnPhong = 1;
        objects.push_back(node);
    }

    struct BgSphereSpec {
        glm::vec3 pos;
        float radius;
        glm::vec3 diffuse;
        float specularStrength;
        float phongExp;
        int useBlinnPhong;
    };

    const std::vector<BgSphereSpec> bgSpheres = {
        { glm::vec3(-5.2f,  3.2f, -6.2f), 0.34f, glm::vec3(0.45f, 0.68f, 0.85f), 0.7f, 64.0f, 1 },
        { glm::vec3(-4.2f,  2.5f, -5.4f), 0.20f, glm::vec3(0.78f, 0.52f, 0.35f), 0.6f, 64.0f, 1 },
        { glm::vec3(-6.1f,  2.1f, -7.0f), 0.24f, glm::vec3(0.55f, 0.45f, 0.75f), 0.0f, 32.0f, 0 },

        { glm::vec3( 3.8f,  3.4f, -6.0f), 0.32f, glm::vec3(0.82f, 0.58f, 0.28f), 0.7f, 64.0f, 1 },
        { glm::vec3( 4.9f,  2.6f, -5.2f), 0.22f, glm::vec3(0.32f, 0.72f, 0.76f), 0.6f, 64.0f, 1 },
        { glm::vec3( 2.7f,  4.0f, -7.4f), 0.18f, glm::vec3(0.70f, 0.74f, 0.84f), 0.5f, 48.0f, 1 },

        { glm::vec3(-3.4f,  0.8f, -4.6f), 0.22f, glm::vec3(0.30f, 0.65f, 0.85f), 0.8f, 96.0f, 1 },
        { glm::vec3( 2.4f,  1.2f, -4.4f), 0.25f, glm::vec3(0.86f, 0.44f, 0.28f), 0.8f, 96.0f, 1 },
        { glm::vec3( 0.8f,  3.6f, -5.8f), 0.21f, glm::vec3(0.66f, 0.48f, 0.82f), 0.5f, 64.0f, 1 },

        { glm::vec3(-2.2f,  0.15f, -4.2f), 0.19f, glm::vec3(0.82f, 0.74f, 0.35f), 0.0f, 32.0f, 0 },
        { glm::vec3( 1.6f,  0.10f, -3.8f), 0.18f, glm::vec3(0.35f, 0.70f, 0.62f), 0.5f, 64.0f, 1 },
        { glm::vec3(-5.8f,  0.25f, -5.0f), 0.26f, glm::vec3(0.58f, 0.64f, 0.78f), 0.6f, 64.0f, 1 }
    };

    for (const auto& s : bgSpheres) {
        MeshObject orb = sharedSphereMesh;
        orb.modelMatrix = glm::translate(glm::mat4(1.0f), s.pos) *
                          glm::scale(glm::mat4(1.0f), glm::vec3(s.radius));
        orb.diffuse = s.diffuse;
        orb.specular = glm::vec3(s.specularStrength);
        orb.phongExp = s.phongExp;
        orb.useBlinnPhong = s.useBlinnPhong;
        objects.push_back(orb);
    }

    MeshObject centerGlossy = sharedSphereMesh;
    centerGlossy.modelMatrix = glm::translate(glm::mat4(1.0f), ringCenter) *
                               glm::scale(glm::mat4(1.0f), glm::vec3(0.65f));
    centerGlossy.diffuse = glm::vec3(0.85f, 0.12f, 0.25f);
    centerGlossy.specular = glm::vec3(1.0f, 1.0f, 1.0f);
    centerGlossy.phongExp = 128.0f;
    centerGlossy.useBlinnPhong = 1;
    objects.push_back(centerGlossy);

    MeshObject fgMatte = sharedSphereMesh;
    fgMatte.modelMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(1.1f, 0.25f, 0.8f)) *
                          glm::scale(glm::mat4(1.0f), glm::vec3(0.55f));
    fgMatte.diffuse = glm::vec3(0.92f, 0.82f, 0.25f);
    fgMatte.useBlinnPhong = 0;
    objects.push_back(fgMatte);

    std::vector<float> objBuf = loadObjBuffer(objPath);
    if (!objBuf.empty()) {
        MeshObject loadedModel = createMeshFromBuffer(objBuf);
        loadedModel.modelMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(2.2f, 0.3f, -1.0f)) *
                                  glm::scale(glm::mat4(1.0f), glm::vec3(0.8f));
        loadedModel.diffuse = glm::vec3(0.85f, 0.85f, 0.9f);
        loadedModel.specular = glm::vec3(0.8f, 0.8f, 0.8f);
        loadedModel.phongExp = 64.0f;
        loadedModel.useBlinnPhong = 1;
        objects.push_back(loadedModel);
    }

    // Two-face texture atlas quads in Scene 2
    // Quad 1 (left): top-left quadrant of the 2x2 atlas[cite: 3]
    addTexturedQuad(
    objects,
    glm::vec3(0.45f, 0.90f, 2.8f),
    glm::vec3(1.35f, 0.90f, 2.8f),
    glm::vec3(1.35f, 1.80f, 2.8f),
    glm::vec3(0.45f, 1.80f, 2.8f),
    glm::vec2(0.02f, 0.52f),
    glm::vec2(0.48f, 0.98f)
);

// Quad 2 (right): top-right quadrant of the 2x2 atlas
addTexturedQuad(
    objects,
    glm::vec3(1.55f, 0.90f, 2.8f),
    glm::vec3(2.45f, 0.90f, 2.8f),
    glm::vec3(2.45f, 1.80f, 2.8f),
    glm::vec3(1.55f, 1.80f, 2.8f),
    glm::vec2(0.52f, 0.52f),
    glm::vec2(0.98f, 0.98f)
);

    return objects;
}

int CheckGLErrors(const char *s)
{
    int errCount = 0;
    return errCount;
}

int main(void)
{
    if (!glfwInit()) {
        exit(-1);
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

    int winWidth = 1000;
    float aspectRatio = 1.0f;
    int winHeight = static_cast<int>(winWidth / aspectRatio);

    GLFWwindow* window = glfwCreateWindow(winWidth, winHeight, "Scene Renderer", NULL, NULL);
    if (!window) {
        std::cerr << "GLFW did not create a window!" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cerr << "GLEW Error! glewInit failed, exiting." << std::endl;
        exit(EXIT_FAILURE);
    }

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    int fb_width, fb_height;
    glfwGetFramebufferSize(window, &fb_width, &fb_height);
    glViewport(0, 0, fb_width, fb_height);

    float nearPlane = 0.1f;
    float farPlane  = 100.0f;

    PerspectiveCamera cam;
    cam.origin       = glm::vec3(3.0f, 2.5f, 6.0f);
    cam.viewDir      = glm::normalize(glm::vec3(-3.0f, -1.7f, -7.0f));
    cam.upDir        = glm::vec3(0.0f, 1.0f, 0.0f);
    cam.focal_length = 0.5f;
    cam.plane_width  = 0.5f;

    glm::vec3 initOrigin = cam.origin;
    glm::vec3 initViewDir = cam.viewDir;
    float yaw = std::atan2(cam.viewDir.z, cam.viewDir.x);
    float pitch = std::asin(glm::clamp(cam.viewDir.y, -1.0f, 1.0f));

    glm::mat4 M_proj = cam.getPerspectiveMatrix(aspectRatio, nearPlane, farPlane);

    std::vector<MeshObject> scene1 = buildBandRoomScene();
    std::vector<MeshObject> scene2 = buildShowcaseScene("model.obj");

    int activeScene = 1; // 1 = band room scene (key 1), 2 = showcase scene (key 2)
    bool key1WasPressed = false;
    bool key2WasPressed = false;

    const std::vector<MeshObject>& startObjects =
        (activeScene == 1) ? scene1 : scene2;
    std::cout << "Starting Scene " << activeScene
              << " | Triangles: " << countTriangles(startObjects) << std::endl;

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
    GLint texUnitID         = shader.createUniform("texUnit");
    GLint useTextureID      = shader.createUniform("useTexture");

    GLuint texMapID = loadTextureFromPNG("textureMap.png");

    GLuint texAtlasID = loadTextureFromPNG("textureAtlas.png");

    // Assign atlas texture to the two separate atlas quads at the end of scene2
    if (scene2.size() >= 4) {
        for (size_t i = scene2.size() - 4; i < scene2.size(); ++i) {
            scene2[i].textureID = texAtlasID;
            scene2[i].useTexture = 1;
            scene2[i].useBlinnPhong = 1;
        }
    }

    glm::vec3 light1Pos(5.0f, 8.0f, 6.0f);
    glm::vec3 light1Intensity(1.0f, 1.0f, 1.0f);
    glm::vec3 light2Pos(-6.0f, 5.0f, 2.0f);
    glm::vec3 light2Intensity(0.4f, 0.4f, 0.4f);

    double startFrameTime = glfwGetTime();
    double fpsTimer = startFrameTime;
    int frameCount = 0;

    // Texture gradSphere in scene1 (built right before the 5 floor shadows)
    if (scene1.size() >= 6) {
        MeshObject& targetSphere = scene1[scene1.size() - 6];
        targetSphere.textureID = texMapID;
        targetSphere.useTexture = 1;
        targetSphere.useBlinnPhong = 1;
    }

    while (!glfwWindowShouldClose(window))
    {
        double endFrameTime = glfwGetTime();
        float dt = static_cast<float>(endFrameTime - startFrameTime);
        startFrameTime = endFrameTime;

        frameCount++;
        if (endFrameTime - fpsTimer >= 1.0) {
            double fps = frameCount / (endFrameTime - fpsTimer);
            std::cout << "FPS: " << fps << " | Frame dt: " << (dt * 1000.0f) << " ms" << std::endl;
            frameCount = 0;
            fpsTimer = endFrameTime;
        }

        bool key1Now = (glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS);
        if (key1Now && !key1WasPressed) {
            activeScene = 1;
            std::cout << "Switched to Scene 1 | Triangles: "
                      << countTriangles(scene1) << std::endl;
        }
        key1WasPressed = key1Now;

        bool key2Now = (glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS);
        if (key2Now && !key2WasPressed) {
            activeScene = 2;
            std::cout << "Switched to Scene 2 | Triangles: "
                      << countTriangles(scene2) << std::endl;
        }
        key2WasPressed = key2Now;

        if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS) {
            cam.origin = initOrigin;
            cam.viewDir = initViewDir;
            yaw = std::atan2(cam.viewDir.z, cam.viewDir.x);
            pitch = std::asin(glm::clamp(cam.viewDir.y, -1.0f, 1.0f));
        }

        float moveSpeed = 4.0f * dt;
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

        float turnSpeed = 1.8f * dt;
        if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) {
            yaw -= turnSpeed;
        }
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) {
            yaw += turnSpeed;
        }

        cam.viewDir = glm::normalize(glm::vec3(
            std::cos(pitch) * std::cos(yaw),
            std::sin(pitch),
            std::cos(pitch) * std::sin(yaw)
        ));

        const std::vector<MeshObject>& currentObjects =
            (activeScene == 1) ? scene1 : scene2;

        if (activeScene == 2) {
            glClearColor(0.55f, 0.78f, 0.96f, 1.0f);
        } else {
            glClearColor(0.20f, 0.25f, 0.30f, 1.0f);
        }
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

        for (const auto& obj : currentObjects) {
            glm::mat4 normalMat = glm::transpose(glm::inverse(obj.modelMatrix));

            glUniformMatrix4fv(modelMatrixID, 1, GL_FALSE, glm::value_ptr(obj.modelMatrix));
            glUniformMatrix4fv(normalMatrixID, 1, GL_FALSE, glm::value_ptr(normalMat));
            glUniform3fv(diffuseColorID, 1, glm::value_ptr(obj.diffuse));
            glUniform3fv(specularColorID, 1, glm::value_ptr(obj.specular));
            glUniform1f(phongExpID, obj.phongExp);
            glUniform1i(useBlinnPhongID, obj.useBlinnPhong);
            glUniform1i(useGradientID, obj.useGradient);
            glUniform1f(reflectStrengthID, obj.reflectStrength);

            glUniform1i(useTextureID, obj.useTexture);
            if (obj.useTexture != 0 && obj.textureID != 0) {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, obj.textureID);
                glUniform1i(texUnitID, 0);
            } else {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, 0);
            }

            glBindVertexArray(obj.vao);
            glDrawArrays(GL_TRIANGLES, 0, obj.vertexCount);
        }

        glBindVertexArray(0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, 0);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}