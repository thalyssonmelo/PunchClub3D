// ============================================================================
//  Combat.h - Deteccao de contato de golpes e resolucao de dano/bloqueio/esquiva
// ============================================================================
#pragma once

#include "Collision.h"
#include "Fighter.h"

enum HitKind { HIT_NONE, HIT_BLOCK, HIT_HEAD, HIT_BODY };

struct HitInfo {
    HitKind kind = HIT_NONE;
    Vec3 point;
    float t = -1.0f;
};

struct HitResult {
    HitKind kind = HIT_NONE;
    PunchType type = RETO;
    float damage = 0.0f;
    bool counter = false;
    bool perfectBlock = false;
    bool guardBreak = false;
    bool critical = false;
    bool fury = false;
    Vec3 point;
};

namespace Combat {

// Testa continuamente o deslocamento da luva no quadro contra guarda, cabeca e tronco
HitInfo testPunch(const Fighter& attacker, int handIndex, const Fighter& defender);

// Aplica dano, recuo, consumo de estamina, aparada ou quebra de guarda
HitResult applyHit(Fighter& attacker, int handIndex, Fighter& defender, const HitInfo& hitInfo);

// Aplica penalidade de golpe no vazio e retorna true caso o defensor tenha esquivado
bool applyWhiff(Fighter& attacker, int handIndex, Fighter& defender);

} // namespace Combat
