// ============================================================================
//  Scene.cpp - Renderizacao 3D modularizada (arena, academia, lutadores, luzes)
// ============================================================================
#include "Scene.h"
#include "GLInclude.h"
#include "Game.h"
#include "Textures.h"
#include <cassert>

namespace Scene {

namespace {

constexpr float RING_X_MIN = -3.0f;
constexpr float RING_X_MAX =  3.0f;
constexpr float RING_Z_MIN = -3.6f;
constexpr float RING_Z_MAX =  2.4f;
constexpr float RING_CENTER_X =  0.0f;
constexpr float RING_CENTER_Z = -0.6f;

GLUquadric* quadricObj = nullptr;
bool renderingShadowPass = false;
GLdouble modelviewMatrix[16];
GLdouble projectionMatrix[16];
GLint viewportRect[4];
float sceneTime = 0.0f;
bool ps1ModeActive = false;
float viewportToWindowScaleX = 1.0f;
float viewportToWindowScaleY = 1.0f;
Vec3 meshOutwardRefCenter;

enum DrawMode { DRAW_FULL_BODY, DRAW_FIRST_PERSON_ARMS };

// ---------------------------------------------------------------------------
// Materiais, texturas e transformacoes de referencial
// ---------------------------------------------------------------------------
void applyMaterial(float r, float g, float b,
                   float specular = 0.15f, float shininess = 16.0f,
                   float emitR = 0.0f, float emitG = 0.0f, float emitB = 0.0f) {
    if (renderingShadowPass) return;
    if (ps1ModeActive) specular = 0.0f;

    const GLfloat ambient[4]  = { r * 0.55f, g * 0.55f, b * 0.55f, 1.0f };
    const GLfloat diffuse[4]  = { r, g, b, 1.0f };
    const GLfloat specCol[4]  = { specular, specular, specular, 1.0f };
    const GLfloat emission[4] = { emitR, emitG, emitB, 1.0f };

    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, ambient);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, diffuse);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, specCol);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, shininess);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emission);
    glColor3f(std::min(1.0f, r + emitR), std::min(1.0f, g + emitG), std::min(1.0f, b + emitB));
}

void bindSceneTexture(TexId textureId) {
    if (!renderingShadowPass) Textures::bind(textureId);
}

void unbindSceneTexture() {
    Textures::unbind();
}

void glTranslateVec(const Vec3& pos) {
    glTranslatef(pos.x, pos.y, pos.z);
}

void multLocalFrame(const Vec3& origin, const Vec3& rightAxis, const Vec3& upAxis, const Vec3& forwardAxis) {
    const GLfloat frameMatrix[16] = {
        rightAxis.x,   rightAxis.y,   rightAxis.z,   0.0f,
        upAxis.x,      upAxis.y,      upAxis.z,      0.0f,
        forwardAxis.x, forwardAxis.y, forwardAxis.z, 0.0f,
        origin.x,      origin.y,      origin.z,      1.0f
    };
    glMultMatrixf(frameMatrix);
}

// ---------------------------------------------------------------------------
// Primitivas geometricas e cinematica inversa
// ---------------------------------------------------------------------------
void drawSphere(float radius, int slices = 18, int stacks = 12) {
    gluSphere(quadricObj, radius, slices, stacks);
}

void drawCylinderSegment(const Vec3& startPos, const Vec3& endPos, float startRadius, float endRadius, int slices = 12) {
    const Vec3 delta = endPos - startPos;
    const float segmentLen = length(delta);
    if (segmentLen < 1e-4f) return;

    const Vec3 axisDir = delta / segmentLen;
    glPushMatrix();
    glTranslateVec(startPos);

    const Vec3 rotAxis = cross(Vec3(0.0f, 0.0f, 1.0f), axisDir);
    const float rotAngleDeg = std::acos(clampf(axisDir.z, -1.0f, 1.0f)) * RAD2DEG;
    if (length(rotAxis) < 1e-5f) {
        if (axisDir.z < 0.0f) glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
    } else {
        glRotatef(rotAngleDeg, rotAxis.x, rotAxis.y, rotAxis.z);
    }
    gluCylinder(quadricObj, startRadius, endRadius, segmentLen, slices, 1);
    glPopMatrix();
}

void drawCenteredBox(float sizeX, float sizeY, float sizeZ, float uvRepeat = 1.0f) {
    const float hx = sizeX * 0.5f;
    const float hy = sizeY * 0.5f;
    const float hz = sizeZ * 0.5f;

    glBegin(GL_QUADS);
    glNormal3f(0, 0, 1);  glTexCoord2f(0, 0); glVertex3f(-hx, -hy, hz);  glTexCoord2f(uvRepeat, 0); glVertex3f(hx, -hy, hz);  glTexCoord2f(uvRepeat, uvRepeat); glVertex3f(hx, hy, hz);  glTexCoord2f(0, uvRepeat); glVertex3f(-hx, hy, hz);
    glNormal3f(0, 0, -1); glTexCoord2f(0, 0); glVertex3f(hx, -hy, -hz);  glTexCoord2f(uvRepeat, 0); glVertex3f(-hx, -hy, -hz); glTexCoord2f(uvRepeat, uvRepeat); glVertex3f(-hx, hy, -hz); glTexCoord2f(0, uvRepeat); glVertex3f(hx, hy, -hz);
    glNormal3f(1, 0, 0);  glTexCoord2f(0, 0); glVertex3f(hx, -hy, hz);   glTexCoord2f(uvRepeat, 0); glVertex3f(hx, -hy, -hz); glTexCoord2f(uvRepeat, uvRepeat); glVertex3f(hx, hy, -hz); glTexCoord2f(0, uvRepeat); glVertex3f(hx, hy, hz);
    glNormal3f(-1, 0, 0); glTexCoord2f(0, 0); glVertex3f(-hx, -hy, -hz); glTexCoord2f(uvRepeat, 0); glVertex3f(-hx, -hy, hz); glTexCoord2f(uvRepeat, uvRepeat); glVertex3f(-hx, hy, hz); glTexCoord2f(0, uvRepeat); glVertex3f(-hx, hy, -hz);
    glNormal3f(0, 1, 0);  glTexCoord2f(0, 0); glVertex3f(-hx, hy, hz);   glTexCoord2f(uvRepeat, 0); glVertex3f(hx, hy, hz);  glTexCoord2f(uvRepeat, uvRepeat); glVertex3f(hx, hy, -hz); glTexCoord2f(0, uvRepeat); glVertex3f(-hx, hy, -hz);
    glNormal3f(0, -1, 0); glTexCoord2f(0, 0); glVertex3f(-hx, -hy, -hz); glTexCoord2f(uvRepeat, 0); glVertex3f(hx, -hy, -hz); glTexCoord2f(uvRepeat, uvRepeat); glVertex3f(hx, -hy, hz); glTexCoord2f(0, uvRepeat); glVertex3f(-hx, -hy, hz);
    glEnd();
}

void drawSubdividedFloor(float x0, float z0, float x1, float z1, float y, int divisions,
                         float u0, float v0, float u1, float v1) {
    glNormal3f(0.0f, 1.0f, 0.0f);
    for (int row = 0; row < divisions; ++row) {
        const float zStart = lerpf(z0, z1, row / static_cast<float>(divisions));
        const float zEnd   = lerpf(z0, z1, (row + 1) / static_cast<float>(divisions));
        const float vStart = lerpf(v0, v1, row / static_cast<float>(divisions));
        const float vEnd   = lerpf(v0, v1, (row + 1) / static_cast<float>(divisions));

        glBegin(GL_QUAD_STRIP);
        for (int col = 0; col <= divisions; ++col) {
            const float x = lerpf(x0, x1, col / static_cast<float>(divisions));
            const float u = lerpf(u0, u1, col / static_cast<float>(divisions));
            glTexCoord2f(u, vEnd);   glVertex3f(x, y, zEnd);
            glTexCoord2f(u, vStart); glVertex3f(x, y, zStart);
        }
        glEnd();
    }
}

void drawTexturedQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
                      float u0, float v0, float u1, float v1) {
    const Vec3 normal = normalize(cross(b - a, d - a));
    glBegin(GL_QUADS);
    glNormal3f(normal.x, normal.y, normal.z);
    glTexCoord2f(u0, v0); glVertex3f(a.x, a.y, a.z);
    glTexCoord2f(u1, v0); glVertex3f(b.x, b.y, b.z);
    glTexCoord2f(u1, v1); glVertex3f(c.x, c.y, c.z);
    glTexCoord2f(u0, v1); glVertex3f(d.x, d.y, d.z);
    glEnd();
}

void buildPlanarShadowMatrix(GLfloat outMatrix[16], const GLfloat planeEq[4], const GLfloat lightHomog[4]) {
    const float dotLightPlane = planeEq[0] * lightHomog[0] + planeEq[1] * lightHomog[1] +
                                planeEq[2] * lightHomog[2] + planeEq[3] * lightHomog[3];
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            outMatrix[col * 4 + row] = (row == col ? dotLightPlane : 0.0f) - lightHomog[row] * planeEq[col];
        }
    }
}

// Cinematica inversa analitica de 2 segmentos (ombro->cotovelo->punho ou quadril->joelho->tornozelo)
Vec3 solveTwoBoneJoint(const Vec3& rootPos, const Vec3& targetPos, float upperLen, float lowerLen, const Vec3& poleHint) {
    const Vec3 toTarget = targetPos - rootPos;
    float targetDist = length(toTarget);
    const Vec3 dir = (targetDist > 1e-5f) ? (toTarget / targetDist) : Vec3(0.0f, 0.0f, 1.0f);

    targetDist = clampf(targetDist, std::fabs(upperLen - lowerLen) + 0.01f, upperLen + lowerLen - 0.001f);
    const float cosAngle = clampf((upperLen * upperLen + targetDist * targetDist - lowerLen * lowerLen) / (2.0f * upperLen * targetDist), -1.0f, 1.0f);
    const float sinAngle = std::sqrt(std::max(0.0f, 1.0f - cosAngle * cosAngle));

    const Vec3 toPole = poleHint - rootPos;
    Vec3 bendDir = normalize(toPole - dir * dot(toPole, dir));
    if (length(bendDir) < 0.5f) {
        bendDir = normalize(cross(dir, Vec3(1.0f, 0.0f, 0.0f)));
    }
    return rootPos + dir * (upperLen * cosAngle) + bendDir * (upperLen * sinAngle);
}

// ---------------------------------------------------------------------------
// Construcao de malhas facetadas low-poly (zero alocacao dinamica por quadro)
// ---------------------------------------------------------------------------
void emitOutwardTriangle(Vec3 a, Vec3 b, Vec3 c) {
    Vec3 normal = cross(b - a, c - a);
    const float normLen = length(normal);
    if (normLen < 1e-9f) return;

    normal = normal / normLen;
    if (dot(normal, (a + b + c) / 3.0f - meshOutwardRefCenter) < 0.0f) {
        normal = -normal;
        std::swap(b, c);
    }
    glNormal3f(normal.x, normal.y, normal.z);
    glVertex3f(a.x, a.y, a.z);
    glVertex3f(b.x, b.y, b.z);
    glVertex3f(c.x, c.y, c.z);
}

void emitFacetedQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, bool flipDiagonal) {
    if (flipDiagonal) {
        emitOutwardTriangle(a, b, d);
        emitOutwardTriangle(b, c, d);
    } else {
        emitOutwardTriangle(a, b, c);
        emitOutwardTriangle(a, c, d);
    }
}

float deterministicHash3(int a, int b, int c) {
    unsigned u = static_cast<unsigned>(a) * 73856093u ^
                 static_cast<unsigned>(b) * 19349663u ^
                 static_cast<unsigned>(c) * 83492791u;
    u = (u ^ (u >> 13)) * 1274126177u;
    return ((u ^ (u >> 16)) & 1023u) / 1023.0f;
}

struct OctRing { Vec3 v[8]; };

OctRing makeSymmetricRing(const Vec3& frontCenter, const Vec3& frontRight, const Vec3& right,
                          const Vec3& backRight, const Vec3& backCenter) {
    OctRing ring;
    ring.v[0] = frontCenter;
    ring.v[1] = frontRight;
    ring.v[2] = right;
    ring.v[3] = backRight;
    ring.v[4] = backCenter;
    ring.v[5] = Vec3(-backRight.x, backRight.y, backRight.z);
    ring.v[6] = Vec3(-right.x, right.y, right.z);
    ring.v[7] = Vec3(-frontRight.x, frontRight.y, frontRight.z);
    return ring;
}

OctRing scaleRing(const OctRing& input, float sx, float sy, float sz) {
    OctRing out;
    for (int i = 0; i < 8; ++i) {
        out.v[i] = Vec3(input.v[i].x * sx, input.v[i].y * sy, input.v[i].z * sz);
    }
    return out;
}

OctRing makeOvalRing(float y, float radiusX, float radiusZFront, float radiusZBack) {
    return makeSymmetricRing(
        Vec3(0.0f, y, radiusZFront),
        Vec3(radiusX * 0.68f, y, radiusZFront * 0.8f),
        Vec3(radiusX, y, 0.0f),
        Vec3(radiusX * 0.72f, y, -radiusZBack * 0.78f),
        Vec3(0.0f, y, -radiusZBack)
    );
}

void loftRings(const OctRing* rings, int ringCount, const Vec3* topCap, const Vec3* bottomCap, const Vec3& center) {
    meshOutwardRefCenter = center;
    glBegin(GL_TRIANGLES);
    for (int r = 0; r + 1 < ringCount; ++r) {
        for (int i = 0; i < 8; ++i) {
            const int next = (i + 1) % 8;
            emitFacetedQuad(rings[r].v[i], rings[r].v[next], rings[r + 1].v[next], rings[r + 1].v[i], ((i + r) & 1) != 0);
        }
    }
    if (topCap) {
        for (int i = 0; i < 8; ++i) emitOutwardTriangle(*topCap, rings[0].v[i], rings[0].v[(i + 1) % 8]);
    }
    if (bottomCap) {
        for (int i = 0; i < 8; ++i) emitOutwardTriangle(*bottomCap, rings[ringCount - 1].v[(i + 1) % 8], rings[ringCount - 1].v[i]);
    }
    glEnd();
}

void loftPartialRings(const OctRing* rings, int ringCount, const int* vertexIndices, int indexCount,
                      const Vec3* bottomCap, const Vec3& center) {
    meshOutwardRefCenter = center;
    glBegin(GL_TRIANGLES);
    for (int r = 0; r + 1 < ringCount; ++r) {
        for (int k = 0; k + 1 < indexCount; ++k) {
            emitFacetedQuad(rings[r].v[vertexIndices[k]], rings[r].v[vertexIndices[k + 1]],
                            rings[r + 1].v[vertexIndices[k + 1]], rings[r + 1].v[vertexIndices[k]],
                            ((k + r) & 1) != 0);
        }
    }
    if (bottomCap) {
        for (int k = 0; k + 1 < indexCount; ++k) {
            emitOutwardTriangle(*bottomCap, rings[ringCount - 1].v[vertexIndices[k + 1]], rings[ringCount - 1].v[vertexIndices[k]]);
        }
    }
    glEnd();
}

// Elipsoide low-poly em buffer estatico na pilha (evita alocacoes no heap durante o render)
void drawFacetedBlob(float rx, float ry, float rz, int slices, int stacks, int seed, float jitter = 0.07f) {
    constexpr int MAX_BLOB_VERTICES = 64;
    assert((stacks - 1) * slices <= MAX_BLOB_VERTICES);
    Vec3 ringVertices[MAX_BLOB_VERTICES];

    for (int stackIdx = 1; stackIdx < stacks; ++stackIdx) {
        for (int sliceIdx = 0; sliceIdx < slices; ++sliceIdx) {
            const float phi = PI * stackIdx / stacks;
            const float theta = 2.0f * PI * (sliceIdx + 0.5f * (stackIdx & 1)) / slices;
            const float scaleJitter = 1.0f + jitter * (deterministicHash3(seed, stackIdx, sliceIdx) * 2.0f - 1.0f);
            ringVertices[(stackIdx - 1) * slices + sliceIdx] = Vec3(
                std::sin(phi) * std::cos(theta) * rx * scaleJitter,
                std::cos(phi) * ry * scaleJitter,
                std::sin(phi) * std::sin(theta) * rz * scaleJitter
            );
        }
    }

    const Vec3 topPole(0.0f, ry, 0.0f);
    const Vec3 bottomPole(0.0f, -ry, 0.0f);
    meshOutwardRefCenter = Vec3();

    glBegin(GL_TRIANGLES);
    for (int i = 0; i < slices; ++i) {
        const int next = (i + 1) % slices;
        emitOutwardTriangle(topPole, ringVertices[i], ringVertices[next]);
        emitOutwardTriangle(bottomPole, ringVertices[(stacks - 2) * slices + next], ringVertices[(stacks - 2) * slices + i]);
    }
    for (int stackIdx = 0; stackIdx + 1 < stacks - 1; ++stackIdx) {
        for (int i = 0; i < slices; ++i) {
            const int next = (i + 1) % slices;
            const Vec3& a = ringVertices[stackIdx * slices + i];
            const Vec3& b = ringVertices[stackIdx * slices + next];
            const Vec3& c = ringVertices[(stackIdx + 1) * slices + i];
            const Vec3& d = ringVertices[(stackIdx + 1) * slices + next];
            if (stackIdx & 1) {
                emitOutwardTriangle(a, b, d);
                emitOutwardTriangle(a, d, c);
            } else {
                emitOutwardTriangle(a, b, c);
                emitOutwardTriangle(b, d, c);
            }
        }
    }
    glEnd();
}

void drawFacetedBlobAt(const Vec3& pos, float radius, int slices, int stacks, int seed) {
    glPushMatrix();
    glTranslateVec(pos);
    drawFacetedBlob(radius, radius, radius, slices, stacks, seed);
    glPopMatrix();
}

void drawLimbPrism(const Vec3& startPos, const Vec3& endPos, float startRadius, float endRadius, int sides, const Vec3& refUp) {
    const Vec3 delta = endPos - startPos;
    const float len = length(delta);
    if (len < 1e-4f) return;

    const Vec3 axisZ = delta / len;
    Vec3 axisX = cross(refUp, axisZ);
    if (length(axisX) < 1e-3f) axisX = cross(Vec3(1.0f, 0.0f, 0.0f), axisZ);
    axisX = normalize(axisX);
    const Vec3 axisY = cross(axisZ, axisX);

    Vec3 ringStart[8];
    Vec3 ringEnd[8];
    for (int i = 0; i < sides; ++i) {
        const float angle = 2.0f * PI * i / sides + 0.4f;
        const Vec3 radialDir = axisX * std::cos(angle) + axisY * std::sin(angle);
        ringStart[i] = startPos + radialDir * startRadius;
        ringEnd[i] = endPos + radialDir * endRadius;
    }

    meshOutwardRefCenter = (startPos + endPos) * 0.5f;
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < sides; ++i) {
        const int next = (i + 1) % sides;
        emitFacetedQuad(ringStart[i], ringStart[next], ringEnd[next], ringEnd[i], (i & 1) != 0);
        emitOutwardTriangle(startPos, ringStart[next], ringStart[i]);
        emitOutwardTriangle(endPos, ringEnd[i], ringEnd[next]);
    }
    glEnd();
}

void drawSurfaceDecal(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, float surfaceLift) {
    Vec3 normal = normalize(cross(b - a, d - a));
    if (normal.z < 0.0f) normal = -normal;
    const Vec3 offset = normal * surfaceLift;
    meshOutwardRefCenter = (a + b + c + d) * 0.25f - normal;
    glBegin(GL_TRIANGLES);
    emitFacetedQuad(a + offset, b + offset, c + offset, d + offset, false);
    glEnd();
}

// ---------------------------------------------------------------------------
// Luvas, manoplas e cabeca do lutador
// ---------------------------------------------------------------------------
void drawBoxingGlove(const Vec3& pos, const Vec3& aimDir, const Vec3& upHint, float sideSign,
                     const float* baseColor, const RgbColor& emission) {
    const Vec3 forward = normalize(aimDir);
    Vec3 right = normalize(cross(forward, upHint));
    if (length(right) < 0.5f) right = Vec3(1.0f, 0.0f, 0.0f);
    const Vec3 up = cross(right, forward);

    glPushMatrix();
    multLocalFrame(pos, right, up, forward);

    applyMaterial(baseColor[0], baseColor[1], baseColor[2], 0.25f, 20.0f, emission.r, emission.g, emission.b);
    drawFacetedBlob(0.098f, 0.09f, 0.118f, 7, 5, sideSign < 0.0f ? 11 : 12);

    glPushMatrix();
    glTranslatef(sideSign * 0.074f, 0.022f, -0.012f);
    drawFacetedBlob(0.036f, 0.042f, 0.062f, 5, 3, sideSign < 0.0f ? 13 : 14);
    glPopMatrix();

    applyMaterial(0.92f, 0.90f, 0.86f, 0.05f, 6.0f);
    drawLimbPrism(Vec3(0.0f, 0.0f, -0.10f), Vec3(0.0f, 0.0f, -0.21f), 0.07f, 0.064f, 6, Vec3(0.0f, 1.0f, 0.0f));

    applyMaterial(baseColor[0] * 0.55f, baseColor[1] * 0.55f, baseColor[2] * 0.55f, 0.05f, 6.0f);
    drawLimbPrism(Vec3(0.0f, 0.0f, -0.095f), Vec3(0.0f, 0.0f, -0.105f), 0.074f, 0.074f, 6, Vec3(0.0f, 1.0f, 0.0f));
    glPopMatrix();
}

void drawCoachMittPad(const Vec3& pos, const Vec3& facingDir, bool isLit) {
    const Vec3 forward = normalize(facingDir);
    const Vec3 right = normalize(cross(forward, Vec3(0.0f, 1.0f, 0.0f)));
    const Vec3 up = cross(right, forward);

    glPushMatrix();
    multLocalFrame(pos, right, up, forward);

    const float pulse = 0.5f + 0.5f * std::sin(sceneTime * 14.0f);
    if (isLit) {
        applyMaterial(1.0f, 0.85f, 0.1f, 0.4f, 30.0f, 0.6f + 0.3f * pulse, 0.45f + 0.2f * pulse, 0.0f);
    } else {
        applyMaterial(0.75f, 0.1f, 0.1f, 0.3f, 20.0f);
    }
    drawFacetedBlob(0.13f, 0.13f, 0.045f, 8, 4, 21, 0.04f);

    const float targetGlow = isLit ? 0.4f : 0.0f;
    applyMaterial(0.95f, 0.95f, 0.95f, 0.1f, 10.0f, targetGlow, targetGlow, targetGlow);
    drawLimbPrism(Vec3(0.0f, 0.0f, 0.03f), Vec3(0.0f, 0.0f, 0.05f), 0.07f, 0.06f, 8, Vec3(0.0f, 1.0f, 0.0f));
    glPopMatrix();
}

const OctRing& baseHeadRing(int index) {
    static const OctRing HEAD_RINGS[5] = {
        makeSymmetricRing(Vec3(0, 0.125f, 0.085f),  Vec3(0.070f, 0.125f, 0.070f),  Vec3(0.100f, 0.120f, -0.005f), Vec3(0.072f, 0.120f, -0.085f), Vec3(0, 0.120f, -0.105f)),
        makeSymmetricRing(Vec3(0, 0.050f, 0.135f),  Vec3(0.078f, 0.055f, 0.118f),  Vec3(0.125f, 0.035f,  0.000f), Vec3(0.092f, 0.035f, -0.110f), Vec3(0, 0.035f, -0.135f)),
        makeSymmetricRing(Vec3(0, -0.025f, 0.140f), Vec3(0.085f, -0.030f, 0.112f), Vec3(0.118f, -0.030f, -0.005f), Vec3(0.082f, -0.035f, -0.098f), Vec3(0, -0.040f, -0.118f)),
        makeSymmetricRing(Vec3(0, -0.095f, 0.130f), Vec3(0.068f, -0.100f, 0.095f), Vec3(0.095f, -0.085f, -0.010f), Vec3(0.055f, -0.075f, -0.072f), Vec3(0, -0.070f, -0.085f)),
        makeSymmetricRing(Vec3(0, -0.152f, 0.105f), Vec3(0.042f, -0.148f, 0.080f), Vec3(0.058f, -0.130f,  0.020f), Vec3(0.035f, -0.110f, -0.035f), Vec3(0, -0.105f, -0.045f)),
    };
    return HEAD_RINGS[index];
}

void drawEyesAndBrows(const Appearance& look, float damageRatio) {
    for (int side = -1; side <= 1; side += 2) {
        const bool isSwollenEye = (side == -1 && damageRatio > 0.6f);
        const float innerX = side * 0.026f;
        const float outerX = side * 0.066f;

        if (isSwollenEye) {
            applyMaterial(0.5f, 0.2f, 0.38f, 0.1f, 10.0f);
            glPushMatrix();
            glTranslatef(side * 0.046f, 0.02f, 0.124f);
            drawFacetedBlob(0.03f, 0.024f, 0.022f, 6, 4, 31);
            glPopMatrix();
        } else {
            applyMaterial(0.95f, 0.94f, 0.9f, 0.05f, 8.0f);
            drawSurfaceDecal(Vec3(innerX, 0.031f, 0.134f), Vec3(outerX, 0.031f, 0.124f),
                             Vec3(outerX, 0.008f, 0.123f), Vec3(innerX, 0.008f, 0.134f), 0.004f);

            applyMaterial(0.06f, 0.05f, 0.05f, 0.05f, 8.0f);
            const float pupilInner = side * 0.034f;
            const float pupilOuter = side * 0.050f;
            drawSurfaceDecal(Vec3(pupilInner, 0.028f, 0.133f), Vec3(pupilOuter, 0.028f, 0.129f),
                             Vec3(pupilOuter, 0.010f, 0.128f), Vec3(pupilInner, 0.010f, 0.132f), 0.007f);
        }

        applyMaterial(look.hair[0] * 0.55f, look.hair[1] * 0.55f, look.hair[2] * 0.55f, 0.02f, 4.0f);
        drawSurfaceDecal(Vec3(side * 0.022f, 0.050f, 0.138f), Vec3(side * 0.072f, 0.046f, 0.124f),
                         Vec3(side * 0.072f, 0.036f, 0.124f), Vec3(side * 0.022f, 0.038f, 0.138f), 0.006f);
    }
}

void drawFacialInjuries(const float* skinColor, float damageRatio) {
    if (damageRatio > 0.3f) {
        const float severity = clampf((damageRatio - 0.3f) / 0.3f, 0.0f, 1.0f);
        applyMaterial(lerpf(skinColor[0], 0.55f, severity), lerpf(skinColor[1], 0.22f, severity),
                      lerpf(skinColor[2], 0.32f, severity), 0.05f, 6.0f);
        drawSurfaceDecal(Vec3(0.045f, -0.008f, 0.132f), Vec3(0.088f, -0.018f, 0.114f),
                         Vec3(0.085f, -0.058f, 0.110f), Vec3(0.048f, -0.052f, 0.128f), 0.004f);
    }
    if (damageRatio > 0.45f) {
        applyMaterial(0.75f, 0.05f, 0.05f, 0.2f, 20.0f);
        drawSurfaceDecal(Vec3(-0.062f, 0.066f, 0.128f), Vec3(-0.028f, 0.074f, 0.137f),
                         Vec3(-0.030f, 0.064f, 0.138f), Vec3(-0.058f, 0.058f, 0.130f), 0.007f);
    }
    if (damageRatio > 0.75f) {
        applyMaterial(0.70f, 0.04f, 0.04f, 0.3f, 20.0f);
        drawSurfaceDecal(Vec3(0.004f, -0.052f, 0.152f), Vec3(0.016f, -0.052f, 0.150f),
                         Vec3(0.018f, -0.086f, 0.138f), Vec3(0.008f, -0.086f, 0.140f), 0.006f);
        applyMaterial(0.45f, 0.20f, 0.35f, 0.05f, 6.0f);
        drawSurfaceDecal(Vec3(-0.03f, -0.11f, 0.120f), Vec3(-0.07f, -0.10f, 0.090f),
                         Vec3(-0.05f, -0.14f, 0.075f), Vec3(-0.02f, -0.145f, 0.10f), 0.005f);
    }
}

void drawHairStyle(const Appearance& look, const OctRing headRings[5], const Vec3& crownTop) {
    applyMaterial(look.hair[0], look.hair[1], look.hair[2], 0.05f, 8.0f);
    auto drawHairCap = [&](float scale, float hairlineBlend) {
        OctRing capRings[2] = { scaleRing(headRings[0], scale, 1.04f, scale), scaleRing(headRings[1], scale, 1.0f, scale) };
        for (int idx : { 7, 0, 1 }) {
            capRings[1].v[idx] = lerp(capRings[0].v[idx], capRings[1].v[idx], hairlineBlend);
        }
        const Vec3 topCap = crownTop * 1.05f;
        loftRings(capRings, 2, &topCap, nullptr, Vec3(0.0f, 0.06f, -0.01f));
    };

    switch (look.hairStyle) {
        case 1:
            drawHairCap(1.06f, 0.35f);
            break;
        case 2: {
            drawHairCap(1.05f, 0.30f);
            static constexpr float SPIKES[7][4] = {
                { 0.0f, 0.09f, 0.075f, 0.02f }, { 0.0f, 0.03f, 0.09f, 0.04f },
                { 0.0f, -0.04f, 0.08f, 0.06f }, { 0.0f, -0.10f, 0.06f, 0.07f },
                { 0.055f, 0.05f, 0.055f, 0.03f }, { -0.055f, 0.05f, 0.055f, 0.03f },
                { 0.06f, -0.04f, 0.05f, 0.05f }
            };
            for (int i = 0; i < 7; ++i) {
                const float x = SPIKES[i][0];
                const float z = SPIKES[i][1];
                const float y = 0.15f - (x * x) * 6.0f - std::max(0.0f, -z - 0.05f) * 0.4f;
                const Vec3 a(x - 0.03f, y - 0.02f, z + 0.025f);
                const Vec3 b(x + 0.03f, y - 0.02f, z + 0.025f);
                const Vec3 c(x, y - 0.02f, z - 0.035f);
                const Vec3 tip(x * 1.3f, y + SPIKES[i][2], z - SPIKES[i][3]);
                meshOutwardRefCenter = Vec3(x, y - 0.03f, z);
                glBegin(GL_TRIANGLES);
                emitOutwardTriangle(a, b, tip); emitOutwardTriangle(b, c, tip); emitOutwardTriangle(c, a, tip);
                glEnd();
                if (i == 6) {
                    meshOutwardRefCenter = Vec3(-x, y - 0.03f, z);
                    glBegin(GL_TRIANGLES);
                    emitOutwardTriangle(Vec3(-a.x, a.y, a.z), Vec3(-b.x, b.y, b.z), Vec3(-tip.x, tip.y, tip.z));
                    emitOutwardTriangle(Vec3(-b.x, b.y, b.z), Vec3(-c.x, c.y, c.z), Vec3(-tip.x, tip.y, tip.z));
                    emitOutwardTriangle(Vec3(-c.x, c.y, c.z), Vec3(-a.x, a.y, a.z), Vec3(-tip.x, tip.y, tip.z));
                    glEnd();
                }
            }
            break;
        }
        case 3:
            drawHairCap(1.06f, 0.30f);
            drawLimbPrism(Vec3(0.0f, 0.07f, -0.12f), Vec3(0.0f, -0.02f, -0.19f), 0.035f, 0.032f, 5, Vec3(0.0f, 1.0f, 0.0f));
            drawLimbPrism(Vec3(0.0f, -0.02f, -0.19f), Vec3(0.0f, -0.16f, -0.18f), 0.032f, 0.012f, 5, Vec3(0.0f, 1.0f, 0.0f));
            break;
        case 4:
            drawHairCap(1.09f, 0.0f);
            glPushMatrix();
            glTranslatef(0.0f, 0.06f, 0.155f);
            glRotatef(-8.0f, 1.0f, 0.0f, 0.0f);
            drawCenteredBox(0.17f, 0.014f, 0.10f);
            glPopMatrix();
            break;
        default:
            break;
    }
}

void drawHead(const Appearance& look, const float* skinColor, float damageRatio) {
    OctRing headRings[5];
    for (int i = 0; i < 5; ++i) headRings[i] = baseHeadRing(i);
    const Vec3 crownTop(0.0f, 0.158f, -0.01f);
    const Vec3 chinBottom(0.0f, -0.14f, 0.02f);

    applyMaterial(skinColor[0], skinColor[1], skinColor[2], 0.08f, 8.0f);
    loftRings(headRings, 5, &crownTop, &chinBottom, Vec3());

    // Nariz e orelhas
    {
        const Vec3 bridge(0.0f, 0.03f, 0.142f), tip(0.0f, -0.035f, 0.178f);
        const Vec3 leftNostril(-0.024f, -0.045f, 0.147f), rightNostril(0.024f, -0.045f, 0.147f), base(0.0f, -0.05f, 0.15f);
        applyMaterial(skinColor[0] * 0.95f, skinColor[1] * 0.92f, skinColor[2] * 0.92f, 0.08f, 8.0f);
        meshOutwardRefCenter = Vec3(0.0f, -0.02f, 0.12f);
        glBegin(GL_TRIANGLES);
        emitOutwardTriangle(bridge, rightNostril, tip);
        emitOutwardTriangle(bridge, tip, leftNostril);
        emitOutwardTriangle(tip, rightNostril, base);
        emitOutwardTriangle(tip, base, leftNostril);
        glEnd();
    }

    applyMaterial(skinColor[0] * 0.9f, skinColor[1] * 0.85f, skinColor[2] * 0.85f, 0.05f, 6.0f);
    for (int side = -1; side <= 1; side += 2) {
        const Vec3 a(side * 0.116f, 0.025f, 0.0f), b(side * 0.116f, -0.045f, -0.004f);
        const Vec3 c(side * 0.138f, -0.010f, -0.022f), d(side * 0.120f, 0.020f, -0.034f);
        meshOutwardRefCenter = Vec3(0.0f, -0.01f, -0.01f);
        glBegin(GL_TRIANGLES);
        emitOutwardTriangle(a, b, c); emitOutwardTriangle(a, c, d); emitOutwardTriangle(b, d, c);
        glEnd();
    }

    drawEyesAndBrows(look, damageRatio);
    drawFacialInjuries(skinColor, damageRatio);

    if (look.beard) {
        applyMaterial(look.hair[0], look.hair[1], look.hair[2], 0.02f, 4.0f);
        OctRing beardRings[3] = {
            scaleRing(headRings[2], 1.05f, 1.0f, 1.05f),
            scaleRing(headRings[3], 1.08f, 1.0f, 1.08f),
            scaleRing(headRings[4], 1.10f, 1.05f, 1.10f)
        };
        beardRings[0].v[0] = headRings[2].v[0] + Vec3(0.0f, -0.035f, 0.005f);
        static constexpr int FRONT_FACE_INDICES[5] = { 6, 7, 0, 1, 2 };
        const Vec3 beardBottom(0.0f, -0.165f, 0.06f);
        loftPartialRings(beardRings, 3, FRONT_FACE_INDICES, 5, &beardBottom, Vec3(0.0f, -0.06f, 0.0f));
    }

    // Protetor bucal
    applyMaterial(0.5f, 0.08f, 0.1f, 0.1f, 10.0f);
    const float mouthZShift = look.beard ? 0.012f : 0.0f;
    drawSurfaceDecal(Vec3(-0.032f, -0.088f, 0.134f + mouthZShift), Vec3(0.032f, -0.088f, 0.134f + mouthZShift),
                     Vec3(0.028f, -0.104f, 0.128f + mouthZShift), Vec3(-0.028f, -0.104f, 0.128f + mouthZShift), 0.005f);

    drawHairStyle(look, headRings, crownTop);
}

// ---------------------------------------------------------------------------
// Sub-partes do modelo hierarquico do lutador
// ---------------------------------------------------------------------------
void computeDamagedSkinColor(const Fighter& fighter, const Appearance& look, float damageRatio, float outSkin[3]) {
    const float hitFlashBoost = fighter.hitFlash * 3.0f;
    outSkin[0] = clampf(lerpf(look.skin[0], 0.75f, damageRatio * 0.30f) + hitFlashBoost * 0.30f, 0.0f, 1.0f);
    outSkin[1] = clampf(lerpf(look.skin[1], 0.35f, damageRatio * 0.35f), 0.0f, 1.0f);
    outSkin[2] = clampf(lerpf(look.skin[2], 0.40f, damageRatio * 0.25f), 0.0f, 1.0f);
}

void drawFighterLegs(const Fighter& fighter, const Appearance& look, const float* skinColor,
                     const Vec3& hips, const Vec3& spineUp, const Vec3& bodyRight) {
    const Vec3 rightAxis = fighter.right();
    const Vec3 forwardAxis = fighter.fwd();
    const Vec3 upAxis(0.0f, 1.0f, 0.0f);
    const float bulk = fighter.bulk;

    const Vec3 leftFoot  = fighter.local(-0.17f * bulk, 0.0f,  0.12f);
    const Vec3 rightFoot = fighter.local( 0.17f * bulk, 0.0f, -0.10f);

    for (int legIdx = 0; legIdx < 2; ++legIdx) {
        const float side = (legIdx == 0) ? -1.0f : 1.0f;
        const Vec3 hipJoint = hips + bodyRight * (side * 0.10f * bulk);
        const Vec3 footPos = (legIdx == 0) ? leftFoot : rightFoot;
        const Vec3 anklePos = footPos + Vec3(0.0f, 0.08f, 0.0f);
        const Vec3 kneePos = solveTwoBoneJoint(hipJoint, anklePos, 0.47f, 0.47f,
                                               hipJoint + forwardAxis * 1.0f + Vec3(0.0f, -0.3f, 0.0f));

        applyMaterial(skinColor[0], skinColor[1], skinColor[2], 0.08f, 8.0f);
        drawLimbPrism(hipJoint, kneePos, 0.08f * bulk, 0.058f * bulk, 5, forwardAxis);
        drawFacetedBlobAt(kneePos, 0.058f * bulk, 5, 3, 40 + legIdx);
        drawLimbPrism(kneePos, anklePos, 0.06f * bulk, 0.04f, 5, forwardAxis);

        applyMaterial(0.12f, 0.12f, 0.15f, 0.1f, 10.0f);
        glPushMatrix();
        glTranslateVec(footPos + Vec3(0.0f, 0.045f, 0.0f) + forwardAxis * 0.04f);
        multLocalFrame(Vec3(), rightAxis, upAxis, forwardAxis);
        drawCenteredBox(0.11f, 0.09f, 0.26f);
        glPopMatrix();

        applyMaterial(0.9f, 0.9f, 0.9f, 0.05f, 6.0f);
        drawLimbPrism(anklePos - Vec3(0.0f, 0.02f, 0.0f), anklePos + Vec3(0.0f, 0.04f, 0.0f), 0.046f, 0.044f, 5, forwardAxis);

        applyMaterial(look.shorts[0], look.shorts[1], look.shorts[2], 0.1f, 10.0f);
        drawLimbPrism(hipJoint + spineUp * 0.04f, lerp(hipJoint, kneePos, 0.42f), 0.105f * bulk, 0.096f * bulk, 6, forwardAxis);
    }
}

void drawFighterShortsAndTorso(const Appearance& look, const float* skinColor, float bulk, float damageRatio,
                               const Vec3& hips, const Vec3& spineUp, const Vec3& bodyRight, const Vec3& bodyForward) {
    glPushMatrix();
    multLocalFrame(hips + spineUp * 0.03f, bodyRight, spineUp, bodyForward);

    // Calcao
    {
        const OctRing shortsRings[4] = {
            makeOvalRing( 0.13f, 0.185f * bulk, 0.135f * bulk, 0.130f * bulk),
            makeOvalRing( 0.08f, 0.192f * bulk, 0.140f * bulk, 0.135f * bulk),
            makeOvalRing(-0.06f, 0.215f * bulk, 0.155f * bulk, 0.160f * bulk),
            makeOvalRing(-0.17f, 0.200f * bulk, 0.140f * bulk, 0.150f * bulk)
        };
        const Vec3 shortsBottom(0.0f, -0.19f, 0.0f);
        applyMaterial(0.94f, 0.93f, 0.90f, 0.05f, 6.0f);
        loftRings(shortsRings, 2, nullptr, nullptr, Vec3(0.0f, 0.10f, 0.0f));
        applyMaterial(look.shorts[0], look.shorts[1], look.shorts[2], 0.1f, 10.0f);
        loftRings(shortsRings + 1, 3, nullptr, &shortsBottom, Vec3(0.0f, -0.05f, 0.0f));

        applyMaterial(std::min(1.0f, look.shorts[0] * 0.5f + 0.45f),
                      std::min(1.0f, look.shorts[1] * 0.5f + 0.45f),
                      std::min(1.0f, look.shorts[2] * 0.5f + 0.45f), 0.05f, 6.0f);
        for (int side = -1; side <= 1; side += 2) {
            drawSurfaceDecal(Vec3(side * 0.200f * bulk,  0.07f,  0.03f), Vec3(side * 0.200f * bulk,  0.07f, -0.03f),
                             Vec3(side * 0.212f * bulk, -0.12f, -0.03f), Vec3(side * 0.212f * bulk, -0.12f,  0.03f), 0.006f);
        }
    }

    // Tronco
    {
        const OctRing torsoRings[5] = {
            makeSymmetricRing(Vec3(0, 0.06f, 0.110f * bulk), Vec3(0.12f * bulk, 0.06f, 0.090f * bulk), Vec3(0.165f * bulk, 0.06f, 0.00f), Vec3(0.12f * bulk, 0.06f, -0.09f * bulk), Vec3(0, 0.06f, -0.10f * bulk)),
            makeSymmetricRing(Vec3(0, 0.20f, 0.128f * bulk), Vec3(0.12f * bulk, 0.20f, 0.100f * bulk), Vec3(0.175f * bulk, 0.21f, 0.00f), Vec3(0.13f * bulk, 0.20f, -0.10f * bulk), Vec3(0, 0.20f, -0.11f * bulk)),
            makeSymmetricRing(Vec3(0, 0.31f, 0.130f * bulk), Vec3(0.10f * bulk, 0.32f, 0.152f * bulk), Vec3(0.200f * bulk, 0.34f, 0.01f), Vec3(0.15f * bulk, 0.34f, -0.11f * bulk), Vec3(0, 0.34f, -0.12f * bulk)),
            makeSymmetricRing(Vec3(0, 0.44f, 0.120f * bulk), Vec3(0.13f * bulk, 0.45f, 0.120f * bulk), Vec3(0.235f * bulk, 0.45f, 0.00f), Vec3(0.16f * bulk, 0.46f, -0.10f * bulk), Vec3(0, 0.46f, -0.11f * bulk)),
            makeSymmetricRing(Vec3(0, 0.52f, 0.050f),        Vec3(0.06f * bulk, 0.53f, 0.050f),        Vec3(0.100f * bulk, 0.54f, 0.00f), Vec3(0.07f * bulk, 0.53f, -0.06f),        Vec3(0, 0.52f, -0.07f)),
        };
        const Vec3 torsoTop(0.0f, 0.55f, 0.0f);
        const Vec3 torsoBottom(0.0f, 0.0f, 0.0f);
        applyMaterial(skinColor[0], skinColor[1], skinColor[2], 0.08f, 8.0f);
        loftRings(torsoRings, 5, &torsoTop, &torsoBottom, Vec3(0.0f, 0.28f, 0.0f));

        applyMaterial(skinColor[0] * 0.82f, skinColor[1] * 0.78f, skinColor[2] * 0.78f, 0.02f, 4.0f);
        drawSurfaceDecal(Vec3(-0.006f, 0.29f, 0.131f * bulk), Vec3(0.006f, 0.29f, 0.131f * bulk),
                         Vec3(0.006f, 0.10f, 0.120f * bulk), Vec3(-0.006f, 0.10f, 0.120f * bulk), 0.004f);

        if (damageRatio > 0.5f) {
            applyMaterial(0.70f, 0.25f, 0.28f, 0.05f, 6.0f);
            drawSurfaceDecal(Vec3(-0.17f * bulk, 0.25f, 0.06f), Vec3(-0.10f * bulk, 0.27f, 0.11f * bulk),
                             Vec3(-0.10f * bulk, 0.20f, 0.11f * bulk), Vec3(-0.16f * bulk, 0.19f, 0.06f), 0.006f);
        }
    }
    glPopMatrix();
}

Vec3 computePunchElbowPole(const Hand& hand, const Vec3& shoulder, float sideSign,
                           const Vec3& rightAxis, const Vec3& upAxis, const Vec3& forwardAxis) {
    const float phaseBlend = (hand.phase == HAND_WINDUP) ? easeInOut(hand.t)
                           : (hand.phase == HAND_EXTEND) ? 1.0f
                           : (hand.phase == HAND_RETRACT ? (1.0f - easeInOut(hand.t)) : 0.0f);
    const float ext = hand.extension();
    const Vec3 idlePole = shoulder + rightAxis * (sideSign * 0.34f) + upAxis * -0.52f + forwardAxis * -0.15f;

    Vec3 activePole = idlePole;
    switch (hand.type) {
        case RETO:   activePole = shoulder + rightAxis * (sideSign * (0.38f + 0.16f * ext)) + upAxis * (-0.42f + 0.14f * ext) + forwardAxis * -0.05f; break;
        case GANCHO: activePole = shoulder + rightAxis * (sideSign * 0.78f) + upAxis * 0.04f + forwardAxis * 0.10f; break;
        case UPPER:  activePole = shoulder + rightAxis * (sideSign * 0.20f) + upAxis * -0.72f + forwardAxis * 0.24f; break;
        case CORPO:  activePole = shoulder + rightAxis * (sideSign * 0.52f) + upAxis * -0.56f + forwardAxis * 0.10f; break;
        default: break;
    }
    return lerp(idlePole, activePole, phaseBlend);
}

Vec3 computePunchWristUpHint(const Hand& hand, const Vec3& armDir, float sideSign,
                             const Vec3& rightAxis, const Vec3& spineUp, const Vec3& forwardAxis) {
    const Vec3 inward = rightAxis * (-sideSign);
    const Vec3 outward = rightAxis * sideSign;
    const Vec3 idleUp = normalize(spineUp + inward * 0.16f);

    Vec3 punchUp = idleUp;
    switch (hand.type) {
        case RETO:   punchUp = normalize(spineUp * 0.30f + inward * 0.95f); break;
        case GANCHO: punchUp = normalize(spineUp * 0.52f + inward * 0.85f); break;
        case UPPER:  punchUp = normalize(-forwardAxis * 0.82f + outward * 0.48f - spineUp * 0.25f); break;
        case CORPO:  punchUp = normalize(spineUp * 0.62f + outward * 0.55f - forwardAxis * 0.45f); break;
        default: break;
    }

    Vec3 blendedUp = normalize(lerp(idleUp, punchUp, hand.extension()));
    return (length(cross(armDir, blendedUp)) < 0.25f) ? spineUp : blendedUp;
}

void computeGloveColors(const Fighter& fighter, const Hand& hand, const Appearance& look,
                        float outBaseColor[3], RgbColor& outEmission) {
    outBaseColor[0] = look.gloves[0];
    outBaseColor[1] = look.gloves[1];
    outBaseColor[2] = look.gloves[2];
    outEmission = { 0.0f, 0.0f, 0.0f };

    const bool showOpponentTelegraph = !fighter.isPlayer &&
                                       (hand.phase == HAND_WINDUP || (hand.phase == HAND_EXTEND && hand.t < 0.25f));
    if (showOpponentTelegraph) {
        const RgbColor telegraph = punchTelegraphColor(hand.type);
        const float weight = (hand.phase == HAND_WINDUP) ? (0.55f + 0.45f * hand.t) : (1.0f - hand.t / 0.25f);
        const float pulse = 0.82f + 0.18f * std::sin(sceneTime * 28.0f);
        const float colorBlend = clampf(0.88f * weight, 0.0f, 0.90f);

        outBaseColor[0] = lerpf(outBaseColor[0], telegraph.r, colorBlend);
        outBaseColor[1] = lerpf(outBaseColor[1], telegraph.g, colorBlend);
        outBaseColor[2] = lerpf(outBaseColor[2], telegraph.b, colorBlend);

        const float emitStrength = (0.38f + 0.42f * weight) * pulse;
        outEmission = { telegraph.r * emitStrength, telegraph.g * emitStrength, telegraph.b * emitStrength };
    }

    if (fighter.furyTimer > 0.0f) {
        outEmission.r += 0.45f;
        outEmission.g += 0.05f;
    }
}

void drawFighterArmsAndGloves(const Fighter& fighter, const Appearance& look, const float* skinColor,
                              DrawMode mode, int litMittHand, const Vec3& spineUp) {
    const Vec3 rightAxis = fighter.right();
    const Vec3 forwardAxis = fighter.fwd();
    const Vec3 upAxis(0.0f, 1.0f, 0.0f);
    const float bulk = fighter.bulk;

    for (int handIdx = 0; handIdx < 2; ++handIdx) {
        const float sideSign = (handIdx == 0) ? -1.0f : 1.0f;
        const Hand& hand = fighter.hands[handIdx];
        const Vec3 shoulder = fighter.shoulderPos(handIdx);
        const Vec3 glovePos = hand.pos;

        const Vec3 elbowPole = computePunchElbowPole(hand, shoulder, sideSign, rightAxis, upAxis, forwardAxis);
        const Vec3 elbow = solveTwoBoneJoint(shoulder, glovePos, 0.31f * std::sqrt(bulk), 0.30f, elbowPole);
        const Vec3 armDir = normalize(glovePos - elbow);
        const Vec3 wrist = glovePos - armDir * 0.13f;

        applyMaterial(skinColor[0], skinColor[1], skinColor[2], 0.08f, 8.0f);
        if (mode == DRAW_FULL_BODY) {
            glPushMatrix();
            glTranslateVec(shoulder);
            drawFacetedBlob(0.074f * bulk, 0.07f * bulk, 0.074f * bulk, 7, 4, 50 + handIdx, 0.03f);
            glPopMatrix();
        }
        drawLimbPrism(shoulder, elbow, 0.064f * bulk, 0.05f * bulk, 5, forwardAxis);
        drawFacetedBlobAt(elbow, 0.05f * bulk, 5, 3, 52 + handIdx);
        drawLimbPrism(elbow, wrist, 0.052f * bulk, 0.042f, 5, forwardAxis);

        if (fighter.useMitts && look.mitts) {
            drawCoachMittPad(glovePos, -forwardAxis, handIdx == litMittHand);
            continue;
        }

        const Vec3 wristUpHint = computePunchWristUpHint(hand, armDir, sideSign, rightAxis, spineUp, forwardAxis);
        float gloveBaseColor[3];
        RgbColor gloveEmission;
        computeGloveColors(fighter, hand, look, gloveBaseColor, gloveEmission);
        drawBoxingGlove(glovePos, armDir, wristUpHint, sideSign, gloveBaseColor, gloveEmission);
    }
}

void drawFighter(const Fighter& fighter, const Appearance& look, DrawMode mode, int litMittHand = -1) {
    const float damageRatio = 1.0f - clampf(fighter.hp / fighter.maxHp, 0.0f, 1.0f);
    float skinColor[3];
    computeDamagedSkinColor(fighter, look, damageRatio, skinColor);

    const GLboolean wasCulling = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);

    const Vec3 head = fighter.headPos();
    Vec3 hips = fighter.local(fighter.lean * 0.05f, 0.95f - fighter.duck * 0.15f - fighter.punchDip() * 0.55f, 0.0f);
    if (fighter.downAnim > 0.001f) {
        hips = lerp(hips, fighter.local(0.0f, 0.2f, -0.35f), easeInOut(fighter.downAnim));
    }

    const Vec3 spineUp = normalize(head - hips);
    const Vec3 baseForward = normalize(cross(spineUp, fighter.right()));
    const Vec3 baseRight = normalize(cross(baseForward, spineUp));

    const float twistAngle = fighter.torsoTwist() * 0.85f;
    const float cosTw = std::cos(twistAngle);
    const float sinTw = std::sin(twistAngle);
    const Vec3 bodyRight = normalize(baseRight * cosTw + baseForward * sinTw);
    const Vec3 bodyForward = normalize(baseForward * cosTw - baseRight * sinTw);

    if (mode == DRAW_FULL_BODY) {
        drawFighterLegs(fighter, look, skinColor, hips, spineUp, bodyRight);
        drawFighterShortsAndTorso(look, skinColor, fighter.bulk, damageRatio, hips, spineUp, bodyRight, bodyForward);

        applyMaterial(skinColor[0], skinColor[1], skinColor[2], 0.08f, 8.0f);
        drawLimbPrism(hips + spineUp * 0.52f, head - spineUp * 0.08f, 0.07f * fighter.bulk, 0.06f, 6, bodyForward);

        const Vec3 headUp = normalize(spineUp - fighter.snap * 2.5f);
        const Vec3 headForward = normalize(cross(headUp, baseRight));
        const Vec3 headRight = normalize(cross(headForward, headUp));
        glPushMatrix();
        multLocalFrame(head, headRight, headUp, headForward);
        drawHead(look, skinColor, damageRatio);
        glPopMatrix();
    }

    drawFighterArmsAndGloves(fighter, look, skinColor, mode, litMittHand, spineUp);
    if (wasCulling) glEnable(GL_CULL_FACE);
}

// ---------------------------------------------------------------------------
// Cenario: ringue, arquibancada, trelica de luzes e academia
// ---------------------------------------------------------------------------
void drawDecorGymBag() {
    const Vec3 anchor(-4.5f, 4.0f, -3.5f);
    const Vec3 bagCenter(-4.5f, 1.35f, -3.5f);
    const Vec3 bagTop = bagCenter + Vec3(0.0f, 0.55f, 0.0f);
    const Vec3 bagBottom = bagCenter - Vec3(0.0f, 0.55f, 0.0f);

    applyMaterial(0.6f, 0.6f, 0.65f, 0.9f, 80.0f);
    drawCylinderSegment(anchor, bagTop + Vec3(0.0f, 0.12f, 0.0f), 0.012f, 0.012f, 6);
    for (int side = -1; side <= 1; side += 2) {
        drawCylinderSegment(bagTop + Vec3(0.0f, 0.12f, 0.0f), bagTop + Vec3(side * 0.18f, 0.0f, 0.0f), 0.008f, 0.008f, 5);
    }

    bindSceneTexture(TEX_BAG);
    applyMaterial(0.55f, 0.12f, 0.10f, 0.35f, 25.0f);
    drawCylinderSegment(bagBottom, bagTop, 0.26f, 0.26f, 22);
    unbindSceneTexture();

    applyMaterial(0.45f, 0.10f, 0.08f, 0.35f, 25.0f);
    glPushMatrix(); glTranslateVec(bagTop);    glScalef(0.26f, 0.06f, 0.26f); drawSphere(1.0f, 18, 8); glPopMatrix();
    glPushMatrix(); glTranslateVec(bagBottom); glScalef(0.26f, 0.08f, 0.26f); drawSphere(1.0f, 18, 8); glPopMatrix();
}

void drawBoxingRing(bool markStencilFloor) {
    if (markStencilFloor) {
        glEnable(GL_STENCIL_TEST);
        glStencilFunc(GL_ALWAYS, 1, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    }
    bindSceneTexture(TEX_CANVAS);
    applyMaterial(1.0f, 1.0f, 1.0f, 0.08f, 6.0f);
    drawSubdividedFloor(RING_X_MIN, RING_Z_MIN, RING_X_MAX, RING_Z_MAX, 0.0f, 28, 0.0f, 1.0f, 1.0f, 0.0f);
    if (markStencilFloor) glDisable(GL_STENCIL_TEST);

    bindSceneTexture(TEX_APRON);
    applyMaterial(1.0f, 1.0f, 1.0f, 0.1f, 8.0f);
    drawTexturedQuad(Vec3(RING_X_MIN, -1, RING_Z_MAX), Vec3(RING_X_MAX, -1, RING_Z_MAX), Vec3(RING_X_MAX, 0, RING_Z_MAX), Vec3(RING_X_MIN, 0, RING_Z_MAX), 0, 0, 1.2f, 1);
    drawTexturedQuad(Vec3(RING_X_MAX, -1, RING_Z_MIN), Vec3(RING_X_MIN, -1, RING_Z_MIN), Vec3(RING_X_MIN, 0, RING_Z_MIN), Vec3(RING_X_MAX, 0, RING_Z_MIN), 0, 0, 1.2f, 1);
    drawTexturedQuad(Vec3(RING_X_MAX, -1, RING_Z_MAX), Vec3(RING_X_MAX, -1, RING_Z_MIN), Vec3(RING_X_MAX, 0, RING_Z_MIN), Vec3(RING_X_MAX, 0, RING_Z_MAX), 0, 0, 1.2f, 1);
    drawTexturedQuad(Vec3(RING_X_MIN, -1, RING_Z_MIN), Vec3(RING_X_MIN, -1, RING_Z_MAX), Vec3(RING_X_MIN, 0, RING_Z_MAX), Vec3(RING_X_MIN, 0, RING_Z_MIN), 0, 0, 1.2f, 1);
    unbindSceneTexture();

    constexpr float POST_X = 2.85f, POST_Z0 = -3.45f, POST_Z1 = 2.25f;
    const Vec3 postPositions[4] = {
        Vec3(-POST_X, 0.0f, POST_Z0), Vec3(POST_X, 0.0f, POST_Z0),
        Vec3( POST_X, 0.0f, POST_Z1), Vec3(-POST_X, 0.0f, POST_Z1)
    };
    static constexpr float POST_COLORS[4][3] = {
        { 0.8f, 0.1f, 0.1f }, { 0.95f, 0.95f, 0.95f }, { 0.1f, 0.2f, 0.8f }, { 0.95f, 0.95f, 0.95f }
    };
    for (int i = 0; i < 4; ++i) {
        applyMaterial(0.7f, 0.7f, 0.75f, 0.9f, 90.0f);
        glPushMatrix(); glTranslateVec(postPositions[i]); glRotatef(-90.0f, 1.0f, 0.0f, 0.0f); gluCylinder(quadricObj, 0.07f, 0.07f, 1.45f, 14, 1); glPopMatrix();
        applyMaterial(POST_COLORS[i][0], POST_COLORS[i][1], POST_COLORS[i][2], 0.3f, 25.0f);
        glPushMatrix(); glTranslateVec(postPositions[i] + Vec3(0.0f, 0.85f, 0.0f)); drawCenteredBox(0.22f, 0.95f, 0.22f); glPopMatrix();
    }

    static constexpr float ROPE_HEIGHTS[3] = { 0.45f, 0.85f, 1.25f };
    static constexpr float ROPE_COLORS[3][3] = { { 0.15f, 0.25f, 0.85f }, { 0.95f, 0.95f, 0.95f }, { 0.85f, 0.12f, 0.12f } };
    for (int level = 0; level < 3; ++level) {
        applyMaterial(ROPE_COLORS[level][0], ROPE_COLORS[level][1], ROPE_COLORS[level][2], 0.5f, 40.0f);
        for (int i = 0; i < 4; ++i) {
            const Vec3 ropeA = postPositions[i] + Vec3(0.0f, ROPE_HEIGHTS[level], 0.0f);
            const Vec3 ropeB = postPositions[(i + 1) % 4] + Vec3(0.0f, ROPE_HEIGHTS[level], 0.0f);
            const Vec3 sagMid = (ropeA + ropeB) * 0.5f + Vec3(0.0f, -0.04f, 0.0f);
            drawCylinderSegment(ropeA, sagMid, 0.022f, 0.022f, 8);
            drawCylinderSegment(sagMid, ropeB, 0.022f, 0.022f, 8);
        }
    }
}

void drawArenaCrowd(const Game& gameRef, int& outDrawnSections, int& outTotalSections) {
    outDrawnSections = 0;
    outTotalSections = 0;

    const Vec3 camEye = gameRef.cam.eye;
    const Vec3 camForward = normalize(gameRef.cam.target - gameRef.cam.eye);
    const float aspect = gameRef.winW / static_cast<float>(std::max(1, gameRef.winH));
    const float tanHalfVert = std::tan(gameRef.cam.fov * 0.5f * DEG2RAD);
    const float frustumConeAngle = std::atan(tanHalfVert * std::sqrt(1.0f + aspect * aspect));

    bindSceneTexture(TEX_CROWD);
    constexpr int SEGMENTS_PER_SIDE = 4;
    constexpr float HALF_SPAN = 8.0f;
    struct BleacherTier { float nearDist, farDist, bottomY, topY; };
    static constexpr BleacherTier TIERS[2] = { { 6.5f, 11.0f, -0.9f, 2.6f }, { 11.4f, 16.0f, 3.0f, 7.6f } };

    int sectionIndex = 0;
    const Vec3 ringCenter(RING_CENTER_X, 0.0f, RING_CENTER_Z);
    for (int side = 0; side < 4; ++side) {
        const Vec3 outward = (side == 0) ? Vec3(0, 0, 1) : (side == 1 ? Vec3(0, 0, -1) : (side == 2 ? Vec3(1, 0, 0) : Vec3(-1, 0, 0)));
        const Vec3 tangent = cross(Vec3(0.0f, 1.0f, 0.0f), outward);

        for (const BleacherTier& tier : TIERS) {
            for (int seg = 0; seg < SEGMENTS_PER_SIDE; ++seg, ++sectionIndex) {
                ++outTotalSections;
                const float spanA = -HALF_SPAN + seg * (2.0f * HALF_SPAN / SEGMENTS_PER_SIDE);
                const float spanB = spanA + (2.0f * HALF_SPAN / SEGMENTS_PER_SIDE);
                const Vec3 p0 = ringCenter + outward * tier.nearDist + tangent * spanA + Vec3(0.0f, tier.bottomY, 0.0f);
                const Vec3 p1 = ringCenter + outward * tier.nearDist + tangent * spanB + Vec3(0.0f, tier.bottomY, 0.0f);
                const Vec3 p2 = ringCenter + outward * tier.farDist  + tangent * spanB + Vec3(0.0f, tier.topY, 0.0f);
                const Vec3 p3 = ringCenter + outward * tier.farDist  + tangent * spanA + Vec3(0.0f, tier.topY, 0.0f);

                // Frustum culling por cone x esfera envolvente
                const Vec3 sectionCenter = (p0 + p1 + p2 + p3) * 0.25f;
                const float boundingRadius = length(p2 - p0) * 0.5f;
                const Vec3 toSection = sectionCenter - camEye;
                const float dist = length(toSection);
                if (dist > boundingRadius) {
                    const float centerAngle = std::acos(clampf(dot(toSection / dist, camForward), -1.0f, 1.0f));
                    const float angularRadius = std::asin(clampf(boundingRadius / dist, 0.0f, 1.0f));
                    if (centerAngle - angularRadius > frustumConeAngle) continue;
                }

                ++outDrawnSections;
                const float cheerBob = std::sin(sceneTime * 9.0f + sectionIndex * 1.7f) * 0.06f * gameRef.crowdHype;
                const float brightness = 0.75f + 0.25f * gameRef.crowdHype;
                applyMaterial(brightness, brightness, brightness, 0.0f, 1.0f);
                glPushMatrix();
                glTranslatef(0.0f, cheerBob, 0.0f);
                drawTexturedQuad(p0, p1, p2, p3, seg * 0.4f, 0.0f, seg * 0.4f + 0.4f, 2.0f);
                glPopMatrix();
            }
        }
    }
    unbindSceneTexture();

    bindSceneTexture(TEX_BANNER);
    applyMaterial(1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.25f, 0.20f, 0.05f);
    glDisable(GL_CULL_FACE);
    drawTexturedQuad(Vec3(-3, 8.2f, RING_CENTER_Z - 16.2f), Vec3(3, 8.2f, RING_CENTER_Z - 16.2f), Vec3(3, 9.7f, RING_CENTER_Z - 16.2f), Vec3(-3, 9.7f, RING_CENTER_Z - 16.2f), 0, 0, 1, 1);
    drawTexturedQuad(Vec3(3, 8.2f, RING_CENTER_Z + 16.2f), Vec3(-3, 8.2f, RING_CENTER_Z + 16.2f), Vec3(-3, 9.7f, RING_CENTER_Z + 16.2f), Vec3(3, 9.7f, RING_CENTER_Z + 16.2f), 0, 0, 1, 1);
    unbindSceneTexture();
}

void drawOverheadLightTruss(bool isGym) {
    const float trussY = isGym ? 4.6f : 5.4f;
    constexpr float X0 = -2.6f, X1 = 2.6f, Z0 = -3.2f, Z1 = 2.0f;

    applyMaterial(0.25f, 0.25f, 0.28f, 0.6f, 50.0f);
    glPushMatrix(); glTranslatef(0.0f, trussY, Z0); drawCenteredBox(X1 - X0, 0.15f, 0.15f); glPopMatrix();
    glPushMatrix(); glTranslatef(0.0f, trussY, Z1); drawCenteredBox(X1 - X0, 0.15f, 0.15f); glPopMatrix();
    glPushMatrix(); glTranslatef(X0, trussY, (Z0 + Z1) * 0.5f); drawCenteredBox(0.15f, 0.15f, Z1 - Z0); glPopMatrix();
    glPushMatrix(); glTranslatef(X1, trussY, (Z0 + Z1) * 0.5f); drawCenteredBox(0.15f, 0.15f, Z1 - Z0); glPopMatrix();

    for (int i = 0; i < 4; ++i) {
        const float x = (i % 2) ? X1 : X0;
        const float z = (i / 2) ? Z1 : Z0;
        drawCylinderSegment(Vec3(x, trussY, z), Vec3(x, 12.0f, z), 0.01f, 0.01f, 4);
    }

    for (int i = 0; i < 4; ++i) {
        const float x = (i % 2) ? (X1 - 0.5f) : (X0 + 0.5f);
        const float z = (i / 2) ? (Z1 - 0.4f) : (Z0 + 0.4f);
        applyMaterial(0.15f, 0.15f, 0.15f, 0.5f, 40.0f);
        glPushMatrix();
        glTranslatef(x, trussY - 0.1f, z);
        glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
        gluCylinder(quadricObj, 0.18f, 0.22f, 0.30f, 16, 1);
        applyMaterial(1.0f, 1.0f, 0.9f, 0.0f, 1.0f, 1.0f, 0.95f, 0.8f);
        glTranslatef(0.0f, 0.0f, 0.28f);
        gluDisk(quadricObj, 0.0f, 0.20f, 16, 1);
        glPopMatrix();
    }
}

void drawVolumetricLightCones(bool isGym) {
    const float apexY = isGym ? 4.3f : 5.1f;
    glDisable(GL_LIGHTING);
    unbindSceneTexture();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);

    for (int i = 0; i < 4; ++i) {
        const float x = (i % 2) ? 2.1f : -2.1f;
        const float z = (i / 2) ? 1.6f : -2.8f;
        const Vec3 apex(x, apexY, z);
        const Vec3 coneBase(x * 0.35f, 0.0f, RING_CENTER_Z + (z - RING_CENTER_Z) * 0.35f);

        glBegin(GL_TRIANGLE_FAN);
        glColor4f(1.0f, 0.95f, 0.8f, isGym ? 0.05f : 0.09f);
        glVertex3f(apex.x, apex.y, apex.z);
        for (int k = 0; k <= 24; ++k) {
            const float angle = (k / 24.0f) * 2.0f * PI;
            glColor4f(1.0f, 0.95f, 0.8f, 0.0f);
            glVertex3f(coneBase.x + std::cos(angle) * 1.6f, coneBase.y, coneBase.z + std::sin(angle) * 1.6f);
        }
        glEnd();
    }

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void drawGymEnvironment() {
    bindSceneTexture(TEX_CONCRETE);
    applyMaterial(0.90f, 0.88f, 0.85f, 0.0f, 1.0f);
    constexpr float WALL_DIST = 7.0f, WALL_BOTTOM = -1.0f, WALL_TOP = 5.5f;
    drawTexturedQuad(Vec3(-WALL_DIST, WALL_BOTTOM, RING_CENTER_Z - WALL_DIST), Vec3( WALL_DIST, WALL_BOTTOM, RING_CENTER_Z - WALL_DIST), Vec3( WALL_DIST, WALL_TOP, RING_CENTER_Z - WALL_DIST), Vec3(-WALL_DIST, WALL_TOP, RING_CENTER_Z - WALL_DIST), 0, 0, 4, 2);
    drawTexturedQuad(Vec3( WALL_DIST, WALL_BOTTOM, RING_CENTER_Z + WALL_DIST), Vec3(-WALL_DIST, WALL_BOTTOM, RING_CENTER_Z + WALL_DIST), Vec3(-WALL_DIST, WALL_TOP, RING_CENTER_Z + WALL_DIST), Vec3( WALL_DIST, WALL_TOP, RING_CENTER_Z + WALL_DIST), 0, 0, 4, 2);
    drawTexturedQuad(Vec3(-WALL_DIST, WALL_BOTTOM, RING_CENTER_Z + WALL_DIST), Vec3(-WALL_DIST, WALL_BOTTOM, RING_CENTER_Z - WALL_DIST), Vec3(-WALL_DIST, WALL_TOP, RING_CENTER_Z - WALL_DIST), Vec3(-WALL_DIST, WALL_TOP, RING_CENTER_Z + WALL_DIST), 0, 0, 4, 2);
    drawTexturedQuad(Vec3( WALL_DIST, WALL_BOTTOM, RING_CENTER_Z - WALL_DIST), Vec3( WALL_DIST, WALL_BOTTOM, RING_CENTER_Z + WALL_DIST), Vec3( WALL_DIST, WALL_TOP, RING_CENTER_Z + WALL_DIST), Vec3( WALL_DIST, WALL_TOP, RING_CENTER_Z - WALL_DIST), 0, 0, 4, 2);
    unbindSceneTexture();

    for (int i = 0; i < 3; ++i) {
        applyMaterial(0.6f, 0.75f, 0.9f, 0.0f, 1.0f, 0.5f, 0.6f, 0.75f);
        const float winX = -4.0f + i * 4.0f;
        drawTexturedQuad(Vec3(winX - 1.0f, 2.5f, RING_CENTER_Z - WALL_DIST + 0.02f),
                         Vec3(winX + 1.0f, 2.5f, RING_CENTER_Z - WALL_DIST + 0.02f),
                         Vec3(winX + 1.0f, 4.2f, RING_CENTER_Z - WALL_DIST + 0.02f),
                         Vec3(winX - 1.0f, 4.2f, RING_CENTER_Z - WALL_DIST + 0.02f), 0, 0, 1, 1);
    }

    bindSceneTexture(TEX_BANNER);
    applyMaterial(1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.20f, 0.15f, 0.05f);
    drawTexturedQuad(Vec3(-WALL_DIST + 0.02f, 2.4f, RING_CENTER_Z + 2.0f),
                     Vec3(-WALL_DIST + 0.02f, 2.4f, RING_CENTER_Z - 2.0f),
                     Vec3(-WALL_DIST + 0.02f, 3.4f, RING_CENTER_Z - 2.0f),
                     Vec3(-WALL_DIST + 0.02f, 3.4f, RING_CENTER_Z + 2.0f), 0, 0, 1, 1);
    unbindSceneTexture();

    applyMaterial(0.15f, 0.15f, 0.18f, 0.3f, 20.0f);
    glPushMatrix(); glTranslatef(4.6f, -0.6f, -3.5f); drawCenteredBox(0.5f, 0.15f, 1.6f); glPopMatrix();
    applyMaterial(0.4f, 0.4f, 0.42f, 0.8f, 80.0f);
    drawCylinderSegment(Vec3(3.7f, -0.05f, -3.0f), Vec3(5.5f, -0.05f, -3.0f), 0.02f, 0.02f, 8);
    applyMaterial(0.1f, 0.1f, 0.1f, 0.4f, 30.0f);
    for (int side = 0; side < 2; ++side) {
        glPushMatrix();
        glTranslatef(side ? 5.3f : 3.9f, -0.05f, -3.0f);
        glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
        gluCylinder(quadricObj, 0.22f, 0.22f, 0.06f, 20, 1);
        gluDisk(quadricObj, 0.02f, 0.22f, 20, 1);
        glPopMatrix();
    }

    drawDecorGymBag();
}

// ---------------------------------------------------------------------------
// Sombras planares, iluminacao e modo PS1
// ---------------------------------------------------------------------------
void beginPlanarShadowPass(const GLfloat lightHomog[4], float shadowAlpha) {
    const GLfloat floorPlane[4] = { 0.0f, 1.0f, 0.0f, -0.004f };
    GLfloat projMatrix[16];
    buildPlanarShadowMatrix(projMatrix, floorPlane, lightHomog);

    glDisable(GL_LIGHTING);
    unbindSceneTexture();
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_STENCIL_TEST);
    glStencilFunc(GL_EQUAL, 1, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_INCR);
    glDepthMask(GL_FALSE);
    glColor4f(0.0f, 0.0f, 0.0f, shadowAlpha);

    renderingShadowPass = true;
    glPushMatrix();
    glMultMatrixf(projMatrix);
}

void endPlanarShadowPass(bool restoreLighting) {
    glPopMatrix();
    renderingShadowPass = false;
    glDepthMask(GL_TRUE);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_BLEND);
    if (restoreLighting) glEnable(GL_LIGHTING);
}

void configureGlLight(GLenum lightId, const Vec3& pos, float w, float r, float g, float b, float specular) {
    const GLfloat position[4] = { pos.x, pos.y, pos.z, w };
    const GLfloat diffuse[4]  = { r, g, b, 1.0f };
    const GLfloat specCol[4]  = { specular, specular, specular, 1.0f };
    const GLfloat zeroAmb[4]  = { 0.0f, 0.0f, 0.0f, 1.0f };

    glLightfv(lightId, GL_POSITION, position);
    glLightfv(lightId, GL_DIFFUSE, diffuse);
    glLightfv(lightId, GL_SPECULAR, specCol);
    glLightfv(lightId, GL_AMBIENT, zeroAmb);
    glEnable(lightId);
}

Vec3 configureSceneLights(const Game& gameRef, bool isGym) {
    glEnable(GL_LIGHTING);
    glLightModeli(GL_LIGHT_MODEL_LOCAL_VIEWER, GL_TRUE);
    for (int i = 0; i < 4; ++i) glDisable(GL_LIGHT0 + i);

    const GLfloat globalAmbient[4] = { isGym ? 0.24f : 0.13f, isGym ? 0.23f : 0.13f, isGym ? 0.22f : 0.17f, 1.0f };
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, globalAmbient);

    const Vec3 spotlightPos(0.3f, 6.5f, RING_CENTER_Z + 0.6f);
    configureGlLight(GL_LIGHT0, spotlightPos, 1.0f, isGym ? 0.85f : 1.05f, isGym ? 0.80f : 1.0f, isGym ? 0.65f : 0.90f, 1.0f);
    const GLfloat spotDir[3] = { -0.05f, -1.0f, -0.1f };
    glLightfv(GL_LIGHT0, GL_SPOT_DIRECTION, spotDir);
    glLightf(GL_LIGHT0, GL_SPOT_CUTOFF, isGym ? 60.0f : 42.0f);
    glLightf(GL_LIGHT0, GL_SPOT_EXPONENT, isGym ? 2.0f : 5.0f);
    glLightf(GL_LIGHT0, GL_CONSTANT_ATTENUATION, 1.0f);
    glLightf(GL_LIGHT0, GL_LINEAR_ATTENUATION, 0.015f);

    configureGlLight(GL_LIGHT1, Vec3(-0.4f, 0.7f, 0.6f), 0.0f, 0.30f, 0.28f, 0.32f, 0.1f);
    glLightf(GL_LIGHT1, GL_SPOT_CUTOFF, 180.0f);

    configureGlLight(GL_LIGHT2, Vec3(0.0f, 3.0f, -6.0f), 1.0f, 0.35f, 0.25f, 0.15f, 0.4f);
    glLightf(GL_LIGHT2, GL_SPOT_CUTOFF, 180.0f);
    glLightf(GL_LIGHT2, GL_QUADRATIC_ATTENUATION, 0.02f);

    if (gameRef.flashTimer > 0.0f && !isGym) {
        const float intensity = (gameRef.flashTimer / 0.12f) * 1.5f;
        configureGlLight(GL_LIGHT3, gameRef.flashPos, 1.0f, intensity, intensity, intensity, intensity);
        glLightf(GL_LIGHT3, GL_SPOT_CUTOFF, 180.0f);
        glLightf(GL_LIGHT3, GL_QUADRATIC_ATTENUATION, 0.01f);
    }
    return spotlightPos;
}

void presentPs1LowResBuffer(int viewW, int viewH, int windowW, int windowH) {
    static GLuint framebufferTexId = 0;
    static int allocatedW = 0;
    static int allocatedH = 0;

    int pow2W = 1, pow2H = 1;
    while (pow2W < viewW) pow2W <<= 1;
    while (pow2H < viewH) pow2H <<= 1;

    if (!framebufferTexId) glGenTextures(1, &framebufferTexId);
    glBindTexture(GL_TEXTURE_2D, framebufferTexId);
    if (pow2W != allocatedW || pow2H != allocatedH) {
        allocatedW = pow2W;
        allocatedH = pow2H;
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, allocatedW, allocatedH, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    }
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, viewW, viewH);

    glViewport(0, 0, windowW, windowH);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 1, 0, 1, -1, 1);
    glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);

    const float maxU = viewW / static_cast<float>(allocatedW);
    const float maxV = viewH / static_cast<float>(allocatedH);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
    glTexCoord2f(maxU, 0.0f); glVertex2f(1.0f, 0.0f);
    glTexCoord2f(maxU, maxV); glVertex2f(1.0f, 1.0f);
    glTexCoord2f(0.0f, maxV); glVertex2f(0.0f, 1.0f);
    glEnd();

    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_DEPTH_TEST);
}

void renderSweatParticles(const std::vector<Particle>& particles) {
    if (particles.empty()) return;

    glDisable(GL_LIGHTING);
    unbindSceneTexture();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glPointSize(4.0f);

    glBegin(GL_POINTS);
    for (const Particle& particle : particles) {
        const float alpha = clampf(particle.life / particle.maxLife, 0.0f, 1.0f) * 0.8f;
        glColor4f(particle.r, particle.g, particle.b, alpha);
        glVertex3f(particle.p.x, particle.p.y, particle.p.z);
    }
    glEnd();
    glDisable(GL_BLEND);
}

} // namespace

// ============================================================================
//  Interface publica de Scene
// ============================================================================
void init() {
    quadricObj = gluNewQuadric();
    gluQuadricNormals(quadricObj, GLU_SMOOTH);
    gluQuadricTexture(quadricObj, GL_TRUE);
}

bool project(const Vec3& worldPos, float& outScreenX, float& outScreenY) {
    GLdouble winX, winY, winZ;
    if (gluProject(worldPos.x, worldPos.y, worldPos.z,
                   modelviewMatrix, projectionMatrix, viewportRect,
                   &winX, &winY, &winZ) != GL_TRUE) {
        return false;
    }
    outScreenX = static_cast<float>(winX) * viewportToWindowScaleX;
    outScreenY = static_cast<float>(winY) * viewportToWindowScaleY;
    return winZ > 0.0 && winZ < 1.0;
}

void render(const Game& gameRef) {
    sceneTime = gameRef.gameTime;
    ps1ModeActive = gameRef.ps1;

    static bool previousPs1State = false;
    if (ps1ModeActive != previousPs1State) {
        Textures::setNearest(ps1ModeActive);
        previousPs1State = ps1ModeActive;
    }

    int viewW = gameRef.winW;
    int viewH = gameRef.winH;
    if (ps1ModeActive) {
        viewH = std::min(gameRef.winH, 240);
        viewW = std::max(1, static_cast<int>(std::lround(viewH * gameRef.winW / static_cast<double>(gameRef.winH))));
    }
    viewportToWindowScaleX = gameRef.winW / static_cast<float>(viewW);
    viewportToWindowScaleY = gameRef.winH / static_cast<float>(viewH);

    const bool isGym = (gameRef.state == GS_TRAIN || gameRef.state == GS_TRAIN_RESULT);
    const bool isFirstPerson = (gameRef.state == GS_FIGHT || gameRef.state == GS_TRAIN);

    const RgbColor skyColor = isGym ? RgbColor{ 0.08f, 0.08f, 0.09f } : RgbColor{ 0.03f, 0.03f, 0.05f };
    glClearColor(skyColor.r, skyColor.g, skyColor.b, 1.0f);
    glClearStencil(0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

    glViewport(0, 0, viewW, viewH);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(gameRef.cam.fov, gameRef.winW / static_cast<double>(std::max(1, gameRef.winH)),
                   isFirstPerson ? 0.03 : 0.1, 150.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(gameRef.cam.eye.x, gameRef.cam.eye.y, gameRef.cam.eye.z,
              gameRef.cam.target.x, gameRef.cam.target.y, gameRef.cam.target.z,
              gameRef.cam.up.x, gameRef.cam.up.y, gameRef.cam.up.z);

    glGetDoublev(GL_MODELVIEW_MATRIX, modelviewMatrix);
    glGetDoublev(GL_PROJECTION_MATRIX, projectionMatrix);
    glGetIntegerv(GL_VIEWPORT, viewportRect);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_NORMALIZE);
    glShadeModel((gameRef.smooth && !ps1ModeActive) ? GL_SMOOTH : GL_FLAT);
    glPolygonMode(GL_FRONT_AND_BACK, gameRef.wire ? GL_LINE : GL_FILL);
    glCullFace(GL_BACK);
    glDisable(GL_CULL_FACE);

    if (gameRef.fog) {
        glEnable(GL_FOG);
        const GLfloat fogColor[4] = { skyColor.r, skyColor.g, skyColor.b, 1.0f };
        glFogfv(GL_FOG_COLOR, fogColor);
        glFogi(GL_FOG_MODE, GL_EXP2);
        glFogf(GL_FOG_DENSITY, isGym ? 0.03f : 0.045f);
    } else {
        glDisable(GL_FOG);
    }

    const Vec3 spotlightPos = configureSceneLights(gameRef, isGym);
    if (!gameRef.lighting) glDisable(GL_LIGHTING);

    // Piso externo, ringue e ambiente
    bindSceneTexture(isGym ? TEX_WOOD : TEX_CONCRETE);
    applyMaterial(isGym ? 0.9f : 0.6f, isGym ? 0.9f : 0.6f, isGym ? 0.9f : 0.65f, 0.05f, 4.0f);
    drawSubdividedFloor(-20.0f, -20.6f, 20.0f, 19.4f, -1.0f, 30, 0.0f, 0.0f, 12.0f, 12.0f);
    unbindSceneTexture();

    drawBoxingRing(true);
    if (isGym) {
        drawGymEnvironment();
    } else {
        int drawnSections = 0, totalSections = 0;
        drawArenaCrowd(gameRef, drawnSections, totalSections);
        const_cast<Game&>(gameRef).crowdDrawn = drawnSections;
        const_cast<Game&>(gameRef).crowdTotal = totalSections;
    }
    drawOverheadLightTruss(isGym);

    // Sombras planares projetadas na lona
    const bool showOpponent = (gameRef.state != GS_TRAIN_RESULT);
    const bool showPlayer = isFirstPerson;
    if (gameRef.shadows) {
        const GLfloat lightHomog[4] = { spotlightPos.x, spotlightPos.y, spotlightPos.z, 1.0f };
        beginPlanarShadowPass(lightHomog, 0.5f);
        if (showOpponent) drawFighter(gameRef.opp, gameRef.oppLook(), DRAW_FULL_BODY, gameRef.litMittHand());
        if (showPlayer)   drawFighter(gameRef.player, Game::playerLook(), DRAW_FULL_BODY);
        endPlanarShadowPass(gameRef.lighting);
    }

    // Lutadores e efeitos
    glEnable(GL_CULL_FACE);
    if (showOpponent) drawFighter(gameRef.opp, gameRef.oppLook(), DRAW_FULL_BODY, gameRef.litMittHand());
    glDisable(GL_CULL_FACE);

    if (showPlayer) {
        drawFighter(gameRef.player, Game::playerLook(), DRAW_FIRST_PERSON_ARMS);
    }
    if (gameRef.cones && gameRef.lighting) drawVolumetricLightCones(isGym);

    renderSweatParticles(gameRef.particles);

    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glDisable(GL_FOG);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    if (ps1ModeActive) presentPs1LowResBuffer(viewW, viewH, gameRef.winW, gameRef.winH);
}

} // namespace Scene
