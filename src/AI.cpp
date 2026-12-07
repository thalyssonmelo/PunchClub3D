// ============================================================================
//  AI.cpp - Implementacao da IA do adversario (guarda adaptativa e esquivas)
// ============================================================================
#include "AI.h"
#include <cmath>

static const float TYPE_WINDUP_MULT[NUM_PUNCH] = { 0.88f, 1.15f, 1.28f, 1.02f };

const char* OpponentAI::modeName() const {
    switch (mode) {
        case NEUTRO:      return "NEUTRO";
        case ATACANDO:    return "ATACANDO";
        case DEFENDENDO:  return "DEFENDENDO";
        case RECUPERANDO: return "RECUPERANDO";
        case ATORDOADO:   return "ATORDOADO";
        case CAIDO:       return "CAIDO";
    }
    return "?";
}

void OpponentAI::reset() {
    mode = NEUTRO;
    queue.clear(); pending.clear();
    thinkTimer = 0.6f; actionTimer = defenseTimer = guardTimer = 0;
    circleTimer = 0; counterQueued = false;
    thought = "estudando o adversario";
}

// ---------------------------------------------------------------------------
// APRENDIZADO E LEITURA DE PADROES
// ---------------------------------------------------------------------------
void OpponentAI::observePlayerPunch(int hand, PunchType t, float gameTime) {
    pressure += 1.0f;
    bodyRatio = lerpf(bodyRatio, t == CORPO ? 1.0f : 0.0f, 0.28f);
    int sym = hand * 4 + (int)t;
    if (gameTime - lastPlayerPunchTime > 2.0f) lastPlayerSym = 8; // nova sequencia
    // Registra a previsao feita ANTES de saber o golpe (para medir acuracia e reagir)
    curPred = predictNext(curPredProb, curPredSamples);
    if (curPredSamples >= 4 && curPred >= 0) {
        predTotal++;
        if (curPred % 4 == (int)t) predHits++;
    }
    markov[lastPlayerSym][sym]++;
    lastPlayerSym = sym;
    lastPlayerPunchTime = gameTime;
}

int OpponentAI::predictNext(float& prob, int& samples) const {
    const int* row = markov[lastPlayerSym];
    int total = 0, best = -1, bestC = 0;
    // agrupa por tipo de golpe (mao esquerda/direita somadas)
    int byType[NUM_PUNCH] = {};
    for (int i = 0; i < 8; ++i) { total += row[i]; byType[i % 4] += row[i]; }
    for (int t = 0; t < NUM_PUNCH; ++t) if (byType[t] > bestC) { bestC = byType[t]; best = t; }
    samples = total;
    prob = total > 0 ? bestC / (float)total : 0.0f;
    return best;
}

// Escolhe inteligentemente entre guarda alta e baixa com base nos habitos do jogador
GuardMode OpponentAI::preferredGuard() const {
    float prob = 0; int samples = 0;
    int nextT = predictNext(prob, samples);
    if (samples >= 4 && nextT == CORPO && prob >= 0.42f && chance(0.5f + 0.5f * p.readSkill))
        return GUARD_LOW;
    float lowChance = clampf((bodyRatio - 0.26f) * 1.5f, 0.0f, 0.72f) * (0.4f + 0.6f * p.readSkill);
    return chance(lowChance) ? GUARD_LOW : GUARD_HIGH;
}

void OpponentAI::observeMyResult(PunchType t, int result) {
    tries[t] += 1.0f;
    if (result == 0) success[t] += 1.0f;
    else if (result == 1) success[t] += 0.25f; // bloqueado ainda drena estamina do jogador
}

void OpponentAI::observePlayerCounter() { playerCounters++; }

// Ao apanhar, fecha a guarda (adaptando altura) ou recua com esquiva para cortar a sequencia
void OpponentAI::observeHitTaken(Fighter& me) {
    recentHits += 1.0f;
    if (me.stunTimer > 0) return;
    if (mode == ATACANDO && recentHits < 1.8f) return;
    if (chance(p.defense * 0.75f + recentHits * 0.14f)) {
        queue.clear();
        if (me.stamina < me.maxStamina * 0.28f && chance(0.45f + p.counter * 0.4f)) {
            // Pouca estamina: prefere esquivar lateralmente para nao ter a guarda quebrada
            me.setGuard(GUARD_NONE);
            me.leanTarget = (chance(0.5f) ? 1.0f : -1.0f) * 0.95f;
            me.duckTarget = 0;
            defenseTimer = 0.55f;
            mode = DEFENDENDO;
            thought = "saindo da linha sob pressao";
        } else {
            GuardMode gm = preferredGuard();
            me.setGuard(gm);
            me.leanTarget = 0; me.duckTarget = 0;
            guardTimer = randf(0.65f, 1.25f);
            mode = DEFENDENDO;
            defenseTimer = guardTimer;
            thought = gm == GUARD_LOW ? "protegendo o tronco" : "fechando a guarda";
        }
    }
}

// Escolha do golpe: preferencia da personalidade + UCB1 + contexto tatico
PunchType OpponentAI::chooseType(const Fighter& me, const Fighter& player) const {
    float w[NUM_PUNCH];
    float T = 0;
    for (int t = 0; t < NUM_PUNCH; ++t) T += tries[t];
    float L = p.learning;
    for (int t = 0; t < NUM_PUNCH; ++t) {
        float ucb = successRate(t) + 0.35f * std::sqrt(std::log(T + 2.0f) / (tries[t] + 1.0f));
        w[t] = p.prefer[t] * (1.0f - L) + L * ucb * 2.0f;
    }
    // Contexto: explora brechas na guarda e na postura do jogador
    if (player.guardAmt > 0.55f && player.guardLow < 0.5f) {
        w[CORPO] *= 2.8f; w[UPPER] *= 1.6f; w[RETO] *= 0.4f; w[GANCHO] *= 0.6f;
    } else if (player.guardAmt > 0.55f && player.guardLow >= 0.5f) {
        w[RETO] *= 2.2f; w[GANCHO] *= 2.0f; w[UPPER] *= 1.6f; w[CORPO] *= 0.15f;
    }
    if (player.duck > 0.4f) { w[UPPER] *= 2.6f; w[CORPO] *= 1.3f; w[RETO] *= 0.4f; }
    if (player.stunTimer > 0) { w[UPPER] *= 2.2f; w[GANCHO] *= 1.7f; }
    // Se o jogador esta ficando sem folego, castiga o corpo ou quebra a guarda
    if (player.stamina < player.maxStamina * 0.30f) { w[CORPO] *= 1.7f; w[GANCHO] *= 1.4f; }
    // Gestao da propria estamina: evita golpes caros quando cansado
    if (me.stamina < me.maxStamina * 0.38f) { w[UPPER] *= 0.35f; w[GANCHO] *= 0.65f; w[RETO] *= 1.8f; }

    float sum = 0;
    for (float x : w) sum += x;
    float r = randf(0, sum);
    for (int t = 0; t < NUM_PUNCH; ++t) { r -= w[t]; if (r <= 0) return (PunchType)t; }
    return RETO;
}

void OpponentAI::buildCombo(const Fighter& me, const Fighter& player) {
    queue.clear();
    bool fury = me.furyTimer > 0;
    float sr = me.stamina / me.maxStamina;
    int maxLen = fury ? 4 : (sr < 0.45f ? 2 : 3);
    int n = 1;
    while (n < maxLen && chance(p.combo * sr + (fury ? 0.45f : 0.0f))) n++;
    int hand = chance(0.6f) ? 0 : 1;
    if (p.feint > 0 && sr > 0.4f && chance(p.feint)) {
        PunchType ft = chance(0.5f) ? RETO : GANCHO;
        queue.push_back({ hand, ft, 0, true, false, false });
        thought = "finta tatica...";
        hand = 1 - hand;
    } else {
        thought = n > 1 ? "combinacao de " + std::to_string(n) + " golpes" : "ataque cadenciado";
    }
    for (int i = 0; i < n; ++i) {
        PunchType t = chooseType(me, player);
        if (i == 0 && t == RETO && queue.empty()) hand = 0; // jab de abertura
        bool follow = i > 0 || !queue.empty();
        queue.push_back({ hand, t, i == 0 ? 0.03f : randf(0.10f, 0.22f), false, follow, false });
        hand = 1 - hand;
    }
}

// Reacao inteligente a um golpe percebido (pondera tipo de golpe + estamina disponivel)
void OpponentAI::react(Fighter& me, const Fighter& player, int hand, PunchType t) {
    float c = p.defense;
    if (me.stamina < me.maxStamina * 0.20f) c *= 0.78f;
    if (mode == RECUPERANDO || mode == DEFENDENDO) c = std::min(0.98f, c + 0.18f);
    bool extending = me.hands[0].phase == HAND_EXTEND || me.hands[1].phase == HAND_EXTEND;
    if (extending) c *= 0.22f;  // no meio da extensao do proprio soco e dificil defender
    if (!chance(c)) { thought = "nao reagiu a tempo"; return; }

    // Aborta o proprio preparo para priorizar a defesa
    for (int k = 0; k < 2; ++k) if (me.hands[k].phase == HAND_WINDUP) me.beginRetract(k);
    queue.clear();

    float side = hand == 0 ? -1.0f : 1.0f;
    float leanAway = -signf(dot(player.right() * side, me.right()));
    float sr = me.stamina / me.maxStamina;
    float wDodge = 0, wDuck = 0, wBlock = 0, wLow = 0;
    switch (t) {
        case RETO:
            wDodge = 0.38f + p.counter * 0.9f;
            wDuck  = 0.28f + p.counter * 0.55f;
            wBlock = 0.42f + (1.0f - p.counter) * 0.45f;
            break;
        case GANCHO:
            wDuck  = 0.46f + p.counter * 0.55f;
            wDodge = 0.38f + p.counter * 0.45f;
            wBlock = 0.36f + (1.0f - p.counter) * 0.40f;
            break;
        case UPPER:
            // Nunca se abaixa contra uppercut; prefere esquiva lateral para punir no contra-ataque
            wDodge = 0.95f + p.counter * 0.50f;
            wBlock = sr > 0.45f ? 0.28f : 0.05f;
            break;
        case CORPO:
            // Inclinacoes nao evitam golpes no tronco: fecha a guarda baixa
            wLow = 1.0f;
            break;
        default: break;
    }

    // Com estamina baixa, evita bloquear golpes altos para nao sofrer quebra de guarda, priorizando esquivas
    if (t != CORPO && sr < 0.42f) {
        wDodge *= 1.85f;
        wDuck  *= 1.85f;
        wBlock *= 0.25f;
    }

    float sum = wDodge + wDuck + wBlock + wLow;
    float r = randf(0, sum);
    if ((r -= wDodge) <= 0) {
        me.setGuard(GUARD_NONE);
        float dir = (t == GANCHO) ? leanAway : (chance(0.5f) ? 1.0f : -1.0f);
        me.leanTarget = dir * randf(0.88f, 1.0f);
        me.duckTarget = 0;
        thought = std::string("esquiva lateral (") + punchName(t) + ")";
    } else if ((r -= wDuck) <= 0) {
        me.setGuard(GUARD_NONE);
        me.duckTarget = 1; me.leanTarget = 0;
        thought = std::string("abaixou (") + punchName(t) + ")";
    } else if ((r -= wBlock) <= 0) {
        me.setGuard(GUARD_HIGH); guardTimer = 0.6f;
        me.leanTarget = 0; me.duckTarget = 0;
        thought = std::string("guarda alta (") + punchName(t) + ")";
    } else {
        me.setGuard(GUARD_LOW); guardTimer = 0.6f;
        me.leanTarget = 0; me.duckTarget = 0;
        thought = "guarda baixa (Corpo)";
    }
    mode = DEFENDENDO;
    defenseTimer = 0.52f;
}

// ---------------------------------------------------------------------------
void OpponentAI::update(float dt, Fighter& me, const Fighter& player) {
    time += dt;
    pressure = std::max(0.0f, pressure - dt * 0.75f);
    recentHits = std::max(0.0f, recentHits - dt * 0.5f);
    if (me.status != ST_ACTIVE) { mode = CAIDO; queue.clear(); pending.clear(); return; }
    if (me.stunTimer > 0) { mode = ATORDOADO; queue.clear(); thought = "atordoado!"; return; }
    if (mode == ATORDOADO || mode == CAIDO) { mode = NEUTRO; thinkTimer = 0.2f; }

    // ---------------- PERCEPCAO (com atraso de reacao + Markov) ----------------
    for (int h = 0; h < 2; ++h) {
        const Hand& ph = player.hands[h];
        if (ph.attacking() && ph.id != lastSeenId[h]) {
            lastSeenId[h] = ph.id;
            float r = p.reaction * randf(0.8f, 1.2f);
            PunchType seen = chance(p.readSkill) ? ph.type : (PunchType)randi(0, 3);
            bool predicted = false;
            // Antecipacao: se o modelo de Markov tem confianca, antecipa a defesa
            if (p.learning > 0 && curPredSamples >= 4 && curPredProb > 0.42f &&
                chance(p.learning * curPredProb)) {
                r *= 0.38f;
                seen = (PunchType)curPred;
                predicted = true;
            }
            pending.push_back({ ph.id, h, seen, r, predicted });
        }
    }
    for (size_t i = 0; i < pending.size();) {
        Pending& pd = pending[i];
        pd.timeLeft -= dt;
        if (pd.timeLeft <= 0) {
            const Hand& ph = player.hands[pd.hand];
            if (ph.id == pd.id && ph.attacking() && !ph.resolved) {
                react(me, player, pd.hand, pd.seenType);
                if (pd.predicted) thought = "antecipei seu " + std::string(punchName(pd.seenType)) + "!";
            }
            pending.erase(pending.begin() + i);
        } else ++i;
    }

    // ---------------- CONTRA-ATAQUE apos esquiva ou bloqueio perfeito ----------------
    if (me.counterTimer > 0 && !counterQueued && mode != ATACANDO && !me.isStaminaDepleted()) {
        counterQueued = true;
        if (chance(0.35f + p.counter * 0.65f)) {
            queue.clear();
            PunchType t = player.duck > 0.4f ? UPPER
                        : (player.guardAmt > 0.55f && player.guardLow < 0.5f ? CORPO
                        : (chance(0.55f) ? GANCHO : RETO));
            int hand = me.lean > 0 ? 0 : 1;
            queue.push_back({ hand, t, 0.0f, false, false, true });
            if (chance(p.combo) && me.stamina > me.maxStamina * 0.4f)
                queue.push_back({ 1 - hand, chooseType(me, player), 0.12f, false, true, false });
            me.leanTarget = 0; me.duckTarget = 0;
            mode = ATACANDO; actionTimer = 0;
            thought = "CONTRA-ATAQUE!";
        }
    }
    if (me.counterTimer <= 0) counterQueued = false;

    guardTimer -= dt;

    // ---------------- MAQUINA DE ESTADOS ----------------
    switch (mode) {
    case DEFENDENDO: {
        bool playerAttacking = player.hands[0].attacking() || player.hands[1].attacking();
        if (playerAttacking && me.guardMode != GUARD_NONE)
            defenseTimer = std::max(defenseTimer, 0.18f); // mantem guarda ate o golpe passar
        defenseTimer -= dt;

        // Espera o jogador errar ou esgotar a estamina para contra-atacar imediatamente
        if (!playerAttacking && !me.isStaminaDepleted() &&
            (player.exposedTimer > 0 || player.isStaminaDepleted() || player.stamina < player.maxStamina * 0.2f) &&
            queue.empty() && chance(dt * 6.5f * (p.aggression + p.counter))) {
            PunchType t = chooseType(me, player);
            queue.push_back({ chance(0.5f) ? 0 : 1, t, 0.0f, false, false, true });
            if (chance(p.combo)) queue.push_back({ 1 - queue.back().hand, chooseType(me, player), 0.12f, false, true, false });
            me.leanTarget = 0; me.duckTarget = 0;
            mode = ATACANDO; actionTimer = 0;
            thought = player.exposedTimer > 0 ? "voce errou: puni!" : "sem estamina: hora de punir!";
            break;
        }
        if (defenseTimer <= 0) {
            me.leanTarget = 0; me.duckTarget = 0;
            if (guardTimer <= 0) me.setGuard(GUARD_NONE);
            mode = NEUTRO; thinkTimer = randf(0.08f, 0.22f);
        }
        break;
    }

    case ATACANDO: {
        actionTimer -= dt;
        if (actionTimer <= 0 && !queue.empty()) {
            Action a = queue.front();
            if (!me.hands[a.hand].busy() && !me.hands[1 - a.hand].attacking()) {
                if (me.isStaminaDepleted()) {
                    queue.clear();
                    mode = RECUPERANDO; recoverTimer = 0;
                    break;
                }
                float w = p.telegraph * TYPE_WINDUP_MULT[a.type];
                if (a.follow) w *= 0.80f;
                if (a.counter) w = p.telegraph * 0.55f;
                if (a.feint) w = p.telegraph * 0.82f;
                if (me.stamina < me.maxStamina * 0.3f) w *= 1.25f;
                if (me.furyTimer > 0) w *= 0.72f;
                if (me.startPunch(a.hand, a.type, w, a.feint)) {
                    queue.pop_front();
                    if (!a.feint) myAttacks++;
                    actionTimer = queue.empty() ? 0 : queue.front().delay;
                    if (a.feint) actionTimer = w + 0.04f; // espera a finta terminar
                }
            }
        }
        if (queue.empty() && !me.hands[0].busy() && !me.hands[1].busy()) {
            mode = NEUTRO;
            thinkTimer = randf(0.18f, 0.38f);
            // Fecha a guarda de forma inteligente depois de atacar (especialmente contra contra-atacantes)
            float habit = playerCounters / (myAttacks + 2.0f);
            if (chance(p.defense * 0.50f + p.learning * habit * 2.5f)) {
                me.setGuard(preferredGuard()); guardTimer = 0.7f;
                if (habit > 0.15f && p.learning > 0) thought = "cobrindo apos atacar";
            }
        }
        break;
    }

    case RECUPERANDO:
        recoverTimer += dt;
        me.setGuard(preferredGuard());
        me.leanTarget = std::sin(time * 2.0f) * 0.12f;
        if (me.stamina > me.maxStamina * 0.58f || recoverTimer > 3.5f) {
            mode = NEUTRO; thinkTimer = 0.12f;
        }
        break;

    case NEUTRO: {
        // Movimentacao lateral e postura viva do adversario no ringue
        circleTimer -= dt;
        if (circleTimer <= 0) { circleDir = chance(0.5f) ? 1.0f : -1.0f; circleTimer = randf(0.9f, 2.2f); }
        me.base.x = clampf(me.base.x + circleDir * 0.22f * dt, -0.42f, 0.42f);
        if (guardTimer <= 0) { me.leanTarget = std::sin(time * 1.7f) * 0.12f * (p.counter + 0.3f); me.duckTarget = 0; }

        thinkTimer -= dt;
        if (thinkTimer > 0) break;
        thinkTimer = randf(0.16f, 0.34f);

        float sr = me.stamina / me.maxStamina;
        if (sr < 0.26f || me.isStaminaDepleted()) {
            mode = RECUPERANDO; recoverTimer = 0;
            thought = "administrando o folego";
            break;
        }
        if (guardTimer <= 0) {
            // Postura defensiva proativa quando o jogador pressiona
            float g = p.defense * (0.45f + std::min(0.55f, pressure * 0.15f));
            if (chance(g)) { me.setGuard(preferredGuard()); guardTimer = randf(0.45f, 1.1f); }
            else me.setGuard(GUARD_NONE);
        }
        if (me.fury >= 100 && chance(0.55f)) {
            me.furyTimer = 4.0f; me.fury = 0;
            buildCombo(me, player);
            thought = "MODO FURIA!";
            mode = ATACANDO; actionTimer = 0;
            break;
        }
        float atk = p.aggression * 0.42f * (0.35f + 0.65f * sr);
        if (player.exposedTimer > 0) atk *= 2.6f;
        if (player.stunTimer > 0) atk *= 3.0f;
        if (player.isStaminaDepleted() || player.stamina < player.maxStamina * 0.22f) atk *= 2.2f;
        if (me.guardMode != GUARD_NONE && pressure < 0.4f) atk *= 1.35f;
        if (chance(atk)) {
            buildCombo(me, player);
            mode = ATACANDO; actionTimer = 0;
        }
        break;
    }
    default: break;
    }
}
