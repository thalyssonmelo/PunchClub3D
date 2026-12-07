// ============================================================================
//  Fighter.cpp - Logica de movimento, postura e golpes de um lutador
// ============================================================================
#include "Fighter.h"

int Fighter::nextPunchId = 1;

const char* punchName(PunchType t) {
    switch (t) {
        case RETO:   return "Direto";
        case GANCHO: return "Gancho";
        case UPPER:  return "Uppercut";
        case CORPO:  return "Corpo";
        default:     return "?";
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
void Fighter::setupStats(float f, float a, float r) {
    forca = f; agilidade = a; resistencia = r;
    maxHp = 175.0f + resistencia * 14.0f;
    maxStamina = 75.0f + resistencia * 7.5f;
}

void Fighter::resetForFight() {
    hp = maxHp; stamina = maxStamina; exhausted = false; staminaDelay = 0;
    fury = 0; furyTimer = 0;
    knockdowns = 0; status = ST_ACTIVE; downAnim = 0;
    thrown = landed = blockedHits = dodges = counters = 0;
    damageDealt = 0;
    resetForRound();
}

void Fighter::resetForRound() {
    lean = leanTarget = duck = duckTarget = 0;
    guardMode = GUARD_NONE; guardAmt = 0; guardLow = 0;
    stunTimer = counterTimer = exposedTimer = liverTimer = hitFlash = staminaDelay = 0;
    exhausted = false;
    snap = snapVel = Vec3();
    for (int h = 0; h < 2; ++h) {
        hands[h].phase = HAND_IDLE;
        hands[h].pos = hands[h].prevPos = restGlovePos(h);
    }
    events.clear();
}

// ---------------------------------------------------------------------------
// Converte coordenadas locais (direita, cima, frente) para o mundo
Vec3 Fighter::local(float lx, float ly, float lz) const {
    return base + right() * lx + Vec3(0, ly, 0) + fwd() * lz;
}

float Fighter::lungeAmount() const {
    float m = 0;
    for (int h = 0; h < 2; ++h) {
        float k = (hands[h].type == RETO) ? 1.15f : (hands[h].type == CORPO ? 0.95f : 0.75f);
        m = std::max(m, hands[h].extension() * k);
    }
    return m;
}

// Mudanca de nivel vertical (joelhos/tronco) especifica de cada golpe
float Fighter::punchDip() const {
    float dip = 0;
    for (int h = 0; h < 2; ++h) {
        const Hand& hd = hands[h];
        if (hd.phase == HAND_IDLE) continue;
        float w = (hd.phase == HAND_WINDUP) ? easeInOut(hd.t)
                : (hd.phase == HAND_EXTEND) ? 1.0f
                : (1.0f - easeInOut(hd.t));
        switch (hd.type) {
            case RETO:   break;
            case GANCHO: dip = std::max(dip, 0.025f * w); break;
            case UPPER:
                // Afunda no preparo para carregar as pernas e sobe impulsionando o uppercut
                if (hd.phase == HAND_WINDUP) dip = std::max(dip, 0.09f * easeInOut(hd.t));
                else if (hd.phase == HAND_EXTEND) dip = std::max(dip, 0.09f * (1.0f - easeOutCubic(hd.t)));
                break;
            case CORPO:
                // Abaixa o centro de gravidade para encaixar o golpe na linha da cintura/costelas
                dip = std::max(dip, 0.10f * w);
                break;
            default: break;
        }
    }
    return dip;
}

// Rotacao do tronco em torno do eixo vertical (negativo = gira p/ direita, positivo = p/ esquerda)
float Fighter::torsoTwist() const {
    float tw = 0;
    for (int h = 0; h < 2; ++h) {
        const Hand& hd = hands[h];
        if (hd.phase == HAND_IDLE) continue;
        float side = (h == 0) ? -1.0f : 1.0f;
        float coil = 0, drive = 0;
        switch (hd.type) {
            case RETO:   coil = 0.08f; drive = 0.16f; break;
            case GANCHO: coil = 0.22f; drive = 0.30f; break;
            case UPPER:  coil = 0.13f; drive = 0.20f; break;
            case CORPO:  coil = 0.16f; drive = 0.22f; break;
            default: break;
        }
        if (hd.phase == HAND_WINDUP) tw += -side * coil * easeInOut(hd.t);
        else tw += side * drive * hd.extension();
    }
    return clampf(tw, -0.35f, 0.35f);
}

Vec3 Fighter::headPos() const {
    float lunge = lungeAmount();
    float dip = punchDip() * 0.45f;
    Vec3 p = local(lean * 0.36f, 1.62f - duck * 0.38f - dip, duck * 0.06f + lunge * 0.10f);
    // Caido: a cabeca vai para o chao, atras do corpo
    if (downAnim > 0.001f) p = lerp(p, local(0, 0.22f, -1.35f), easeInOut(downAnim));
    return p + snap;
}

Vec3 Fighter::torsoPos() const {
    float lunge = lungeAmount();
    float dip = punchDip() * 0.35f;
    Vec3 p = local(lean * 0.14f, 1.18f - duck * 0.14f - dip, lunge * 0.06f);
    if (downAnim > 0.001f) p = lerp(p, local(0, 0.22f, -0.8f), easeInOut(downAnim));
    return p + snap * 0.3f;
}

Vec3 Fighter::shoulderPos(int h) const {
    float side = (h == 0) ? -1.0f : 1.0f;
    float lunge = lungeAmount();
    float dip = punchDip() * 0.55f;
    // Rotacao biomecanica do tronco: ombro arma para tras no preparo e projeta a frente no impacto
    float tw = torsoTwist();
    float zTwist = side * tw * 0.42f;
    float xTwist = -std::fabs(tw) * side * 0.04f;
    float yDrop = 0;
    if (hands[h].phase != HAND_IDLE && (hands[h].type == UPPER || hands[h].type == CORPO)) {
        float w = (hands[h].phase == HAND_WINDUP) ? easeInOut(hands[h].t) : hands[h].extension() * 0.5f;
        yDrop = 0.045f * w;
    }
    Vec3 p = local(side * 0.22f * bulk + lean * 0.22f + xTwist,
                   1.42f - duck * 0.33f - dip - yDrop,
                   lunge * 0.16f + zTwist);
    if (downAnim > 0.001f) p = lerp(p, local(side * 0.25f, 0.25f, -0.95f), easeInOut(downAnim));
    return p;
}

Vec3 Fighter::restGlovePos(int h) const {
    if (useMitts) return mittTarget[h];
    float side = (h == 0) ? -1.0f : 1.0f;
    Vec3 head = headPos() - snap * 0.5f;
    Vec3 torso = torsoPos();
    Vec3 R = right(), U(0, 1, 0), F = fwd();
    // Jogador permanece completamente imovel quando nao ha interacao
    float bob = isPlayer ? 0.0f : std::sin(animTime * 3.2f + side) * 0.012f;
    Vec3 idle = head + R * (side * 0.20f) + U * (-0.25f + bob) + F * 0.30f;
    Vec3 high = head + R * (side * 0.105f) + U * (-0.06f) + F * 0.27f;
    Vec3 low  = torso + R * (side * 0.14f) + U * 0.02f + F * 0.28f;
    // Mao oposta sobe para proteger o queixo enquanto a outra golpeia (postura realista de boxe)
    if (hands[1 - h].attacking() && guardAmt < 0.2f) {
        float cover = (hands[1 - h].phase == HAND_WINDUP) ? easeInOut(hands[1 - h].t) * 0.55f : 0.55f;
        idle = lerp(idle, high, cover);
    }
    Vec3 g = lerp(high, low, guardLow);
    Vec3 p = lerp(idle, g, guardAmt);
    if (downAnim > 0.001f) p = lerp(p, local(side * 0.5f, 0.15f, -0.7f), easeInOut(downAnim));
    return p;
}

// Esferas da guarda (luvas + antebracos). So existem com guarda levantada.
int Fighter::guardSpheres(Vec3* c, float* r) const {
    if (guardAmt < 0.6f || status != ST_ACTIVE) return 0;
    int n = 0;
    Vec3 R = right(), U(0, 1, 0), F = fwd();
    for (int h = 0; h < 2; ++h) {
        if (hands[h].phase != HAND_IDLE) continue;
        float side = (h == 0) ? -1.0f : 1.0f;
        Vec3 p = hands[h].pos;
        c[n] = p; r[n] = 0.12f; ++n;
        Vec3 fore = p + U * (-0.12f * (1 - guardLow) + 0.03f * guardLow)
                      + R * (side * (0.04f + 0.05f * guardLow)) + F * (-0.08f);
        c[n] = fore; r[n] = 0.085f; ++n;
    }
    return n;
}

// ---------------------------------------------------------------------------
float Fighter::baseDamage(PunchType t) {
    static const float d[NUM_PUNCH] = { 6.5f, 9.5f, 12.0f, 6.0f };
    return d[t];
}
float Fighter::staminaCost(PunchType t) {
    static const float c[NUM_PUNCH] = { 7.0f, 11.0f, 15.0f, 9.0f };
    return c[t];
}

void Fighter::drainStamina(float amount, bool latchExhausted) {
    stamina = std::max(0.0f, stamina - amount);
    if (stamina <= 0.01f && latchExhausted) {
        stamina = 0.0f;
        exhausted = true;
    }
    staminaDelay = std::max(staminaDelay, 0.45f);
}

bool Fighter::startPunch(int h, PunchType t, float windupOverride, bool feint) {
    if (!canAct()) return false;
    if (isStaminaDepleted()) return false; // sem estamina nao executa golpes
    Hand& hd = hands[h];
    if (hd.busy()) return false;
    if (hands[1 - h].attacking()) return false; // cadencia realista: nao lanca dois socos simultaneos

    // Tempos mais cadenciados e individuais para cada tipo de golpe:
    // Direto (mais enxuto), Corpo (mudanca de nivel), Gancho (arco lateral), Uppercut (mais pesado)
    static const float wind[NUM_PUNCH] = { 0.15f, 0.23f, 0.26f, 0.19f };
    static const float ext[NUM_PUNCH]  = { 0.21f, 0.29f, 0.30f, 0.25f };
    static const float ret[NUM_PUNCH]  = { 0.25f, 0.33f, 0.36f, 0.29f };
    float sf = speedFactor();
    if (furyTimer > 0) sf *= 0.82f;

    hd.type = t;
    hd.feint = feint;
    hd.dWindup = (windupOverride > 0 ? windupOverride : wind[t] * sf);
    hd.dExtend = ext[t] * sf;
    hd.dRetract = ret[t] * sf;
    hd.counter = counterTimer > 0;
    hd.fury = furyTimer > 0;
    hd.resolved = false;
    hd.id = nextPunchId++;

    float cost = feint ? 3.0f : staminaCost(t) * (hd.fury ? 0.55f : 1.0f);
    hd.tired = stamina < cost;
    if (hd.tired) hd.dWindup *= 1.35f;
    // Se ja nao tinha folego suficiente para o golpe e zerou, entra em exaustao imediata;
    // se pagou o custo integral e zerou, trava a exaustao ao recolher (beginRetract).
    drainStamina(cost, hd.tired);

    hd.windFrom = hd.pos;
    hd.aimSet = false;
    hd.phase = HAND_WINDUP;
    hd.t = 0;
    guardMode = GUARD_NONE;   // nao da para socar com a guarda fechada
    if (!feint) ++thrown;
    return true;
}

void Fighter::beginRetract(int h) {
    Hand& hd = hands[h];
    float side = (h == 0) ? -1.0f : 1.0f;
    Vec3 rest = restGlovePos(h);
    Vec3 R = right(), U(0, 1, 0), F = fwd();
    hd.phase = HAND_RETRACT;
    hd.t = 0;
    hd.retractFrom = hd.pos;
    Vec3 mid = (hd.retractFrom + rest) * 0.5f;
    switch (hd.type) {
        case RETO:   hd.retractCtrl = mid + U * -0.03f; break;
        case GANCHO: hd.retractCtrl = mid + R * (-side * 0.06f) + U * -0.06f; break;
        case UPPER:  hd.retractCtrl = mid + F * -0.06f + U * -0.06f; break;
        case CORPO:  hd.retractCtrl = mid + U * -0.09f + R * (side * 0.06f); break;
        default:     hd.retractCtrl = mid; break;
    }
    if (stamina <= 0.01f) { stamina = 0.0f; exhausted = true; }
}

void Fighter::setGuard(GuardMode m) {
    if (m != GUARD_NONE && guardMode == GUARD_NONE) guardRaisedTime = 0;
    guardMode = m;
}

void Fighter::takeSnap(const Vec3& dir, float power) {
    snapVel += dir * power;
}

// ---------------------------------------------------------------------------
void Fighter::update(float dt, const Vec3& targetHead, const Vec3& targetBody) {
    animTime += dt;
    stunTimer = std::max(0.0f, stunTimer - dt);
    counterTimer = std::max(0.0f, counterTimer - dt);
    exposedTimer = std::max(0.0f, exposedTimer - dt);
    liverTimer = std::max(0.0f, liverTimer - dt);
    hitFlash = std::max(0.0f, hitFlash - dt);
    furyTimer = std::max(0.0f, furyTimer - dt);
    staminaDelay = std::max(0.0f, staminaDelay - dt);
    guardRaisedTime += dt;

    if (stamina <= 0.01f && !hands[0].attacking() && !hands[1].attacking()) {
        stamina = 0.0f;
        exhausted = true;
    }

    if (status != ST_ACTIVE) {
        guardMode = GUARD_NONE; leanTarget = 0; duckTarget = 0;
    }
    downAnim = approach(downAnim, status != ST_ACTIVE ? 1.0f : 0.0f, status != ST_ACTIVE ? 5.0f : 3.0f, dt);

    // Postura suavizada (agilidade deixa a esquiva mais rapida)
    float postureRate = 12.0f + agilidade * 1.2f;
    if (stunTimer > 0) {
        if (!isPlayer) {
            leanTarget = std::sin(animTime * 7.0f) * 0.25f; // adversario cambaleando
            duckTarget = 0.1f;
        } else {
            leanTarget = 0.0f;
            duckTarget = 0.0f;
        }
        guardMode = GUARD_NONE;
    }
    lean = approach(lean, leanTarget, postureRate, dt);
    duck = approach(duck, duckTarget, postureRate, dt);
    guardAmt = approach(guardAmt, guardMode != GUARD_NONE ? 1.0f : 0.0f, 16.0f + agilidade, dt);
    guardLow = approach(guardLow, guardMode == GUARD_LOW ? 1.0f : 0.0f, 15.0f, dt);

    // Mola da reacao da cabeca
    snapVel += (snap * -140.0f - snapVel * 14.0f) * dt;
    snap += snapVel * dt;

    // Estamina regenera mais devagar e somente com os bracos livres e apos o atraso de esforco
    bool busyHands = hands[0].busy() || hands[1].busy();
    if (!busyHands && staminaDelay <= 0.0f && status == ST_ACTIVE) {
        float regen = 3.6f + resistencia * 0.55f;
        if (guardMode != GUARD_NONE) regen *= 0.45f;
        if (liverTimer > 0) regen *= 0.25f;
        stamina = std::min(maxStamina, stamina + regen * dt);
        if (exhausted && stamina >= maxStamina * 0.15f) exhausted = false;
    }

    // Maquina de estados das maos
    for (int h = 0; h < 2; ++h) {
        Hand& hd = hands[h];
        float side = (h == 0) ? -1.0f : 1.0f;
        Vec3 rest = restGlovePos(h);
        Vec3 R = right(), U(0, 1, 0), F = fwd();
        hd.prevPos = hd.pos;

        switch (hd.phase) {
        case HAND_IDLE:
            hd.pos = isPlayer && length(hd.pos - rest) < 1e-4f ? rest : approach(hd.pos, rest, 20.0f, dt);
            break;

        case HAND_WINDUP: {
            if (!hd.aimSet) { hd.aimHead = targetHead; hd.aimBody = targetBody; hd.aimSet = true; }
            hd.t += dt / hd.dWindup;
            // Preparo biomecanico individual de cada golpe
            Vec3 off;
            switch (hd.type) {
                case RETO:   off = F * -0.10f + R * (-side * 0.025f) + U * 0.02f; break;
                case GANCHO: off = R * (side * 0.22f) + F * -0.10f + U * -0.01f; break;
                case UPPER:  off = U * -0.25f + F * -0.06f + R * (side * 0.06f); break;
                case CORPO:  off = U * -0.19f + R * (side * 0.13f) + F * -0.07f; break;
                default: break;
            }
            hd.pos = lerp(hd.windFrom, rest + off, easeInOut(hd.t));
            if (hd.t >= 1.0f) {
                if (hd.feint) {           // finta: desiste do golpe
                    beginRetract(h);
                    events.push_back({ FighterEvent::FEINT_DONE, h });
                    break;
                }
                // Lanca o golpe na direcao em que o alvo estava quando o preparo comecou
                Vec3 aim = (hd.type == CORPO) ? hd.aimBody : hd.aimHead;
                Vec3 now = (hd.type == CORPO) ? targetBody : targetHead;
                Vec3 target = lerp(aim, now, tracking);
                // O uppercut sobe procurando o queixo: acompanha quem se abaixa
                if (hd.type == UPPER) target.y = std::min(target.y, now.y);
                hd.start = hd.pos;
                Vec3 dir = normalize(target - hd.start);
                hd.end = target + dir * 0.12f;
                Vec3 sh = shoulderPos(h);
                const float reach = 1.15f;
                if (length(hd.end - sh) > reach) hd.end = sh + normalize(hd.end - sh) * reach;
                Vec3 mid = (hd.start + hd.end) * 0.5f;
                switch (hd.type) {
                    case RETO:   hd.ctrl = mid + U * 0.025f + R * (-side * 0.015f); break;
                    case GANCHO: hd.ctrl = mid + R * (side * 0.72f) + U * 0.02f + F * -0.05f; break;
                    case UPPER:  hd.ctrl = mid + U * -0.46f + F * -0.12f + R * (side * 0.04f); break;
                    case CORPO:  hd.ctrl = mid + U * -0.14f + R * (side * 0.15f); break;
                    default: hd.ctrl = mid; break;
                }
                hd.phase = HAND_EXTEND;
                hd.extendDone = false;
                hd.t = 0;
                hd.prevPos = hd.pos;
                events.push_back({ FighterEvent::LAUNCH, h });
            }
            break;
        }

        case HAND_EXTEND: {
            hd.t += dt / hd.dExtend;
            float s = std::min(hd.t, 1.0f);
            // Curva de aceleracao distinta por golpe (direto estala rapido; gancho/upper ganham inercia)
            float curveT = (hd.type == RETO) ? easeOutCubic(s) : easeInOut(std::pow(s, 0.72f));
            hd.pos = bezier2(hd.start, hd.ctrl, hd.end, curveT);
            if (hd.t >= 1.0f) { hd.t = 1.0f; hd.extendDone = true; }
            break;
        }

        case HAND_RETRACT:
            hd.t += dt / hd.dRetract;
            hd.pos = bezier2(hd.retractFrom, hd.retractCtrl, rest, easeInOut(std::min(hd.t, 1.0f)));
            if (hd.t >= 1.0f) { hd.phase = HAND_IDLE; hd.t = 0; hd.pos = rest; }
            break;
        }
    }
}

// Chamado pelo jogo DEPOIS do teste de colisao do quadro: golpes que chegaram
// ao fim da trajetoria sem acertar nada viram "erro" (whiff).
void Fighter::finishExtends() {
    for (int h = 0; h < 2; ++h) {
        Hand& hd = hands[h];
        if (hd.phase == HAND_EXTEND && hd.extendDone) {
            if (!hd.resolved) events.push_back({ FighterEvent::WHIFF, h });
            beginRetract(h);
        }
    }
}
