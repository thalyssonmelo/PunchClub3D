// ============================================================================
//  Combat.cpp
// ============================================================================
#include "Combat.h"

namespace Combat {

HitInfo testPunch(const Fighter& att, int h, const Fighter& def) {
    HitInfo best;
    const Hand& hd = att.hands[h];
    if (hd.phase != HAND_EXTEND || hd.resolved || def.status != ST_ACTIVE) return best;

    Vec3 p0 = hd.prevPos, p1 = hd.pos;
    float bestT = 2.0f;

    // 1) Guarda (luvas e antebracos do defensor)
    Vec3 gc[4]; float gr[4];
    int n = def.guardSpheres(gc, gr);
    // Guarda baixa protege apenas o corpo: a cabeca fica exposta
    if (def.guardLow > 0.5f && hd.type != CORPO) n = 0;
    for (int i = 0; i < n; ++i) {
        float t = Collision::sweptSphere(p0, p1, GLOVE_R, gc[i], gr[i]);
        if (t >= 0 && t < bestT) { bestT = t; best.kind = HIT_BLOCK; }
    }
    // 2) Cabeca
    float t = Collision::sweptSphere(p0, p1, GLOVE_R, def.headPos(), HEAD_R);
    if (t >= 0 && t < bestT) { bestT = t; best.kind = HIT_HEAD; }
    // 3) Tronco
    t = Collision::sweptSphere(p0, p1, GLOVE_R, def.torsoPos(), TORSO_R);
    if (t >= 0 && t < bestT) { bestT = t; best.kind = HIT_BODY; }

    if (best.kind != HIT_NONE) {
        best.t = bestT;
        best.point = lerp(p0, p1, bestT);
    }
    return best;
}

HitResult applyHit(Fighter& att, int h, Fighter& def, const HitInfo& hi) {
    HitResult r;
    Hand& hd = att.hands[h];
    r.kind = hi.kind;
    r.type = hd.type;
    r.point = hi.point;
    r.counter = hd.counter;
    r.fury = hd.fury;
    hd.resolved = true;
    hd.pos = hi.point;
    att.beginRetract(h);

    float base = Fighter::baseDamage(hd.type);
    bool zeroDmg = att.cannotDealDamage(h);
    float dmg = zeroDmg ? 0.0f : base * (0.55f + att.forca * 0.065f) * 0.80f;
    if (!att.isPlayer && hd.tired) dmg *= 0.45f;
    if (hd.counter) dmg *= 1.45f;
    if (hd.fury) dmg *= 1.35f;
    if (def.exposedTimer > 0) dmg *= 1.20f;
    if (hi.kind == HIT_HEAD && hd.type == UPPER && def.duck > 0.5f) dmg *= 1.25f; // abaixou em cima do upper
    dmg *= randf(0.92f, 1.08f);
    Vec3 dir = normalize(hd.end - hd.start);

    if (hi.kind == HIT_BLOCK) {
        def.blockedHits++;
        if (def.guardRaisedTime < 0.18f && !zeroDmg) {
            // BLOQUEIO PERFEITO (aparar): guarda levantada no ultimo instante
            r.perfectBlock = true;
            att.stunTimer = std::max(att.stunTimer, 0.48f);
            def.counterTimer = 0.65f;
            if (def.furyTimer <= 0) def.fury = std::min(100.0f, def.fury + 4.0f);
        } else if (!zeroDmg) {
            r.damage = dmg * 0.08f;
            def.hp = std::max(1.0f, def.hp - r.damage);
            def.drainStamina((hd.type == UPPER) ? 10.0f : 3.5f + base * 0.35f);
            if (def.stamina <= 0) {          // guarda quebrada por cansaco
                def.stamina = 0;
                r.guardBreak = true;
                def.stunTimer = 0.85f;
                def.guardMode = GUARD_NONE;
            }
        }
        def.takeSnap(dir, zeroDmg ? 0.2f : 0.6f);
        return r;
    }

    if (zeroDmg) {
        r.damage = 0.0f;
        def.takeSnap(dir, 0.25f);
        return r;
    }

    if (hi.kind == HIT_BODY) dmg *= (hd.type == CORPO ? 1.0f : 0.75f);
    r.damage = dmg;
    def.hp -= dmg;
    def.hitFlash = 0.25f;
    att.landed++;
    att.damageDealt += dmg;
    if (att.furyTimer <= 0) att.fury = std::min(100.0f, att.fury + (hd.counter ? 4.5f : 2.0f));
    if (def.furyTimer <= 0) def.fury = std::min(100.0f, def.fury + 0.8f);
    if (hd.counter) att.counters++;

    // Golpe forte interrompe o preparo do defensor (levou antes de soltar o dele)
    if (dmg >= 7.5f && def.furyTimer <= 0)
        for (int k = 0; k < 2; ++k)
            if (def.hands[k].phase == HAND_WINDUP) def.beginRetract(k);

    if (hi.kind == HIT_HEAD) {
        def.takeSnap(dir + Vec3(0, 0.25f, 0), 2.3f + dmg * 0.18f);
        if (dmg >= 11.0f || (hd.counter && hd.type != RETO)) def.stunTimer = std::max(def.stunTimer, 0.42f);
        r.critical = hd.counter || dmg >= 11.5f;
    } else {
        def.takeSnap(dir, 1.0f);
        def.drainStamina(6.5f + att.forca * 0.7f);
        def.liverTimer = 3.0f;
    }
    return r;
}

bool applyWhiff(Fighter& att, int h, Fighter& def) {
    const Hand& hd = att.hands[h];
    float whiffCost = Fighter::staminaCost(hd.type) * (hd.fury ? 0.50f : 1.0f);
    att.drainStamina(whiffCost);
    att.exposedTimer = 0.48f;
    if (std::fabs(def.lean) > 0.35f || def.duck > 0.35f) {
        def.counterTimer = 0.72f;
        def.dodges++;
        if (def.furyTimer <= 0) def.fury = std::min(100.0f, def.fury + 3.0f);
        return true;
    }
    return false;
}

} // namespace Combat
