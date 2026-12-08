// ============================================================================
//  Collision.h - Deteccao continua e discreta de colisoes por esferas
//
//  Os pontos vulneraveis e bloqueios dos lutadores sao representados por
//  esferas. Para impedir "tunelamento" em movimentos rapidos, o deslocamento
//  da luva entre dois quadros e testado continuamente (swept sphere) via
//  soma de Minkowski (raio contra esfera de raio somado).
// ============================================================================
#pragma once

#include "Common.h"

namespace Collision {

// Teste discreto entre duas esferas estacionarias
inline bool sphereSphere(const Vec3& centerA, float radiusA, const Vec3& centerB, float radiusB) {
    const Vec3 delta = centerA - centerB;
    const float combinedRadius = radiusA + radiusB;
    return dot(delta, delta) <= combinedRadius * combinedRadius;
}

// Esfera de raio 'movingRadius' deslocando-se de 'startPos' ate 'endPos'
// contra esfera estacionaria ('targetCenter', 'targetRadius').
// Retorna t em [0, 1] do primeiro impacto, ou -1 se nao houver colisao.
inline float sweptSphere(const Vec3& startPos,
                         const Vec3& endPos,
                         float movingRadius,
                         const Vec3& targetCenter,
                         float targetRadius) {
    const Vec3 displacement = endPos - startPos;
    const Vec3 offsetFromTarget = startPos - targetCenter;
    const float combinedRadius = movingRadius + targetRadius;

    const float initialDistSqMinusRadius = dot(offsetFromTarget, offsetFromTarget) - combinedRadius * combinedRadius;
    if (initialDistSqMinusRadius <= 0.0f) {
        return 0.0f; // ja inicia em contato
    }

    const float quadraticA = dot(displacement, displacement);
    if (quadraticA < 1e-10f) {
        return -1.0f; // sem deslocamento no quadro
    }

    const float quadraticB = 2.0f * dot(offsetFromTarget, displacement);
    const float discriminant = quadraticB * quadraticB - 4.0f * quadraticA * initialDistSqMinusRadius;
    if (discriminant < 0.0f) {
        return -1.0f;
    }

    const float hitParam = (-quadraticB - std::sqrt(discriminant)) / (2.0f * quadraticA);
    return (hitParam >= 0.0f && hitParam <= 1.0f) ? hitParam : -1.0f;
}

// Restringe uma posicao aos limites retangulares no plano XZ
inline void clampToBox(Vec3& position, float minX, float maxX, float minZ, float maxZ) {
    position.x = clampf(position.x, minX, maxX);
    position.z = clampf(position.z, minZ, maxZ);
}

} // namespace Collision
