// ============================================================================
//  Common.h - Tipos e utilitarios matematicos compartilhados em todo o projeto
//  Punch Club 3D - Trabalho Final de Computacao Grafica
// ============================================================================
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

constexpr float PI = 3.14159265358979f;
constexpr float DEG2RAD = PI / 180.0f;
constexpr float RAD2DEG = 180.0f / PI;

// ---------------------------------------------------------------------------
// Cor RGB linear (componentes em 0..1)
// ---------------------------------------------------------------------------
struct RgbColor {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
};

// ---------------------------------------------------------------------------
// Vetor 3D
// ---------------------------------------------------------------------------
struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr Vec3() = default;
    constexpr Vec3(float posX, float posY, float posZ) : x(posX), y(posY), z(posZ) {}

    Vec3 operator+(const Vec3& other) const { return Vec3(x + other.x, y + other.y, z + other.z); }
    Vec3 operator-(const Vec3& other) const { return Vec3(x - other.x, y - other.y, z - other.z); }
    Vec3 operator*(float scalar) const { return Vec3(x * scalar, y * scalar, z * scalar); }
    Vec3 operator/(float scalar) const { return Vec3(x / scalar, y / scalar, z / scalar); }
    Vec3 operator-() const { return Vec3(-x, -y, -z); }

    Vec3& operator+=(const Vec3& other) { x += other.x; y += other.y; z += other.z; return *this; }
    Vec3& operator-=(const Vec3& other) { x -= other.x; y -= other.y; z -= other.z; return *this; }
    Vec3& operator*=(float scalar) { x *= scalar; y *= scalar; z *= scalar; return *this; }
};

inline float dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return Vec3(
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    );
}

inline float length(const Vec3& v) {
    return std::sqrt(dot(v, v));
}

inline Vec3 normalize(const Vec3& v) {
    const float len = length(v);
    return len > 1e-6f ? (v / len) : Vec3(0.0f, 0.0f, 0.0f);
}

// ---------------------------------------------------------------------------
// Interpolacao, limites e numeros aleatorios
// ---------------------------------------------------------------------------
inline float clampf(float value, float minVal, float maxVal) {
    return value < minVal ? minVal : (value > maxVal ? maxVal : value);
}

inline float lerpf(float start, float end, float factor) {
    return start + (end - start) * factor;
}

inline Vec3 lerp(const Vec3& start, const Vec3& end, float factor) {
    return start + (end - start) * factor;
}

inline RgbColor lerpColor(const RgbColor& a, const RgbColor& b, float factor) {
    return { lerpf(a.r, b.r, factor), lerpf(a.g, b.g, factor), lerpf(a.b, b.b, factor) };
}

inline float signf(float value) {
    return value < 0.0f ? -1.0f : 1.0f;
}

inline float randf(float minVal, float maxVal) {
    return minVal + (maxVal - minVal) * (std::rand() / static_cast<float>(RAND_MAX));
}

inline int randi(int minVal, int maxVal) {
    return minVal + std::rand() % (maxVal - minVal + 1);
}

inline bool chance(float probability) {
    return randf(0.0f, 1.0f) < probability;
}

// Aproximacao exponencial independente da taxa de quadros
inline float approach(float current, float target, float rate, float dt) {
    return current + (target - current) * (1.0f - std::exp(-rate * dt));
}

inline Vec3 approach(const Vec3& current, const Vec3& target, float rate, float dt) {
    return current + (target - current) * (1.0f - std::exp(-rate * dt));
}

// Curvas de suavizacao (easing)
inline float easeOutCubic(float t) {
    t = clampf(t, 0.0f, 1.0f);
    const float inv = 1.0f - t;
    return 1.0f - inv * inv * inv;
}

inline float easeInOut(float t) {
    t = clampf(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float easeOutBack(float t) {
    t = clampf(t, 0.0f, 1.0f);
    constexpr float overshoot = 1.70158f;
    constexpr float cubicCoeff = overshoot + 1.0f;
    const float shifted = t - 1.0f;
    return 1.0f + cubicCoeff * (shifted * shifted * shifted) + overshoot * (shifted * shifted);
}

// Curva de Bezier quadratica (usada nas trajetorias de ida e volta dos golpes)
inline Vec3 bezier2(const Vec3& start, const Vec3& control, const Vec3& end, float t) {
    const float inv = 1.0f - t;
    return start * (inv * inv) + control * (2.0f * inv * t) + end * (t * t);
}
