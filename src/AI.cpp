// ============================================================================
//  AI.cpp - Implementacao modularizada da Inteligencia Artificial do adversario
// ============================================================================
#include "AI.h"
#include <cmath>

namespace {
constexpr float WINDUP_MULTIPLIER_BY_PUNCH[NUM_PUNCH] = { 0.88f, 1.15f, 1.28f, 1.02f };
constexpr float SEQUENCE_RESET_GAP_SECONDS = 2.0f;
constexpr int MIN_MARKOV_SAMPLES = 4;
constexpr float MIN_MARKOV_CONFIDENCE = 0.42f;
} // namespace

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
    attackQueue.clear();
    pendingPerceptions.clear();
    thinkTimer = 0.6f;
    actionTimer = 0.0f;
    defenseTimer = 0.0f;
    guardTimer = 0.0f;
    circleTimer = 0.0f;
    counterQueued = false;
    thought = "estudando o adversario";
}

// ---------------------------------------------------------------------------
// Aprendizado online e leitura de padroes do jogador
// ---------------------------------------------------------------------------
void OpponentAI::observePlayerPunch(int handIndex, PunchType punchType, float gameTime) {
    playerPressure += 1.0f;
    playerBodyPunchRatio = lerpf(playerBodyPunchRatio, punchType == CORPO ? 1.0f : 0.0f, 0.28f);

    if (gameTime - lastPlayerPunchTime > SEQUENCE_RESET_GAP_SECONDS) {
        previousPlayerSymbol = MARKOV_START_SYMBOL;
    }

    latestPrediction = predictNext(latestPredictionProb, latestPredictionSamples);
    if (latestPredictionSamples >= MIN_MARKOV_SAMPLES && latestPrediction >= 0) {
        predTotal++;
        if (latestPrediction % NUM_PUNCH == static_cast<int>(punchType)) {
            predHits++;
        }
    }

    const int currentSymbol = handIndex * NUM_PUNCH + static_cast<int>(punchType);
    transitionCounts[previousPlayerSymbol][currentSymbol]++;
    previousPlayerSymbol = currentSymbol;
    lastPlayerPunchTime = gameTime;
}

int OpponentAI::predictNext(float& outProbability, int& outSampleCount) const {
    const int* transitionRow = transitionCounts[previousPlayerSymbol];
    int totalTransitions = 0;
    int countsByType[NUM_PUNCH] = {};

    for (int symbol = 0; symbol < NUM_PLAYER_SYMBOLS; ++symbol) {
        totalTransitions += transitionRow[symbol];
        countsByType[symbol % NUM_PUNCH] += transitionRow[symbol];
    }

    int mostLikelyType = -1;
    int highestCount = 0;
    for (int type = 0; type < NUM_PUNCH; ++type) {
        if (countsByType[type] > highestCount) {
            highestCount = countsByType[type];
            mostLikelyType = type;
        }
    }

    outSampleCount = totalTransitions;
    outProbability = (totalTransitions > 0) ? (highestCount / static_cast<float>(totalTransitions)) : 0.0f;
    return mostLikelyType;
}

GuardMode OpponentAI::choosePreferredGuard() const {
    float predictedProb = 0.0f;
    int sampleCount = 0;
    const int predictedType = predictNext(predictedProb, sampleCount);

    if (sampleCount >= MIN_MARKOV_SAMPLES &&
        predictedType == CORPO &&
        predictedProb >= MIN_MARKOV_CONFIDENCE &&
        chance(0.5f + 0.5f * p.readSkill)) {
        return GUARD_LOW;
    }

    const float lowGuardProbability = clampf((playerBodyPunchRatio - 0.26f) * 1.5f, 0.0f, 0.72f) *
                                      (0.4f + 0.6f * p.readSkill);
    return chance(lowGuardProbability) ? GUARD_LOW : GUARD_HIGH;
}

void OpponentAI::observeMyResult(PunchType punchType, int outcome) {
    attemptsByPunch[punchType] += 1.0f;
    if (outcome == OUTCOME_LANDED) {
        successesByPunch[punchType] += 1.0f;
    } else if (outcome == OUTCOME_BLOCKED) {
        successesByPunch[punchType] += 0.25f;
    }
}

void OpponentAI::observePlayerCounter() {
    observedPlayerCounters++;
}

void OpponentAI::observeHitTaken(Fighter& self) {
    recentHitsTaken += 1.0f;
    if (self.stunTimer > 0.0f) return;
    if (mode == ATACANDO && recentHitsTaken < 1.8f) return;
    if (!chance(p.defense * 0.75f + recentHitsTaken * 0.14f)) return;

    attackQueue.clear();
    const bool lowOnStamina = self.stamina < self.maxStamina * 0.28f;
    if (lowOnStamina && chance(0.45f + p.counter * 0.4f)) {
        self.setGuard(GUARD_NONE);
        self.leanTarget = (chance(0.5f) ? 1.0f : -1.0f) * 0.95f;
        self.duckTarget = 0.0f;
        defenseTimer = 0.55f;
        mode = DEFENDENDO;
        thought = "saindo da linha sob pressao";
        return;
    }

    const GuardMode guard = choosePreferredGuard();
    self.setGuard(guard);
    self.leanTarget = 0.0f;
    self.duckTarget = 0.0f;
    guardTimer = randf(0.65f, 1.25f);
    defenseTimer = guardTimer;
    mode = DEFENDENDO;
    thought = (guard == GUARD_LOW) ? "protegendo o tronco" : "fechando a guarda";
}

// ---------------------------------------------------------------------------
// Selecao ofensiva e defensiva
// ---------------------------------------------------------------------------
PunchType OpponentAI::chooseAttackPunchType(const Fighter& self, const Fighter& player) const {
    float weights[NUM_PUNCH];
    float totalAttempts = 0.0f;
    for (float attempts : attemptsByPunch) totalAttempts += attempts;

    for (int type = 0; type < NUM_PUNCH; ++type) {
        const float explorationBonus = 0.35f * std::sqrt(std::log(totalAttempts + 2.0f) / (attemptsByPunch[type] + 1.0f));
        const float ucbScore = successRate(type) + explorationBonus;
        weights[type] = p.prefer[type] * (1.0f - p.learning) + p.learning * ucbScore * 2.0f;
    }

    // Ajustes contextuais baseados na postura e estamina atuais
    if (player.guardAmt > 0.55f && player.guardLow < 0.5f) {
        weights[CORPO] *= 2.8f; weights[UPPER] *= 1.6f; weights[RETO] *= 0.4f; weights[GANCHO] *= 0.6f;
    } else if (player.guardAmt > 0.55f && player.guardLow >= 0.5f) {
        weights[RETO] *= 2.2f; weights[GANCHO] *= 2.0f; weights[UPPER] *= 1.6f; weights[CORPO] *= 0.15f;
    }

    if (player.duck > 0.4f) { weights[UPPER] *= 2.6f; weights[CORPO] *= 1.3f; weights[RETO] *= 0.4f; }
    if (player.stunTimer > 0.0f) { weights[UPPER] *= 2.2f; weights[GANCHO] *= 1.7f; }
    if (player.stamina < player.maxStamina * 0.30f) { weights[CORPO] *= 1.7f; weights[GANCHO] *= 1.4f; }
    if (self.stamina < self.maxStamina * 0.38f) { weights[UPPER] *= 0.35f; weights[GANCHO] *= 0.65f; weights[RETO] *= 1.8f; }

    float weightSum = 0.0f;
    for (float weight : weights) weightSum += weight;

    float pick = randf(0.0f, weightSum);
    for (int type = 0; type < NUM_PUNCH; ++type) {
        pick -= weights[type];
        if (pick <= 0.0f) return static_cast<PunchType>(type);
    }
    return RETO;
}

void OpponentAI::buildAttackCombo(const Fighter& self, const Fighter& player) {
    attackQueue.clear();
    const bool inFury = self.furyTimer > 0.0f;
    const float staminaRatio = self.stamina / self.maxStamina;
    const int maxComboLength = inFury ? 4 : (staminaRatio < 0.45f ? 2 : 3);

    int comboLength = 1;
    while (comboLength < maxComboLength && chance(p.combo * staminaRatio + (inFury ? 0.45f : 0.0f))) {
        comboLength++;
    }

    int handIndex = chance(0.6f) ? 0 : 1;
    if (p.feint > 0.0f && staminaRatio > 0.4f && chance(p.feint)) {
        const PunchType feintType = chance(0.5f) ? RETO : GANCHO;
        attackQueue.push_back({ handIndex, feintType, 0.0f, true, false, false });
        thought = "finta tatica...";
        handIndex = 1 - handIndex;
    } else {
        thought = (comboLength > 1) ? ("combinacao de " + std::to_string(comboLength) + " golpes") : "ataque cadenciado";
    }

    for (int step = 0; step < comboLength; ++step) {
        const PunchType type = chooseAttackPunchType(self, player);
        if (step == 0 && type == RETO && attackQueue.empty()) {
            handIndex = 0; // jab de abertura com a mao da frente
        }
        const bool isFollowUp = (step > 0) || !attackQueue.empty();
        const float delay = (step == 0) ? 0.03f : randf(0.10f, 0.22f);
        attackQueue.push_back({ handIndex, type, delay, false, isFollowUp, false });
        handIndex = 1 - handIndex;
    }
}

OpponentAI::DefenseWeights OpponentAI::computeDefenseWeights(PunchType incomingType, float staminaRatio) const {
    DefenseWeights weights;
    switch (incomingType) {
        case RETO:
            weights.lateralDodge = 0.38f + p.counter * 0.9f;
            weights.duck         = 0.28f + p.counter * 0.55f;
            weights.highGuard    = 0.42f + (1.0f - p.counter) * 0.45f;
            break;
        case GANCHO:
            weights.duck         = 0.46f + p.counter * 0.55f;
            weights.lateralDodge = 0.38f + p.counter * 0.45f;
            weights.highGuard    = 0.36f + (1.0f - p.counter) * 0.40f;
            break;
        case UPPER:
            weights.lateralDodge = 0.95f + p.counter * 0.50f;
            weights.highGuard    = (staminaRatio > 0.45f) ? 0.28f : 0.05f;
            break;
        case CORPO:
            weights.lowGuard     = 1.0f;
            break;
        default:
            break;
    }

    if (incomingType != CORPO && staminaRatio < 0.42f) {
        weights.lateralDodge *= 1.85f;
        weights.duck         *= 1.85f;
        weights.highGuard    *= 0.25f;
    }
    return weights;
}

void OpponentAI::reactToIncomingPunch(Fighter& self, const Fighter& player, int playerHandIndex, PunchType incomingType) {
    float reactionChance = p.defense;
    if (self.stamina < self.maxStamina * 0.20f) reactionChance *= 0.78f;
    if (mode == RECUPERANDO || mode == DEFENDENDO) reactionChance = std::min(0.98f, reactionChance + 0.18f);

    const bool midExtension = self.hands[0].phase == HAND_EXTEND || self.hands[1].phase == HAND_EXTEND;
    if (midExtension) reactionChance *= 0.22f;

    if (!chance(reactionChance)) {
        thought = "nao reagiu a tempo";
        return;
    }

    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        if (self.hands[handIndex].phase == HAND_WINDUP) {
            self.beginRetract(handIndex);
        }
    }
    attackQueue.clear();

    const float playerSide = (playerHandIndex == 0) ? -1.0f : 1.0f;
    const float leanAwayDir = -signf(dot(player.right() * playerSide, self.right()));
    const DefenseWeights weights = computeDefenseWeights(incomingType, self.stamina / self.maxStamina);

    const float totalWeight = weights.lateralDodge + weights.duck + weights.highGuard + weights.lowGuard;
    float pick = randf(0.0f, totalWeight);

    if ((pick -= weights.lateralDodge) <= 0.0f) {
        self.setGuard(GUARD_NONE);
        const float dir = (incomingType == GANCHO) ? leanAwayDir : (chance(0.5f) ? 1.0f : -1.0f);
        self.leanTarget = dir * randf(0.88f, 1.0f);
        self.duckTarget = 0.0f;
        thought = std::string("esquiva lateral (") + punchName(incomingType) + ")";
    } else if ((pick -= weights.duck) <= 0.0f) {
        self.setGuard(GUARD_NONE);
        self.duckTarget = 1.0f;
        self.leanTarget = 0.0f;
        thought = std::string("abaixou (") + punchName(incomingType) + ")";
    } else if ((pick -= weights.highGuard) <= 0.0f) {
        self.setGuard(GUARD_HIGH);
        guardTimer = 0.6f;
        self.leanTarget = 0.0f;
        self.duckTarget = 0.0f;
        thought = std::string("guarda alta (") + punchName(incomingType) + ")";
    } else {
        self.setGuard(GUARD_LOW);
        guardTimer = 0.6f;
        self.leanTarget = 0.0f;
        self.duckTarget = 0.0f;
        thought = "guarda baixa (Corpo)";
    }

    mode = DEFENDENDO;
    defenseTimer = 0.52f;
}

// ---------------------------------------------------------------------------
// Sub-etapas do ciclo de atualizacao por quadro
// ---------------------------------------------------------------------------
void OpponentAI::decayShortTermMemory(float dt) {
    elapsedAiTime += dt;
    playerPressure = std::max(0.0f, playerPressure - dt * 0.75f);
    recentHitsTaken = std::max(0.0f, recentHitsTaken - dt * 0.5f);
    guardTimer -= dt;
}

void OpponentAI::perceiveIncomingPlayerPunches(const Fighter& player) {
    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        const Hand& playerHand = player.hands[handIndex];
        if (!playerHand.attacking() || playerHand.id == lastObservedPunchId[handIndex]) continue;

        lastObservedPunchId[handIndex] = playerHand.id;
        float reactionDelay = p.reaction * randf(0.8f, 1.2f);
        PunchType perceivedType = chance(p.readSkill) ? playerHand.type : static_cast<PunchType>(randi(0, 3));
        bool anticipated = false;

        if (p.learning > 0.0f &&
            latestPredictionSamples >= MIN_MARKOV_SAMPLES &&
            latestPredictionProb > MIN_MARKOV_CONFIDENCE &&
            chance(p.learning * latestPredictionProb)) {
            reactionDelay *= 0.38f;
            perceivedType = static_cast<PunchType>(latestPrediction);
            anticipated = true;
        }
        pendingPerceptions.push_back({ playerHand.id, handIndex, perceivedType, reactionDelay, anticipated });
    }
}

void OpponentAI::processPendingPerceptions(float dt, Fighter& self, const Fighter& player) {
    for (size_t i = 0; i < pendingPerceptions.size();) {
        PendingPerception& perception = pendingPerceptions[i];
        perception.reactionTimeRemaining -= dt;
        if (perception.reactionTimeRemaining > 0.0f) {
            ++i;
            continue;
        }

        const Hand& playerHand = player.hands[perception.playerHandIndex];
        if (playerHand.id == perception.punchId && playerHand.attacking() && !playerHand.resolved) {
            reactToIncomingPunch(self, player, perception.playerHandIndex, perception.perceivedType);
            if (perception.anticipatedByMarkov) {
                thought = "antecipei seu " + std::string(punchName(perception.perceivedType)) + "!";
            }
        }
        pendingPerceptions.erase(pendingPerceptions.begin() + i);
    }
}

void OpponentAI::tryQueueCounterAttack(Fighter& self, const Fighter& player) {
    if (self.counterTimer <= 0.0f) {
        counterQueued = false;
        return;
    }
    if (counterQueued || mode == ATACANDO || self.isStaminaDepleted()) return;

    counterQueued = true;
    if (!chance(0.35f + p.counter * 0.65f)) return;

    attackQueue.clear();
    const bool playerHighGuard = player.guardAmt > 0.55f && player.guardLow < 0.5f;
    const PunchType counterType = (player.duck > 0.4f) ? UPPER
                                : (playerHighGuard ? CORPO : (chance(0.55f) ? GANCHO : RETO));
    const int handIndex = (self.lean > 0.0f) ? 0 : 1;

    attackQueue.push_back({ handIndex, counterType, 0.0f, false, false, true });
    if (chance(p.combo) && self.stamina > self.maxStamina * 0.4f) {
        attackQueue.push_back({ 1 - handIndex, chooseAttackPunchType(self, player), 0.12f, false, true, false });
    }

    self.leanTarget = 0.0f;
    self.duckTarget = 0.0f;
    mode = ATACANDO;
    actionTimer = 0.0f;
    thought = "CONTRA-ATAQUE!";
}

float OpponentAI::computePunchWindupDuration(const QueuedPunch& action, const Fighter& self) const {
    float windup = p.telegraph * WINDUP_MULTIPLIER_BY_PUNCH[action.type];
    if (action.isFollowUp) windup *= 0.80f;
    if (action.isCounter) windup = p.telegraph * 0.55f;
    if (action.isFeint) windup = p.telegraph * 0.82f;
    if (self.stamina < self.maxStamina * 0.3f) windup *= 1.25f;
    if (self.furyTimer > 0.0f) windup *= 0.72f;
    return windup;
}

void OpponentAI::updateDefendingState(float dt, Fighter& self, const Fighter& player) {
    const bool playerAttacking = player.hands[0].attacking() || player.hands[1].attacking();
    if (playerAttacking && self.guardMode != GUARD_NONE) {
        defenseTimer = std::max(defenseTimer, 0.18f);
    }
    defenseTimer -= dt;

    const bool playerVulnerable = player.exposedTimer > 0.0f ||
                                  player.isStaminaDepleted() ||
                                  player.stamina < player.maxStamina * 0.2f;

    if (!playerAttacking && !self.isStaminaDepleted() && playerVulnerable &&
        attackQueue.empty() && chance(dt * 6.5f * (p.aggression + p.counter))) {
        const PunchType punishType = chooseAttackPunchType(self, player);
        const int firstHand = chance(0.5f) ? 0 : 1;
        attackQueue.push_back({ firstHand, punishType, 0.0f, false, false, true });
        if (chance(p.combo)) {
            attackQueue.push_back({ 1 - firstHand, chooseAttackPunchType(self, player), 0.12f, false, true, false });
        }
        self.leanTarget = 0.0f;
        self.duckTarget = 0.0f;
        mode = ATACANDO;
        actionTimer = 0.0f;
        thought = (player.exposedTimer > 0.0f) ? "voce errou: puni!" : "sem estamina: hora de punir!";
        return;
    }

    if (defenseTimer <= 0.0f) {
        self.leanTarget = 0.0f;
        self.duckTarget = 0.0f;
        if (guardTimer <= 0.0f) self.setGuard(GUARD_NONE);
        mode = NEUTRO;
        thinkTimer = randf(0.08f, 0.22f);
    }
}

void OpponentAI::updateAttackingState(float dt, Fighter& self) {
    actionTimer -= dt;
    if (actionTimer <= 0.0f && !attackQueue.empty()) {
        const QueuedPunch nextAction = attackQueue.front();
        const bool canLaunchHand = !self.hands[nextAction.handIndex].busy() &&
                                   !self.hands[1 - nextAction.handIndex].attacking();
        if (canLaunchHand) {
            if (self.isStaminaDepleted()) {
                attackQueue.clear();
                mode = RECUPERANDO;
                recoverTimer = 0.0f;
                return;
            }
            const float windup = computePunchWindupDuration(nextAction, self);
            if (self.startPunch(nextAction.handIndex, nextAction.type, windup, nextAction.isFeint)) {
                attackQueue.pop_front();
                if (!nextAction.isFeint) totalLaunchedAttacks++;
                actionTimer = attackQueue.empty() ? 0.0f : attackQueue.front().delayBeforeLaunch;
                if (nextAction.isFeint) actionTimer = windup + 0.04f;
            }
        }
    }

    if (attackQueue.empty() && !self.hands[0].busy() && !self.hands[1].busy()) {
        mode = NEUTRO;
        thinkTimer = randf(0.18f, 0.38f);

        const float playerCounterHabit = observedPlayerCounters / (totalLaunchedAttacks + 2.0f);
        if (chance(p.defense * 0.50f + p.learning * playerCounterHabit * 2.5f)) {
            self.setGuard(choosePreferredGuard());
            guardTimer = 0.7f;
            if (playerCounterHabit > 0.15f && p.learning > 0.0f) {
                thought = "cobrindo apos atacar";
            }
        }
    }
}

void OpponentAI::updateRecoveringState(float dt, Fighter& self) {
    recoverTimer += dt;
    self.setGuard(choosePreferredGuard());
    self.leanTarget = std::sin(elapsedAiTime * 2.0f) * 0.12f;

    if (self.stamina > self.maxStamina * 0.58f || recoverTimer > 3.5f) {
        mode = NEUTRO;
        thinkTimer = 0.12f;
    }
}

void OpponentAI::circleAroundRing(float dt, Fighter& self) {
    circleTimer -= dt;
    if (circleTimer <= 0.0f) {
        circleDirection = chance(0.5f) ? 1.0f : -1.0f;
        circleTimer = randf(0.9f, 2.2f);
    }
    self.base.x = clampf(self.base.x + circleDirection * 0.22f * dt, -0.42f, 0.42f);

    if (guardTimer <= 0.0f) {
        self.leanTarget = std::sin(elapsedAiTime * 1.7f) * 0.12f * (p.counter + 0.3f);
        self.duckTarget = 0.0f;
    }
}

void OpponentAI::updateNeutralState(float dt, Fighter& self, const Fighter& player) {
    circleAroundRing(dt, self);

    thinkTimer -= dt;
    if (thinkTimer > 0.0f) return;
    thinkTimer = randf(0.16f, 0.34f);

    const float staminaRatio = self.stamina / self.maxStamina;
    if (staminaRatio < 0.26f || self.isStaminaDepleted()) {
        mode = RECUPERANDO;
        recoverTimer = 0.0f;
        thought = "administrando o folego";
        return;
    }

    if (guardTimer <= 0.0f) {
        const float guardChance = p.defense * (0.45f + std::min(0.55f, playerPressure * 0.15f));
        if (chance(guardChance)) {
            self.setGuard(choosePreferredGuard());
            guardTimer = randf(0.45f, 1.1f);
        } else {
            self.setGuard(GUARD_NONE);
        }
    }

    if (self.fury >= 100.0f && chance(0.55f)) {
        self.furyTimer = 4.0f;
        self.fury = 0.0f;
        buildAttackCombo(self, player);
        thought = "MODO FURIA!";
        mode = ATACANDO;
        actionTimer = 0.0f;
        return;
    }

    float attackChance = p.aggression * 0.42f * (0.35f + 0.65f * staminaRatio);
    if (player.exposedTimer > 0.0f) attackChance *= 2.6f;
    if (player.stunTimer > 0.0f) attackChance *= 3.0f;
    if (player.isStaminaDepleted() || player.stamina < player.maxStamina * 0.22f) attackChance *= 2.2f;
    if (self.guardMode != GUARD_NONE && playerPressure < 0.4f) attackChance *= 1.35f;

    if (chance(attackChance)) {
        buildAttackCombo(self, player);
        mode = ATACANDO;
        actionTimer = 0.0f;
    }
}

void OpponentAI::update(float dt, Fighter& self, const Fighter& player) {
    decayShortTermMemory(dt);

    if (self.status != ST_ACTIVE) {
        mode = CAIDO;
        attackQueue.clear();
        pendingPerceptions.clear();
        return;
    }
    if (self.stunTimer > 0.0f) {
        mode = ATORDOADO;
        attackQueue.clear();
        thought = "atordoado!";
        return;
    }
    if (mode == ATORDOADO || mode == CAIDO) {
        mode = NEUTRO;
        thinkTimer = 0.2f;
    }

    perceiveIncomingPlayerPunches(player);
    processPendingPerceptions(dt, self, player);
    tryQueueCounterAttack(self, player);

    switch (mode) {
        case DEFENDENDO:  updateDefendingState(dt, self, player); break;
        case ATACANDO:    updateAttackingState(dt, self);         break;
        case RECUPERANDO: updateRecoveringState(dt, self);        break;
        case NEUTRO:      updateNeutralState(dt, self, player);   break;
        default: break;
    }
}
