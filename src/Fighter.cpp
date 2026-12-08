// ============================================================================
//  Fighter.cpp - Cinematica, postura, estamina e maquina de estados dos golpes
// ============================================================================
#include "Fighter.h"

int Fighter::nextPunchId = 1;

namespace {
constexpr float BASE_HP = 140.0f;
constexpr float HP_PER_ENDURANCE = 11.2f;
constexpr float BASE_STAMINA = 75.0f;
constexpr float STAMINA_PER_ENDURANCE = 7.5f;

constexpr float EXHAUSTION_EPSILON = 0.01f;
constexpr float EXHAUSTION_RECOVERY_RATIO = 0.12f;
constexpr float STAMINA_ACTION_DELAY = 0.15f;
constexpr float MAX_ARM_REACH = 1.15f;
} // namespace

const char* punchName(PunchType type) {
    switch (type) {
        case RETO:   return "Direto";
        case GANCHO: return "Gancho";
        case UPPER:  return "Uppercut";
        case CORPO:  return "Corpo";
        default:     return "?";
    }
}

RgbColor punchTelegraphColor(PunchType type) {
    switch (type) {
        case RETO:   return { 1.00f, 1.00f, 1.00f }; // Branco: Direto
        case GANCHO: return { 1.00f, 0.82f, 0.05f }; // Amarelo: Gancho
        case UPPER:  return { 1.00f, 0.12f, 0.08f }; // Vermelho: Uppercut
        case CORPO:  return { 0.10f, 0.80f, 1.00f }; // Azul: Golpe no corpo
        default:     return { 1.00f, 1.00f, 1.00f };
    }
}

float Hand::extension() const {
    switch (phase) {
        case HAND_EXTEND:  return easeOutCubic(t);
        case HAND_RETRACT: return 1.0f - easeInOut(t);
        default:           return 0.0f;
    }
}

// ---------------------------------------------------------------------------
// Inicializacao e reset
// ---------------------------------------------------------------------------
void Fighter::setupStats(float strength, float agility, float endurance) {
    forca = strength;
    agilidade = agility;
    resistencia = endurance;
    maxHp = BASE_HP + resistencia * HP_PER_ENDURANCE;
    maxStamina = BASE_STAMINA + resistencia * STAMINA_PER_ENDURANCE;
}

void Fighter::resetForFight() {
    hp = maxHp;
    stamina = maxStamina;
    exhausted = false;
    staminaDelay = 0.0f;
    fury = 0.0f;
    furyTimer = 0.0f;
    knockdowns = 0;
    status = ST_ACTIVE;
    downAnim = 0.0f;
    thrown = landed = blockedHits = dodges = counters = 0;
    damageDealt = 0.0f;
    resetForRound();
}

void Fighter::resetForRound() {
    lean = leanTarget = 0.0f;
    duck = duckTarget = 0.0f;
    guardMode = GUARD_NONE;
    guardAmt = 0.0f;
    guardLow = 0.0f;
    stunTimer = counterTimer = exposedTimer = liverTimer = hitFlash = staminaDelay = 0.0f;
    exhausted = false;
    snap = Vec3();
    snapVel = Vec3();

    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        hands[handIndex].phase = HAND_IDLE;
        hands[handIndex].pos = restGlovePos(handIndex);
        hands[handIndex].prevPos = hands[handIndex].pos;
    }
    events.clear();
}

// ---------------------------------------------------------------------------
// Referencial local e cinematica corporal
// ---------------------------------------------------------------------------
Vec3 Fighter::local(float localX, float localY, float localZ) const {
    return base + right() * localX + Vec3(0.0f, localY, 0.0f) + fwd() * localZ;
}

float Fighter::lungeAmount() const {
    float maxLunge = 0.0f;
    for (const Hand& hand : hands) {
        const float typeFactor = (hand.type == RETO) ? 1.15f : (hand.type == CORPO ? 0.95f : 0.75f);
        maxLunge = std::max(maxLunge, hand.extension() * typeFactor);
    }
    return maxLunge;
}

float Fighter::punchDip() const {
    float maxDip = 0.0f;
    for (const Hand& hand : hands) {
        if (hand.phase == HAND_IDLE) continue;

        const float phaseWeight = (hand.phase == HAND_WINDUP) ? easeInOut(hand.t)
                                : (hand.phase == HAND_EXTEND) ? 1.0f
                                : (1.0f - easeInOut(hand.t));
        switch (hand.type) {
            case GANCHO:
                maxDip = std::max(maxDip, 0.025f * phaseWeight);
                break;
            case UPPER:
                if (hand.phase == HAND_WINDUP) {
                    maxDip = std::max(maxDip, 0.09f * easeInOut(hand.t));
                } else if (hand.phase == HAND_EXTEND) {
                    maxDip = std::max(maxDip, 0.09f * (1.0f - easeOutCubic(hand.t)));
                }
                break;
            case CORPO:
                maxDip = std::max(maxDip, 0.10f * phaseWeight);
                break;
            default:
                break;
        }
    }
    return maxDip;
}

float Fighter::torsoTwist() const {
    float totalTwist = 0.0f;
    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        const Hand& hand = hands[handIndex];
        if (hand.phase == HAND_IDLE) continue;

        const float side = handSign(handIndex);
        float windupCoil = 0.0f;
        float extendDrive = 0.0f;
        switch (hand.type) {
            case RETO:   windupCoil = 0.08f; extendDrive = 0.16f; break;
            case GANCHO: windupCoil = 0.22f; extendDrive = 0.30f; break;
            case UPPER:  windupCoil = 0.13f; extendDrive = 0.20f; break;
            case CORPO:  windupCoil = 0.16f; extendDrive = 0.22f; break;
            default: break;
        }

        if (hand.phase == HAND_WINDUP) {
            totalTwist += -side * windupCoil * easeInOut(hand.t);
        } else {
            totalTwist += side * extendDrive * hand.extension();
        }
    }
    return clampf(totalTwist, -0.35f, 0.35f);
}

Vec3 Fighter::headPos() const {
    const float lunge = lungeAmount();
    const float dip = punchDip() * 0.45f;
    Vec3 position = local(lean * 0.36f, 1.62f - duck * 0.38f - dip, duck * 0.06f + lunge * 0.10f);
    if (downAnim > 0.001f) {
        position = lerp(position, local(0.0f, 0.22f, -1.35f), easeInOut(downAnim));
    }
    return position + snap;
}

Vec3 Fighter::torsoPos() const {
    const float lunge = lungeAmount();
    const float dip = punchDip() * 0.35f;
    Vec3 position = local(lean * 0.14f, 1.18f - duck * 0.14f - dip, lunge * 0.06f);
    if (downAnim > 0.001f) {
        position = lerp(position, local(0.0f, 0.22f, -0.80f), easeInOut(downAnim));
    }
    return position + snap * 0.3f;
}

Vec3 Fighter::shoulderPos(int handIndex) const {
    const float side = handSign(handIndex);
    const float lunge = lungeAmount();
    const float dip = punchDip() * 0.55f;
    const float twist = torsoTwist();

    const float zTwist = side * twist * 0.42f;
    const float xTwist = -std::fabs(twist) * side * 0.04f;

    float shoulderDrop = 0.0f;
    const Hand& hand = hands[handIndex];
    if (hand.phase != HAND_IDLE && (hand.type == UPPER || hand.type == CORPO)) {
        const float dropWeight = (hand.phase == HAND_WINDUP) ? easeInOut(hand.t) : hand.extension() * 0.5f;
        shoulderDrop = 0.045f * dropWeight;
    }

    Vec3 position = local(
        side * 0.22f * bulk + lean * 0.22f + xTwist,
        1.42f - duck * 0.33f - dip - shoulderDrop,
        lunge * 0.16f + zTwist
    );
    if (downAnim > 0.001f) {
        position = lerp(position, local(side * 0.25f, 0.25f, -0.95f), easeInOut(downAnim));
    }
    return position;
}

Vec3 Fighter::restGlovePos(int handIndex) const {
    if (useMitts) return mittTarget[handIndex];

    const float side = handSign(handIndex);
    const Vec3 head = headPos() - snap * 0.5f;
    const Vec3 torso = torsoPos();
    const Vec3 rightAxis = right();
    const Vec3 upAxis(0.0f, 1.0f, 0.0f);
    const Vec3 forwardAxis = fwd();

    const float idleBob = isPlayer ? 0.0f : std::sin(animTime * 3.2f + side) * 0.012f;
    Vec3 idlePos = head + rightAxis * (side * 0.20f) + upAxis * (-0.25f + idleBob) + forwardAxis * 0.30f;
    const Vec3 highGuardPos = head + rightAxis * (side * 0.105f) + upAxis * (-0.06f) + forwardAxis * 0.27f;
    const Vec3 lowGuardPos  = torso + rightAxis * (side * 0.14f) + upAxis * 0.02f + forwardAxis * 0.28f;

    const Hand& oppositeHand = hands[1 - handIndex];
    if (oppositeHand.attacking() && guardAmt < 0.2f) {
        const float chinCover = (oppositeHand.phase == HAND_WINDUP) ? easeInOut(oppositeHand.t) * 0.55f : 0.55f;
        idlePos = lerp(idlePos, highGuardPos, chinCover);
    }

    const Vec3 guardPos = lerp(highGuardPos, lowGuardPos, guardLow);
    Vec3 finalPos = lerp(idlePos, guardPos, guardAmt);
    if (downAnim > 0.001f) {
        finalPos = lerp(finalPos, local(side * 0.5f, 0.15f, -0.7f), easeInOut(downAnim));
    }
    return finalPos;
}

int Fighter::guardSpheres(Vec3* sphereCenters, float* sphereRadii) const {
    if (guardAmt < 0.6f || status != ST_ACTIVE) return 0;

    int count = 0;
    const Vec3 rightAxis = right();
    const Vec3 upAxis(0.0f, 1.0f, 0.0f);
    const Vec3 forwardAxis = fwd();

    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        if (hands[handIndex].phase != HAND_IDLE) continue;

        const float side = handSign(handIndex);
        const Vec3 gloveCenter = hands[handIndex].pos;

        sphereCenters[count] = gloveCenter;
        sphereRadii[count] = 0.12f;
        ++count;

        const Vec3 forearmCenter = gloveCenter
            + upAxis * (-0.12f * (1.0f - guardLow) + 0.03f * guardLow)
            + rightAxis * (side * (0.04f + 0.05f * guardLow))
            + forwardAxis * (-0.08f);
        sphereCenters[count] = forearmCenter;
        sphereRadii[count] = 0.085f;
        ++count;
    }
    return count;
}

// ---------------------------------------------------------------------------
// Regras de dano, estamina e inicio/recolhimento de golpes
// ---------------------------------------------------------------------------
float Fighter::baseDamage(PunchType type) {
    static constexpr float DAMAGE_BY_PUNCH[NUM_PUNCH] = { 6.5f, 9.5f, 12.0f, 6.0f };
    return DAMAGE_BY_PUNCH[type];
}

float Fighter::staminaCost(PunchType type) {
    static constexpr float COST_BY_PUNCH[NUM_PUNCH] = { 2.80f, 4.55f, 6.30f, 3.85f };
    return COST_BY_PUNCH[type];
}

void Fighter::drainStamina(float amount, bool latchExhausted) {
    stamina = std::max(0.0f, stamina - amount);
    if (stamina <= EXHAUSTION_EPSILON && latchExhausted) {
        stamina = 0.0f;
        exhausted = true;
    }
    staminaDelay = std::max(staminaDelay, STAMINA_ACTION_DELAY);
}

bool Fighter::startPunch(int handIndex, PunchType type, float windupOverride, bool isFeint) {
    if (!canAct() || isStaminaDepleted()) return false;

    Hand& hand = hands[handIndex];
    const Hand& oppositeHand = hands[1 - handIndex];
    if (hand.busy() || oppositeHand.attacking()) return false;

    static constexpr float WINDUP_DURATION[NUM_PUNCH]  = { 0.15f, 0.23f, 0.26f, 0.19f };
    static constexpr float EXTEND_DURATION[NUM_PUNCH]  = { 0.21f, 0.29f, 0.30f, 0.25f };
    static constexpr float RETRACT_DURATION[NUM_PUNCH] = { 0.25f, 0.33f, 0.36f, 0.29f };

    float tempoScale = speedFactor();
    if (furyTimer > 0.0f) tempoScale *= 0.82f;

    hand.type = type;
    hand.feint = isFeint;
    hand.dWindup = (windupOverride > 0.0f) ? windupOverride : (WINDUP_DURATION[type] * tempoScale);
    hand.dExtend = EXTEND_DURATION[type] * tempoScale;
    hand.dRetract = RETRACT_DURATION[type] * tempoScale;
    hand.counter = counterTimer > 0.0f;
    hand.fury = furyTimer > 0.0f;
    hand.resolved = false;
    hand.id = nextPunchId++;

    const float cost = isFeint ? 1.05f : staminaCost(type) * (hand.fury ? 0.50f : 1.0f);
    hand.tired = stamina < cost;
    if (hand.tired) hand.dWindup *= 1.35f;
    drainStamina(cost, hand.tired);

    hand.windFrom = hand.pos;
    hand.aimSet = false;
    hand.phase = HAND_WINDUP;
    hand.t = 0.0f;
    guardMode = GUARD_NONE;
    if (!isFeint) ++thrown;
    return true;
}

Vec3 Fighter::computeWindupOffset(int handIndex, PunchType type) const {
    const float side = handSign(handIndex);
    const Vec3 rightAxis = right();
    const Vec3 upAxis(0.0f, 1.0f, 0.0f);
    const Vec3 forwardAxis = fwd();

    switch (type) {
        case RETO:   return forwardAxis * -0.10f + rightAxis * (-side * 0.025f) + upAxis * 0.02f;
        case GANCHO: return rightAxis * (side * 0.22f) + forwardAxis * -0.10f + upAxis * -0.01f;
        case UPPER:  return upAxis * -0.25f + forwardAxis * -0.06f + rightAxis * (side * 0.06f);
        case CORPO:  return upAxis * -0.19f + rightAxis * (side * 0.13f) + forwardAxis * -0.07f;
        default:     return Vec3();
    }
}

Vec3 Fighter::computeExtendControlPoint(int handIndex, PunchType type, const Vec3& midpoint) const {
    const float side = handSign(handIndex);
    const Vec3 rightAxis = right();
    const Vec3 upAxis(0.0f, 1.0f, 0.0f);
    const Vec3 forwardAxis = fwd();

    switch (type) {
        case RETO:   return midpoint + upAxis * 0.025f + rightAxis * (-side * 0.015f);
        case GANCHO: return midpoint + rightAxis * (side * 0.72f) + upAxis * 0.02f + forwardAxis * -0.05f;
        case UPPER:  return midpoint + upAxis * -0.46f + forwardAxis * -0.12f + rightAxis * (side * 0.04f);
        case CORPO:  return midpoint + upAxis * -0.14f + rightAxis * (side * 0.15f);
        default:     return midpoint;
    }
}

Vec3 Fighter::computeRetractControlPoint(int handIndex, PunchType type, const Vec3& midpoint) const {
    const float side = handSign(handIndex);
    const Vec3 rightAxis = right();
    const Vec3 upAxis(0.0f, 1.0f, 0.0f);
    const Vec3 forwardAxis = fwd();

    switch (type) {
        case RETO:   return midpoint + upAxis * -0.03f;
        case GANCHO: return midpoint + rightAxis * (-side * 0.06f) + upAxis * -0.06f;
        case UPPER:  return midpoint + forwardAxis * -0.06f + upAxis * -0.06f;
        case CORPO:  return midpoint + upAxis * -0.09f + rightAxis * (side * 0.06f);
        default:     return midpoint;
    }
}

void Fighter::beginRetract(int handIndex) {
    Hand& hand = hands[handIndex];
    const Vec3 restPos = restGlovePos(handIndex);
    hand.phase = HAND_RETRACT;
    hand.t = 0.0f;
    hand.retractFrom = hand.pos;
    hand.retractCtrl = computeRetractControlPoint(handIndex, hand.type, (hand.retractFrom + restPos) * 0.5f);

    if (stamina <= EXHAUSTION_EPSILON) {
        stamina = 0.0f;
        exhausted = true;
    }
}

void Fighter::setGuard(GuardMode mode) {
    if (mode != GUARD_NONE && guardMode == GUARD_NONE) {
        guardRaisedTime = 0.0f;
    }
    guardMode = mode;
}

void Fighter::takeSnap(const Vec3& impactDirection, float impactPower) {
    snapVel += impactDirection * impactPower;
}

// ---------------------------------------------------------------------------
// Atualizacao por quadro (subdividida por responsabilidade)
// ---------------------------------------------------------------------------
void Fighter::advanceTimers(float dt) {
    animTime += dt;
    stunTimer = std::max(0.0f, stunTimer - dt);
    counterTimer = std::max(0.0f, counterTimer - dt);
    exposedTimer = std::max(0.0f, exposedTimer - dt);
    liverTimer = std::max(0.0f, liverTimer - dt);
    hitFlash = std::max(0.0f, hitFlash - dt);
    furyTimer = std::max(0.0f, furyTimer - dt);
    staminaDelay = std::max(0.0f, staminaDelay - dt);
    guardRaisedTime += dt;

    if (stamina <= EXHAUSTION_EPSILON && !hands[0].attacking() && !hands[1].attacking()) {
        stamina = 0.0f;
        exhausted = true;
    }
}

void Fighter::updatePostureAndGuard(float dt) {
    if (status != ST_ACTIVE) {
        guardMode = GUARD_NONE;
        leanTarget = 0.0f;
        duckTarget = 0.0f;
    }

    const float fallRate = (status != ST_ACTIVE) ? 5.0f : 3.0f;
    downAnim = approach(downAnim, (status != ST_ACTIVE) ? 1.0f : 0.0f, fallRate, dt);

    if (stunTimer > 0.0f) {
        leanTarget = isPlayer ? 0.0f : std::sin(animTime * 7.0f) * 0.25f;
        duckTarget = isPlayer ? 0.0f : 0.1f;
        guardMode = GUARD_NONE;
    }

    const float postureRate = 12.0f + agilidade * 1.2f;
    lean = approach(lean, leanTarget, postureRate, dt);
    duck = approach(duck, duckTarget, postureRate, dt);
    guardAmt = approach(guardAmt, guardMode != GUARD_NONE ? 1.0f : 0.0f, 16.0f + agilidade, dt);
    guardLow = approach(guardLow, guardMode == GUARD_LOW ? 1.0f : 0.0f, 15.0f, dt);
}

void Fighter::updateHeadSnapSpring(float dt) {
    constexpr float SPRING_STIFFNESS = 140.0f;
    constexpr float SPRING_DAMPING = 14.0f;
    snapVel += (snap * -SPRING_STIFFNESS - snapVel * SPRING_DAMPING) * dt;
    snap += snapVel * dt;
}

void Fighter::regenerateStamina(float dt) {
    const bool anyHandAttacking = hands[0].attacking() || hands[1].attacking();
    if (anyHandAttacking || staminaDelay > 0.0f || status != ST_ACTIVE) return;

    float regenRate = 7.0f + resistencia * 1.15f;
    if (guardMode != GUARD_NONE) regenRate *= 0.60f;
    if (liverTimer > 0.0f) regenRate *= 0.35f;

    stamina = std::min(maxStamina, stamina + regenRate * dt);
    if (exhausted && stamina >= maxStamina * EXHAUSTION_RECOVERY_RATIO) {
        exhausted = false;
    }
}

void Fighter::launchPunchExtension(int handIndex, const Vec3& targetHeadPos, const Vec3& targetBodyPos) {
    Hand& hand = hands[handIndex];
    const Vec3 initialAim = (hand.type == CORPO) ? hand.aimBody : hand.aimHead;
    const Vec3 currentAim = (hand.type == CORPO) ? targetBodyPos : targetHeadPos;
    Vec3 finalTarget = lerp(initialAim, currentAim, tracking);

    if (hand.type == UPPER) {
        finalTarget.y = std::min(finalTarget.y, currentAim.y);
    }

    hand.start = hand.pos;
    const Vec3 attackDir = normalize(finalTarget - hand.start);
    hand.end = finalTarget + attackDir * 0.12f;

    const Vec3 shoulder = shoulderPos(handIndex);
    if (length(hand.end - shoulder) > MAX_ARM_REACH) {
        hand.end = shoulder + normalize(hand.end - shoulder) * MAX_ARM_REACH;
    }

    hand.ctrl = computeExtendControlPoint(handIndex, hand.type, (hand.start + hand.end) * 0.5f);
    hand.phase = HAND_EXTEND;
    hand.extendDone = false;
    hand.t = 0.0f;
    hand.prevPos = hand.pos;
    events.push_back({ FighterEvent::LAUNCH, handIndex });
}

void Fighter::advanceHandWindup(int handIndex,
                                float dt,
                                const Vec3& restPos,
                                const Vec3& targetHeadPos,
                                const Vec3& targetBodyPos) {
    Hand& hand = hands[handIndex];
    if (!hand.aimSet) {
        hand.aimHead = targetHeadPos;
        hand.aimBody = targetBodyPos;
        hand.aimSet = true;
    }

    hand.t += dt / hand.dWindup;
    hand.pos = lerp(hand.windFrom, restPos + computeWindupOffset(handIndex, hand.type), easeInOut(hand.t));
    if (hand.t < 1.0f) return;

    if (hand.feint) {
        beginRetract(handIndex);
        events.push_back({ FighterEvent::FEINT_DONE, handIndex });
        return;
    }
    launchPunchExtension(handIndex, targetHeadPos, targetBodyPos);
}

void Fighter::updateHandState(int handIndex, float dt, const Vec3& targetHeadPos, const Vec3& targetBodyPos) {
    Hand& hand = hands[handIndex];
    const Vec3 restPos = restGlovePos(handIndex);
    hand.prevPos = hand.pos;

    switch (hand.phase) {
        case HAND_IDLE:
            hand.pos = (isPlayer && length(hand.pos - restPos) < 1e-4f)
                     ? restPos
                     : approach(hand.pos, restPos, 20.0f, dt);
            break;

        case HAND_WINDUP:
            advanceHandWindup(handIndex, dt, restPos, targetHeadPos, targetBodyPos);
            break;

        case HAND_EXTEND: {
            hand.t += dt / hand.dExtend;
            const float progress = std::min(hand.t, 1.0f);
            const float curveParam = (hand.type == RETO) ? easeOutCubic(progress) : easeInOut(std::pow(progress, 0.72f));
            hand.pos = bezier2(hand.start, hand.ctrl, hand.end, curveParam);
            if (hand.t >= 1.0f) {
                hand.t = 1.0f;
                hand.extendDone = true;
            }
            break;
        }

        case HAND_RETRACT:
            hand.t += dt / hand.dRetract;
            hand.pos = bezier2(hand.retractFrom, hand.retractCtrl, restPos, easeInOut(std::min(hand.t, 1.0f)));
            if (hand.t >= 1.0f) {
                hand.phase = HAND_IDLE;
                hand.t = 0.0f;
                hand.pos = restPos;
            }
            break;
    }
}

void Fighter::update(float dt, const Vec3& targetHeadPos, const Vec3& targetBodyPos) {
    advanceTimers(dt);
    updatePostureAndGuard(dt);
    updateHeadSnapSpring(dt);
    regenerateStamina(dt);

    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        updateHandState(handIndex, dt, targetHeadPos, targetBodyPos);
    }
}

void Fighter::finishExtends() {
    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        Hand& hand = hands[handIndex];
        if (hand.phase == HAND_EXTEND && hand.extendDone) {
            if (!hand.resolved) {
                events.push_back({ FighterEvent::WHIFF, handIndex });
            }
            beginRetract(handIndex);
        }
    }
}
