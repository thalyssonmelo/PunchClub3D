// ============================================================================
//  Combat.cpp - Resolucao modularizada de colisoes e impactos entre lutadores
// ============================================================================
#include "Combat.h"

namespace Combat {

namespace {

constexpr float PARRY_TIME_WINDOW = 0.18f;
constexpr float BLOCK_CHIP_DAMAGE_RATIO = 0.08f;
constexpr float WINDUP_INTERRUPT_DAMAGE = 7.5f;
constexpr float HEAD_STUN_DAMAGE = 11.0f;
constexpr float CRITICAL_HIT_DAMAGE = 11.5f;
constexpr float DODGE_POSTURE_THRESHOLD = 0.35f;

void addFuryIfInactive(Fighter& fighter, float amount) {
    if (fighter.furyTimer <= 0.0f) {
        fighter.fury = std::min(100.0f, fighter.fury + amount);
    }
}

float calculateRawPunchDamage(const Fighter& attacker,
                              const Hand& attackingHand,
                              const Fighter& defender,
                              HitKind hitKind,
                              bool isZeroDamage) {
    if (isZeroDamage) return 0.0f;

    const float base = Fighter::baseDamage(attackingHand.type);
    float damage = base * (0.55f + attacker.forca * 0.065f) * 0.80f;

    if (!attacker.isPlayer && attackingHand.tired) damage *= 0.45f;
    if (attackingHand.counter) damage *= 1.45f;
    if (attackingHand.fury) damage *= 1.35f;
    if (defender.exposedTimer > 0.0f) damage *= 1.20f;
    if (hitKind == HIT_HEAD && attackingHand.type == UPPER && defender.duck > 0.5f) {
        damage *= 1.25f; // abaixou em direcao ao uppercut
    }
    return damage * randf(0.92f, 1.08f);
}

void resolveBlockedHit(Fighter& attacker,
                       Fighter& defender,
                       const Hand& attackingHand,
                       float rawDamage,
                       const Vec3& punchDir,
                       bool isZeroDamage,
                       HitResult& result) {
    defender.blockedHits++;
    defender.takeSnap(punchDir, isZeroDamage ? 0.2f : 0.6f);
    if (isZeroDamage) return;

    if (defender.guardRaisedTime < PARRY_TIME_WINDOW) {
        result.perfectBlock = true;
        attacker.stunTimer = std::max(attacker.stunTimer, 0.48f);
        defender.counterTimer = 0.65f;
        addFuryIfInactive(defender, 4.0f);
        return;
    }

    result.damage = rawDamage * BLOCK_CHIP_DAMAGE_RATIO;
    defender.hp = std::max(1.0f, defender.hp - result.damage);

    const float base = Fighter::baseDamage(attackingHand.type);
    const float staminaDrain = (attackingHand.type == UPPER) ? 10.0f : (3.5f + base * 0.35f);
    defender.drainStamina(staminaDrain);

    if (defender.stamina <= 0.0f) {
        defender.stamina = 0.0f;
        result.guardBreak = true;
        defender.stunTimer = 0.85f;
        defender.guardMode = GUARD_NONE;
    }
}

void interruptDefenderWindup(Fighter& defender) {
    if (defender.furyTimer > 0.0f) return;
    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        if (defender.hands[handIndex].phase == HAND_WINDUP) {
            defender.beginRetract(handIndex);
        }
    }
}

void applyHeadImpact(Fighter& defender,
                     const Hand& attackingHand,
                     float finalDamage,
                     const Vec3& punchDir,
                     HitResult& result) {
    defender.takeSnap(punchDir + Vec3(0.0f, 0.25f, 0.0f), 2.3f + finalDamage * 0.18f);
    if (finalDamage >= HEAD_STUN_DAMAGE || (attackingHand.counter && attackingHand.type != RETO)) {
        defender.stunTimer = std::max(defender.stunTimer, 0.42f);
    }
    result.critical = attackingHand.counter || finalDamage >= CRITICAL_HIT_DAMAGE;
}

void applyBodyImpact(const Fighter& attacker, Fighter& defender, const Vec3& punchDir) {
    defender.takeSnap(punchDir, 1.0f);
    defender.drainStamina(6.5f + attacker.forca * 0.7f);
    defender.liverTimer = 3.0f;
}

} // namespace

HitInfo testPunch(const Fighter& attacker, int handIndex, const Fighter& defender) {
    HitInfo earliestHit;
    const Hand& attackingHand = attacker.hands[handIndex];
    if (attackingHand.phase != HAND_EXTEND || attackingHand.resolved || defender.status != ST_ACTIVE) {
        return earliestHit;
    }

    const Vec3 segmentStart = attackingHand.prevPos;
    const Vec3 segmentEnd = attackingHand.pos;
    float earliestParam = 2.0f;

    auto tryHitTarget = [&](const Vec3& targetCenter, float targetRadius, HitKind candidateKind) {
        const float hitParam = Collision::sweptSphere(segmentStart, segmentEnd, GLOVE_R, targetCenter, targetRadius);
        if (hitParam >= 0.0f && hitParam < earliestParam) {
            earliestParam = hitParam;
            earliestHit.kind = candidateKind;
        }
    };

    // 1) Esferas da guarda (guarda baixa protege apenas golpes no corpo)
    Vec3 guardCenters[4];
    float guardRadii[4];
    int guardCount = defender.guardSpheres(guardCenters, guardRadii);
    if (defender.guardLow > 0.5f && attackingHand.type != CORPO) {
        guardCount = 0;
    }
    for (int i = 0; i < guardCount; ++i) {
        tryHitTarget(guardCenters[i], guardRadii[i], HIT_BLOCK);
    }

    // 2) Cabeca e 3) Tronco
    tryHitTarget(defender.headPos(), HEAD_R, HIT_HEAD);
    tryHitTarget(defender.torsoPos(), TORSO_R, HIT_BODY);

    if (earliestHit.kind != HIT_NONE) {
        earliestHit.t = earliestParam;
        earliestHit.point = lerp(segmentStart, segmentEnd, earliestParam);
    }
    return earliestHit;
}

HitResult applyHit(Fighter& attacker, int handIndex, Fighter& defender, const HitInfo& hitInfo) {
    Hand& attackingHand = attacker.hands[handIndex];

    HitResult result;
    result.kind = hitInfo.kind;
    result.type = attackingHand.type;
    result.point = hitInfo.point;
    result.counter = attackingHand.counter;
    result.fury = attackingHand.fury;

    attackingHand.resolved = true;
    attackingHand.pos = hitInfo.point;
    attacker.beginRetract(handIndex);

    const bool isZeroDamage = attacker.cannotDealDamage(handIndex);
    const float rawDamage = calculateRawPunchDamage(attacker, attackingHand, defender, hitInfo.kind, isZeroDamage);
    const Vec3 punchDir = normalize(attackingHand.end - attackingHand.start);

    if (hitInfo.kind == HIT_BLOCK) {
        resolveBlockedHit(attacker, defender, attackingHand, rawDamage, punchDir, isZeroDamage, result);
        return result;
    }

    if (isZeroDamage) {
        result.damage = 0.0f;
        defender.takeSnap(punchDir, 0.25f);
        return result;
    }

    const float bodyMultiplier = (hitInfo.kind == HIT_BODY && attackingHand.type != CORPO) ? 0.75f : 1.0f;
    const float finalDamage = rawDamage * bodyMultiplier;

    result.damage = finalDamage;
    defender.hp -= finalDamage;
    defender.hitFlash = 0.25f;

    attacker.landed++;
    attacker.damageDealt += finalDamage;
    if (attackingHand.counter) attacker.counters++;

    addFuryIfInactive(attacker, attackingHand.counter ? 4.5f : 2.0f);
    addFuryIfInactive(defender, 0.8f);

    if (finalDamage >= WINDUP_INTERRUPT_DAMAGE) {
        interruptDefenderWindup(defender);
    }

    if (hitInfo.kind == HIT_HEAD) {
        applyHeadImpact(defender, attackingHand, finalDamage, punchDir, result);
    } else {
        applyBodyImpact(attacker, defender, punchDir);
    }
    return result;
}

bool applyWhiff(Fighter& attacker, int handIndex, Fighter& defender) {
    const Hand& missedHand = attacker.hands[handIndex];
    const float whiffCost = Fighter::staminaCost(missedHand.type) * (missedHand.fury ? 0.50f : 1.0f);
    attacker.drainStamina(whiffCost);
    attacker.exposedTimer = 0.48f;

    const bool defenderDodged = std::fabs(defender.lean) > DODGE_POSTURE_THRESHOLD ||
                                defender.duck > DODGE_POSTURE_THRESHOLD;
    if (!defenderDodged) return false;

    defender.counterTimer = 0.72f;
    defender.dodges++;
    addFuryIfInactive(defender, 3.0f);
    return true;
}

} // namespace Combat
