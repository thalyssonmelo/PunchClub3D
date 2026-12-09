// ============================================================================
//  Game.cpp - Implementacao modularizada de estados, combates, treino e camera
// ============================================================================
#include "Game.h"
#include "Audio.h"
#include "Collision.h"
#include "GLInclude.h"
#include "Textures.h"
#include <cctype>
#include <cstdio>
#include <fstream>

Game game;

namespace {

constexpr const char* OPTIONS_FILE = "punchclub3d_opcoes.txt";
constexpr int MAIN_MENU_ITEM_COUNT = 5;
constexpr float PREFIGHT_INTRO_DURATION = 4.2f;
constexpr float ROUND_BREAK_DURATION = 6.0f;
constexpr float INTER_ROUND_HEAL_RATIO = 0.22f;

constexpr int DOWN_NONE = 0;
constexpr int DOWN_PLAYER = 1;
constexpr int DOWN_OPPONENT = 2;

struct MittTargetSpec {
    Vec3 worldPos;
    PunchType expectedPunch;
    int expectedPlayerHand; // -1 aceita qualquer mao
    int holdingCoachHand;
    const char* label;
};

const MittTargetSpec MITT_SPECS[Game::NUM_MITT_TARGETS] = {
    { Vec3(-0.14f, 1.58f, -0.72f), RETO,    0, 1, "JAB (J)" },
    { Vec3( 0.14f, 1.58f, -0.72f), RETO,    1, 0, "DIRETO (L)" },
    { Vec3(-0.36f, 1.52f, -0.66f), GANCHO,  0, 1, "GANCHO ESQ (A+J)" },
    { Vec3( 0.36f, 1.52f, -0.66f), GANCHO,  1, 0, "GANCHO DIR (D+L)" },
    { Vec3( 0.00f, 1.12f, -0.70f), CORPO,  -1, 0, "CORPO (S+J/L)" },
    { Vec3( 0.00f, 1.32f, -0.62f), UPPER,  -1, 1, "UPPER (W+J/L)" },
};

void configureAppearance(Appearance& outLook,
                         RgbColor skin,
                         RgbColor shorts,
                         RgbColor gloves,
                         RgbColor hair,
                         int hairStyle,
                         bool hasBeard,
                         float bodyBulk) {
    outLook.skin[0] = skin.r;     outLook.skin[1] = skin.g;     outLook.skin[2] = skin.b;
    outLook.shorts[0] = shorts.r; outLook.shorts[1] = shorts.g; outLook.shorts[2] = shorts.b;
    outLook.gloves[0] = gloves.r; outLook.gloves[1] = gloves.g; outLook.gloves[2] = gloves.b;
    outLook.hair[0] = hair.r;     outLook.hair[1] = hair.g;     outLook.hair[2] = hair.b;
    outLook.hairStyle = hairStyle;
    outLook.beard = hasBeard;
    outLook.bulk = bodyBulk;
    outLook.mitts = false;
}

std::vector<OpponentDef> buildOpponentCatalog() {
    std::vector<OpponentDef> catalog;
    auto addOpponent = [&](const char* name,
                           const char* nickname,
                           const char* description,
                           float strength,
                           float agility,
                           float endurance,
                           float tracking) -> OpponentDef& {
        OpponentDef def{};
        def.name = name;
        def.nick = nickname;
        def.desc = description;
        def.forca = strength;
        def.agilidade = agility;
        def.resistencia = endurance;
        def.tracking = tracking;
        catalog.push_back(def);
        return catalog.back();
    };

    {
        OpponentDef& o = addOpponent("Zé Pancada", "O Cadenciado",
            "Golpes pesados e cadenciados. Mantém guarda firme contra ataques diretos.",
            3.8f, 3.0f, 4.8f, 0.05f);
        o.p = { 0.44f, 0.54f, 0.20f, 0.24f, 0.56f, 0.20f, 0.15f, 0.05f, 0.64f, { 1.4f, 1.1f, 0.7f, 0.7f } };
        configureAppearance(o.look, { 0.85f, 0.64f, 0.50f }, { 0.45f, 0.45f, 0.50f },
                            { 0.45f, 0.25f, 0.12f }, { 0.20f, 0.15f, 0.10f }, 0, true, 1.12f);
    }
    {
        OpponentDef& o = addOpponent("Mary Hurricane", "A Agressiva",
            "Pressiona com combinações variadas, esquivas rápidas e boa leitura.",
            4.8f, 5.8f, 5.2f, 0.08f);
        o.p = { 0.76f, 0.66f, 0.36f, 0.18f, 0.46f, 0.52f, 0.30f, 0.12f, 0.74f, { 1.4f, 1.2f, 0.7f, 0.9f } };
        configureAppearance(o.look, { 0.75f, 0.52f, 0.38f }, { 0.80f, 0.12f, 0.12f },
                            { 0.92f, 0.92f, 0.92f }, { 0.15f, 0.08f, 0.05f }, 3, false, 0.90f);
    }
    {
        OpponentDef& o = addOpponent("Muralha Souza", "O Tanque",
            "Guarda inteligente alta e baixa, altíssima resistência e golpes no corpo.",
            6.2f, 3.8f, 8.5f, 0.10f);
        o.p = { 0.42f, 0.86f, 0.30f, 0.16f, 0.50f, 0.30f, 0.45f, 0.12f, 0.82f, { 0.8f, 1.0f, 0.9f, 1.6f } };
        configureAppearance(o.look, { 0.55f, 0.38f, 0.27f }, { 0.10f, 0.55f, 0.20f },
                            { 0.08f, 0.08f, 0.08f }, { 0.08f, 0.06f, 0.05f }, 1, true, 1.25f);
    }
    {
        OpponentDef& o = addOpponent("Kenji Sato", "O Contra-Atacante",
            "Mestre nas esquivas e bloqueios perfeitos. Faz fintas e pune erros.",
            5.6f, 7.6f, 6.5f, 0.16f);
        o.p = { 0.50f, 0.84f, 0.88f, 0.13f, 0.42f, 0.42f, 0.70f, 0.30f, 0.88f, { 1.2f, 1.1f, 1.0f, 0.8f } };
        configureAppearance(o.look, { 0.93f, 0.78f, 0.62f }, { 0.12f, 0.25f, 0.75f },
                            { 0.15f, 0.30f, 0.80f }, { 0.05f, 0.05f, 0.06f }, 1, false, 0.95f);
    }
    {
        OpponentDef& o = addOpponent("Mike Thalysson", "O Campeão",
            "Adapta guarda e esquivas aos seus padrões durante a luta com precisão letal.",
            7.5f, 7.8f, 8.2f, 0.22f);
        o.p = { 0.68f, 0.90f, 0.72f, 0.11f, 0.38f, 0.55f, 1.00f, 0.38f, 0.93f, { 1.0f, 1.0f, 1.0f, 1.0f } };
        configureAppearance(o.look, { 0.90f, 0.72f, 0.60f }, { 0.85f, 0.65f, 0.10f },
                            { 0.80f, 0.05f, 0.05f }, { 0.95f, 0.85f, 0.40f }, 2, false, 1.05f);
    }
    return catalog;
}

const std::vector<OpponentDef>& opponentCatalog() {
    static const std::vector<OpponentDef> catalog = buildOpponentCatalog();
    return catalog;
}

} // namespace

// ============================================================================
//  Consultas estaticas de dados e textos didaticos
// ============================================================================
int Game::numOpponents() {
    return static_cast<int>(opponentCatalog().size());
}

const OpponentDef& Game::opponentDef(int index) {
    const int clampedIndex = std::max(0, std::min(index, numOpponents() - 1));
    return opponentCatalog()[clampedIndex];
}

const Appearance& Game::playerLook() {
    static const Appearance look = {
        { 0.85f, 0.66f, 0.52f }, { 0.10f, 0.10f, 0.30f },
        { 0.75f, 0.06f, 0.06f }, { 0.10f, 0.10f, 0.10f },
        1, false, 1.0f, false
    };
    return look;
}

const Appearance& Game::coachLook() {
    static const Appearance look = {
        { 0.45f, 0.30f, 0.20f }, { 0.30f, 0.30f, 0.32f },
        { 0.22f, 0.20f, 0.22f }, { 0.80f, 0.10f, 0.10f },
        4, true, 1.15f, true
    };
    return look;
}

const Appearance& Game::oppLook() const {
    return (state == GS_TRAIN) ? coachLook() : opponentDef(oppIndex).look;
}

const Vec3& Game::mittPosition(int targetIndex) {
    const int safeIndex = std::max(0, std::min(targetIndex, NUM_MITT_TARGETS - 1));
    return MITT_SPECS[safeIndex].worldPos;
}

const char* Game::mittLabel(int targetIndex) {
    return (targetIndex >= 0 && targetIndex < NUM_MITT_TARGETS) ? MITT_SPECS[targetIndex].label : "";
}

int Game::litMittHand() const {
    return (mittTarget >= 0 && mittTarget < NUM_MITT_TARGETS) ? MITT_SPECS[mittTarget].holdingCoachHand : -1;
}

const char* Game::trainFocusName(TrainFocus focus) {
    switch (focus) {
        case TF_COMPLETE: return "COMPLETO (ATAQUE + DEFESA)";
        case TF_DEFENSE:  return "SÓ DEFESA (ESQUIVA E BLOQUEIO)";
        case TF_ATTACK:   return "SÓ ATAQUE (MANOPLAS)";
        default:          return "";
    }
}

const char* Game::drillTitle(DefDrill drill) {
    switch (drill) {
        case DRILL_BLOCK_HIGH: return "BLOQUEIO ALTO (GUARDA ALTA)";
        case DRILL_SLIP:       return "ESQUIVA LATERAL (INCLINAR)";
        case DRILL_BLOCK_LOW:  return "BLOQUEIO BAIXO (GUARDA BAIXA)";
        case DRILL_DUCK:       return "ESQUIVA ABAIXANDO";
        case DRILL_PARRY:      return "APARAR (BLOQUEIO NO ÚLTIMO INSTANTE)";
        default:               return "";
    }
}

const char* Game::drillCommand(DefDrill drill) {
    switch (drill) {
        case DRILL_BLOCK_HIGH: return "SEGURE [ESPAÇO]";
        case DRILL_SLIP:       return "SEGURE [A] OU [D]";
        case DRILL_BLOCK_LOW:  return "SEGURE [ESPAÇO + S]";
        case DRILL_DUCK:       return "SEGURE [S]";
        case DRILL_PARRY:      return "APERTE [ESPAÇO] NA ZONA DOURADA!";
        default:               return "";
    }
}

const char* Game::drillExplanation(DefDrill drill, PunchType punch) {
    switch (drill) {
        case DRILL_BLOCK_HIGH:
            return (punch == GANCHO)
                ? "Luva AMARELA = Gancho na cabeça. Feche a guarda alta para absorver o impacto!"
                : "Luva BRANCA = Direto na cabeça. Segure Espaço para proteger o rosto!";
        case DRILL_SLIP:
            return (punch == UPPER)
                ? "Luva VERMELHA = Uppercut! Abaixar (S) NÃO funciona — incline com A ou D!"
                : "Luva BRANCA = Direto! Saia da linha inclinando com A ou D para contra-atacar!";
        case DRILL_BLOCK_LOW:
            return "Luva AZUL = Golpe no corpo! Guarda alta e esquivas NÃO evitam — use Espaço + S!";
        case DRILL_DUCK:
            return (punch == GANCHO)
                ? "Luva AMARELA = Gancho alto! Abaixe com S para passar por baixo do braço!"
                : "Luva BRANCA = Direto alto! Abaixe com S para fazer o soco passar no vazio!";
        case DRILL_PARRY:
            return "Luva BRANCA = Direto! Levante a guarda (Espaço) perto do impacto para atordoar e abrir contra-ataque!";
        default:
            return "";
    }
}

bool Game::isPlayerInDrillPosture() const {
    if (!coachSwinging) return false;
    switch (curDrill) {
        case DRILL_BLOCK_HIGH: return player.guardMode == GUARD_HIGH;
        case DRILL_BLOCK_LOW:  return player.guardMode == GUARD_LOW;
        case DRILL_SLIP:       return std::fabs(player.leanTarget) > 0.5f || std::fabs(player.lean) > 0.35f;
        case DRILL_DUCK:       return (player.duckTarget > 0.5f || player.duck > 0.35f) && player.guardMode == GUARD_NONE;
        case DRILL_PARRY:      return coachAttackProgress() >= 0.72f && player.guardMode == GUARD_HIGH && player.guardRaisedTime < 0.25f;
        default:               return false;
    }
}

float Game::coachAttackProgress() const {
    if (!coachSwinging) return 0.0f;
    const Hand& hand = opp.hands[coachHand];
    if (hand.phase == HAND_WINDUP) return clampf(hand.t * 0.85f, 0.0f, 0.85f);
    if (hand.phase == HAND_EXTEND) return clampf(0.85f + hand.t * 0.15f, 0.85f, 1.0f);
    return 1.0f;
}

// ============================================================================
//  Efeitos visuais (popups, particulas e mensagens)
// ============================================================================
void Game::addMessage(const std::string& text, float r, float g, float b, float life, float scale) {
    messages.push_back({ text, 0.0f, life, r, g, b, scale });
    if (messages.size() > 4) {
        messages.erase(messages.begin());
    }
}

void Game::addPopup(const Vec3& worldPos, const std::string& text, float r, float g, float b) {
    popups.push_back({ worldPos, text, 0.0f, 0.9f, r, g, b });
}

void Game::spawnParticles(const Vec3& origin, const Vec3& direction, int count, float r, float g, float b) {
    for (int i = 0; i < count; ++i) {
        const Vec3 jitter(randf(-1.0f, 1.0f), randf(0.0f, 1.5f), randf(-1.0f, 1.0f));
        const Vec3 velocity = direction * randf(1.0f, 2.5f) + jitter * 0.9f;
        const float lifetime = randf(0.4f, 0.9f);
        particles.push_back({ origin, velocity, lifetime, lifetime, r, g, b });
    }
}

void Game::updateEffects(float dt) {
    // Remocao O(1) por swap-and-pop em colecoes onde a ordem entre elementos nao importa
    for (size_t i = 0; i < popups.size();) {
        popups[i].t += dt;
        popups[i].pos.y += dt * 0.35f;
        if (popups[i].t > popups[i].life) {
            popups[i] = popups.back();
            popups.pop_back();
        } else {
            ++i;
        }
    }

    for (size_t i = 0; i < particles.size();) {
        Particle& particle = particles[i];
        particle.v.y -= 9.8f * dt;
        particle.p += particle.v * dt;
        particle.life -= dt;
        if (particle.life <= 0.0f || particle.p.y < 0.0f) {
            particles[i] = particles.back();
            particles.pop_back();
        } else {
            ++i;
        }
    }

    // Mantem ordem cronologica vertical nas mensagens centrais (max 4 elementos)
    for (size_t i = 0; i < messages.size();) {
        messages[i].t += dt;
        if (messages[i].t > messages[i].life) {
            messages.erase(messages.begin() + i);
        } else {
            ++i;
        }
    }

    shake = std::max(0.0f, shake - dt * 1.5f);
    redFlash = std::max(0.0f, redFlash - dt * 1.8f);
    whiteFlash = std::max(0.0f, whiteFlash - dt * 3.0f);
    flashTimer = std::max(0.0f, flashTimer - dt);

    if (state == GS_FIGHT && flashTimer <= 0.0f && chance(dt * (0.3f + crowdHype * 2.0f))) {
        flashTimer = 0.12f;
        const float angle = randf(0.0f, 2.0f * PI);
        flashPos = Vec3(std::cos(angle) * 8.0f, randf(2.0f, 5.0f), -0.6f + std::sin(angle) * 8.0f);
    }
}

// ============================================================================
//  Ciclo principal
// ============================================================================
void Game::init() {
    std::srand(42);
    menuSel = 0;
    selectSel = 0;
    loadOptions();
    setupFighters(0);
    changeState(GS_MENU);
}

void Game::changeState(GameState nextState) {
    state = nextState;
    stateTimer = 0.0f;
    paused = false;
}

void Game::update(float dt) {
    dt = std::min(dt, 0.05f);
    if (!paused) {
        gameTime += dt;
        stateTimer += dt;
        noStamMsgTimer = std::max(0.0f, noStamMsgTimer - dt);
    }

    switch (state) {
        case GS_PREFIGHT:
            player.update(dt, opp.headPos(), opp.torsoPos());
            opp.update(dt, player.headPos(), player.torsoPos());
            if (stateTimer > PREFIGHT_INTRO_DURATION) startRound();
            break;

        case GS_FIGHT:
            if (!paused) updateFight(dt);
            break;

        case GS_ROUNDBREAK:
        case GS_RESULT:
            player.update(dt, opp.headPos(), opp.torsoPos());
            opp.update(dt, player.headPos(), player.torsoPos());
            player.events.clear();
            opp.events.clear();
            if (state == GS_ROUNDBREAK && stateTimer > ROUND_BREAK_DURATION) {
                round++;
                startRound();
            }
            break;

        case GS_TRAIN:
            if (!paused) updateTraining(dt);
            break;

        default:
            opp.update(dt, Vec3(0.0f, 1.6f, 0.0f), Vec3(0.0f, 1.2f, 0.0f));
            opp.events.clear();
            break;
    }

    if (!paused) updateEffects(dt);
    updateCamera(dt);

    crowdHype = approach(crowdHype, 0.25f, 0.4f, dt);
    const bool inArena = (state != GS_TRAIN && state != GS_TRAIN_RESULT);
    Audio::setCrowdLevel(inArena ? (0.12f + crowdHype * 0.25f) : 0.0f);
    Audio::update(dt);
}

// ============================================================================
//  Configuracao e fluxo de rounds da luta
// ============================================================================
void Game::setupFighters(int opponentIdx) {
    const OpponentDef& def = opponentDef(opponentIdx);

    player = Fighter();
    player.name = "Você";
    player.isPlayer = true;
    player.base = Vec3(0.0f, 0.0f, 0.0f);
    player.facing = -1.0f;
    player.setupStats(6.0f, 6.0f, 6.0f);

    opp = Fighter();
    opp.name = def.name;
    opp.isPlayer = false;
    opp.base = Vec3(0.0f, 0.0f, -1.2f);
    opp.facing = 1.0f;
    opp.bulk = def.look.bulk;
    opp.tracking = def.tracking;
    opp.setupStats(def.forca, def.agilidade, def.resistencia);

    player.resetForFight();
    opp.resetForFight();

    ai = OpponentAI();
    ai.p = def.p;
    ai.reset();
}

void Game::startFight(int opponentIdx) {
    oppIndex = opponentIdx;
    setupFighters(opponentIdx);
    round = 1;
    whoDown = DOWN_NONE;
    pendingTKO = -1.0f;
    heartbeatTimer = 0.0f;
    popups.clear();
    particles.clear();
    messages.clear();
    changeState(GS_PREFIGHT);
    Audio::play(SND_CHEER, 0.8f);
    crowdHype = 0.8f;
}

void Game::startRound() {
    roundTime = ROUND_LEN;
    player.resetForRound();
    opp.resetForRound();
    player.stamina = player.maxStamina;
    opp.stamina = opp.maxStamina;
    opp.base.x = 0.0f;
    whoDown = DOWN_NONE;
    pendingTKO = -1.0f;
    punchBuffer[0] = punchBuffer[1] = 0.0f;
    ai.reset();

    changeState(GS_FIGHT);
    Audio::play(SND_BELL, 0.9f);
    messages.clear();
    addMessage("ROUND " + std::to_string(round), 1.0f, 0.85f, 0.2f, 1.3f, 1.4f);
    messages.push_back({ "LUTE!", -1.2f, 0.8f, 1.0f, 0.3f, 0.2f, 1.6f });
}

void Game::endRound() {
    Audio::play(SND_BELL, 0.9f);
    Audio::playDelayed(SND_BELL, 0.35f, 0.9f);
    Audio::playDelayed(SND_BELL, 0.70f, 0.9f);

    if (round < NUM_ROUNDS) {
        player.hp = std::min(player.maxHp, player.hp + (player.maxHp - player.hp) * INTER_ROUND_HEAL_RATIO);
        opp.hp = std::min(opp.maxHp, opp.hp + (opp.maxHp - opp.hp) * INTER_ROUND_HEAL_RATIO);
        player.resetForRound();
        opp.resetForRound();
        changeState(GS_ROUNDBREAK);
        return;
    }

    const float playerJudgePoints = player.damageDealt + player.landed * 1.5f + opp.knockdowns * 35.0f;
    const float oppJudgePoints = opp.damageDealt + opp.landed * 1.5f + player.knockdowns * 35.0f;
    char scoreText[96];
    std::snprintf(scoreText, sizeof scoreText, "Pontos dos juízes: %d x %d",
                  static_cast<int>(playerJudgePoints), static_cast<int>(oppJudgePoints));
    finishFight(playerJudgePoints >= oppJudgePoints, "Decisão dos juízes");
    resultExtra = scoreText;
}

void Game::finishFight(bool won, const std::string& method) {
    playerWon = won;
    resultMethod = method;
    resultTitle = won ? "VITÓRIA!" : "DERROTA";
    resultExtra.clear();
    pendingTKO = -1.0f;
    changeState(GS_RESULT);
    Audio::play(SND_CHEER, 1.0f);
    crowdHype = 1.0f;
}

// ============================================================================
//  Entrada do jogador e atualizacao da luta
// ============================================================================
void Game::requestPunch(int handIndex) {
    if (player.isStaminaDepleted()) {
        punchBuffer[handIndex] = 0.0f;
        if (noStamMsgTimer <= 0.0f && player.canAct()) {
            addMessage("SEM ESTAMINA!", 1.0f, 0.4f, 0.2f, 0.7f, 0.75f);
            noStamMsgTimer = 0.9f;
        }
        return;
    }

    PunchType type = RETO;
    if (keys['w']) type = UPPER;
    else if (keys['s']) type = CORPO;
    else if (keys['a'] || keys['d']) type = GANCHO;

    punchBuffer[handIndex] = 0.20f;
    bufferedType[handIndex] = type;
}

void Game::updatePlayerInput(float dt) {
    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        punchBuffer[handIndex] = std::max(0.0f, punchBuffer[handIndex] - dt);
    }
    if (!player.canAct()) return;

    const bool holdingGuard = keys[' '];
    const bool holdingDown = keys['s'];
    player.setGuard(holdingGuard ? (holdingDown ? GUARD_LOW : GUARD_HIGH) : GUARD_NONE);
    player.leanTarget = (keys['d'] ? 1.0f : 0.0f) - (keys['a'] ? 1.0f : 0.0f);
    player.duckTarget = (holdingDown && !holdingGuard) ? 1.0f : 0.0f;
}

void Game::tryBufferedPunches() {
    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        if (punchBuffer[handIndex] <= 0.0f) continue;
        if (keys[' '] || player.isStaminaDepleted()) {
            punchBuffer[handIndex] = 0.0f;
            continue;
        }
        if (player.startPunch(handIndex, bufferedType[handIndex])) {
            punchBuffer[handIndex] = 0.0f;
            if (state == GS_FIGHT) {
                ai.observePlayerPunch(handIndex, bufferedType[handIndex], gameTime);
            }
        }
    }
}

void Game::updateHeartbeatAudio(float dt) {
    heartbeatTimer -= dt;
    if (heartbeatTimer > 0.0f) return;

    if (player.hp < player.maxHp * 0.25f && whoDown == DOWN_NONE) {
        Audio::play(SND_HEART, 0.7f);
        heartbeatTimer = 0.9f;
    } else if (player.furyTimer > 0.0f) {
        Audio::play(SND_HEART, 0.5f, 1.3f);
        heartbeatTimer = 0.5f;
    }
}

void Game::updateFight(float dt) {
    float worldDt = dt;
    if (hitStop > 0.0f) {
        hitStop -= dt;
        worldDt = dt * 0.08f;
    }
    const float playerDt = worldDt;
    const float opponentDt = worldDt * (player.furyTimer > 0.0f ? 0.55f : 1.0f);

    const bool roundActive = (whoDown == DOWN_NONE && pendingTKO < 0.0f);
    if (roundActive) roundTime -= dt;

    updatePlayerInput(dt);
    if (roundActive) {
        ai.update(opponentDt, opp, player);
        tryBufferedPunches();
    }

    player.update(playerDt, opp.headPos(), opp.torsoPos());
    opp.update(opponentDt, player.headPos(), player.torsoPos());

    if (roundActive) {
        resolveHits(player, opp, true);
        if (whoDown == DOWN_NONE) resolveHits(opp, player, false);
    }

    player.finishExtends();
    opp.finishExtends();
    processEvents(player, opp, true);
    processEvents(opp, player, false);

    if (whoDown != DOWN_NONE) updateKnockdown(dt);
    if (pendingTKO >= 0.0f) {
        pendingTKO -= dt;
        if (pendingTKO < 0.0f) {
            finishFight(whoDown == DOWN_OPPONENT, "Nocaute técnico (4 quedas)");
        }
        return;
    }
    if (whoDown == DOWN_NONE && roundTime <= 0.0f) {
        endRound();
        return;
    }

    updateHeartbeatAudio(dt);
}

// ============================================================================
//  Resolucao de impactos e eventos de combate
// ============================================================================
void Game::emitBlockedHitFeedback(const HitInfo& hitInfo, const HitResult& hitResult, bool attackerIsPlayer) {
    if (hitResult.perfectBlock) {
        Audio::play(SND_PARRY, 0.9f);
        addMessage(attackerIsPlayer ? "APARADO!" : "VOCÊ APAROU!", 0.4f, 0.8f, 1.0f, 0.9f, 1.0f);
        addPopup(hitInfo.point, "APARADO", 0.4f, 0.8f, 1.0f);
        if (!attackerIsPlayer) shake = 0.05f;
        hitStop = 0.05f;
    } else {
        Audio::play(SND_BLOCK, 0.8f, randf(0.9f, 1.1f));
        addPopup(hitInfo.point, "BLOQ", 0.7f, 0.7f, 0.8f);
        if (!attackerIsPlayer) shake = std::max(shake, 0.08f);
    }

    if (hitResult.guardBreak) {
        addMessage("GUARDA QUEBRADA!", 1.0f, 0.5f, 0.1f, 1.0f, 1.0f);
    }
    if (!attackerIsPlayer) {
        ai.observeMyResult(hitResult.type, OpponentAI::OUTCOME_BLOCKED);
    }
}

void Game::emitCleanHitFeedback(const Fighter& attacker,
                                int handIndex,
                                Fighter& defender,
                                const HitInfo& hitInfo,
                                const HitResult& hitResult,
                                bool attackerIsPlayer) {
    const SoundId impactSound = (hitResult.kind == HIT_HEAD) ? SND_PUNCH_HEAD : SND_PUNCH_BODY;
    Audio::play(impactSound, clampf(0.6f + hitResult.damage / 20.0f, 0.0f, 1.0f), randf(0.9f, 1.1f));

    char damageText[16];
    std::snprintf(damageText, sizeof damageText, "%d", static_cast<int>(std::round(hitResult.damage)));
    if (hitResult.critical) {
        addPopup(hitInfo.point, std::string(damageText) + "!", 1.0f, 0.85f, 0.1f);
        hitStop = 0.08f;
        flashTimer = 0.12f;
    } else {
        addPopup(hitInfo.point, damageText, 1.0f, 1.0f, 1.0f);
    }

    if (hitResult.kind == HIT_HEAD) {
        const Vec3 punchDir = normalize(attacker.hands[handIndex].end - attacker.hands[handIndex].start);
        spawnParticles(hitInfo.point, punchDir, 10, 0.75f, 0.85f, 1.0f);
    }

    crowdHype = std::min(1.0f, crowdHype + hitResult.damage / 40.0f);
    if (hitResult.damage > 9.5f) Audio::play(SND_CHEER, 0.4f);
    if (hitResult.counter) addMessage("CONTRA-ATAQUE!", 1.0f, 0.75f, 0.1f, 1.0f, 1.1f);
    if (hitResult.kind == HIT_BODY && hitResult.type == CORPO) {
        addPopup(hitInfo.point + Vec3(0.0f, -0.15f, 0.0f), "-FÔLEGO", 1.0f, 0.8f, 0.2f);
    }

    if (attackerIsPlayer) {
        if (hitResult.counter || defender.exposedTimer > 0.0f) ai.observePlayerCounter();
        ai.observeHitTaken(defender);
    } else {
        shake = std::max(shake, 0.25f + hitResult.damage / 35.0f);
        redFlash = std::max(redFlash, 0.45f + hitResult.damage / 45.0f);
        ai.observeMyResult(hitResult.type, OpponentAI::OUTCOME_LANDED);
    }
}

bool Game::resolveSingleHit(Fighter& attacker, int handIndex, Fighter& defender, bool attackerIsPlayer) {
    const HitInfo hitInfo = Combat::testPunch(attacker, handIndex, defender);
    if (hitInfo.kind == HIT_NONE) return false;

    const HitResult hitResult = Combat::applyHit(attacker, handIndex, defender, hitInfo);
    if (hitResult.kind == HIT_BLOCK) {
        emitBlockedHitFeedback(hitInfo, hitResult, attackerIsPlayer);
        return false;
    }

    if (hitResult.damage <= 0.001f) {
        Audio::play(SND_BLOCK, 0.4f, 0.75f);
        addPopup(hitInfo.point, "0", 0.6f, 0.6f, 0.6f);
        return false;
    }

    emitCleanHitFeedback(attacker, handIndex, defender, hitInfo, hitResult, attackerIsPlayer);
    if (defender.hp <= 0.0f) {
        onKnockdown(attackerIsPlayer ? DOWN_OPPONENT : DOWN_PLAYER);
        return true;
    }
    return false;
}

void Game::resolveHits(Fighter& attacker, Fighter& defender, bool attackerIsPlayer) {
    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        if (resolveSingleHit(attacker, handIndex, defender, attackerIsPlayer)) {
            return;
        }
    }
}

void Game::processEvents(Fighter& attacker, Fighter& defender, bool attackerIsPlayer) {
    for (const FighterEvent& event : attacker.events) {
        const PunchType punchType = attacker.hands[event.hand].type;
        switch (event.type) {
            case FighterEvent::LAUNCH: {
                const float pitch = (punchType == GANCHO) ? 0.85f : (punchType == UPPER ? 0.95f : 1.1f);
                Audio::play(SND_WHOOSH, attackerIsPlayer ? 0.35f : 0.5f, pitch);
                break;
            }
            case FighterEvent::WHIFF: {
                if (whoDown != DOWN_NONE) break;
                const bool dodged = Combat::applyWhiff(attacker, event.hand, defender);
                if (!attackerIsPlayer) {
                    if (dodged) addMessage("ESQUIVA!", 0.3f, 1.0f, 0.4f, 0.7f, 0.9f);
                    ai.observeMyResult(punchType, OpponentAI::OUTCOME_DODGED);
                }
                break;
            }
            case FighterEvent::FEINT_DONE:
                break;
        }
    }
    attacker.events.clear();
}

// ============================================================================
//  Knockdown e contagem
// ============================================================================
int Game::computeOpponentGetUpCount(const Fighter& downedOpponent) const {
    float standUpProbability = 0.95f;
    if (downedOpponent.knockdowns == 1) {
        standUpProbability = (oppIndex == 0) ? 0.88f : clampf(0.95f + oppIndex * 0.012f, 0.95f, 0.99f);
    } else if (downedOpponent.knockdowns == 2) {
        standUpProbability = clampf(0.60f + downedOpponent.resistencia * 0.035f, 0.65f, 0.92f);
    } else {
        standUpProbability = clampf(0.25f + downedOpponent.resistencia * 0.045f, 0.35f, 0.72f);
    }

    const int earliestCount = std::min(8, 3 + downedOpponent.knockdowns);
    return chance(standUpProbability) ? randi(earliestCount, 8) : 99;
}

void Game::onKnockdown(int downedFighterId) {
    Fighter& downed = (downedFighterId == DOWN_PLAYER) ? player : opp;
    Fighter& standing = (downedFighterId == DOWN_PLAYER) ? opp : player;

    downed.hp = 0.0f;
    downed.status = ST_DOWN;
    downed.knockdowns++;
    downed.fury = 0.0f;
    downed.furyTimer = 0.0f;

    whoDown = downedFighterId;
    count = 0;
    countTimer = 1.3f;
    mash = 0.0f;

    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        if (standing.hands[handIndex].busy()) standing.beginRetract(handIndex);
        if (downed.hands[handIndex].busy()) downed.beginRetract(handIndex);
    }
    standing.setGuard(GUARD_NONE);
    standing.leanTarget = 0.0f;
    standing.duckTarget = 0.0f;
    standing.events.clear();
    downed.events.clear();

    Audio::play(SND_KO, 1.0f);
    Audio::play(SND_CHEER, 1.0f);
    crowdHype = 1.0f;
    hitStop = 0.18f;
    whiteFlash = 0.6f;
    addMessage("KNOCKDOWN!", 1.0f, 0.3f, 0.2f, 1.6f, 1.6f);

    if (downed.knockdowns >= MAX_KNOCKDOWNS) {
        pendingTKO = 2.5f;
        addMessage("NOCAUTE TÉCNICO!", 1.0f, 0.8f, 0.2f, 2.5f, 1.3f);
        return;
    }

    if (downedFighterId == DOWN_OPPONENT) {
        getUpAt = computeOpponentGetUpCount(downed);
    }
}

void Game::standUpFighter(Fighter& fighter) {
    fighter.status = ST_ACTIVE;
    fighter.hp = fighter.maxHp * std::max(0.22f, 0.50f - 0.10f * (fighter.knockdowns - 1));
    fighter.stamina = fighter.maxStamina * 0.65f;
    fighter.exhausted = false;
    fighter.stunTimer = 0.4f;
    whoDown = DOWN_NONE;
    Audio::play(SND_CHEER, 0.7f);
}

void Game::applyKnockdownRecoveryClick() {
    const float mashIncrement = (player.knockdowns == 1) ? 0.090f
                              : (player.knockdowns == 2) ? 0.035f
                              : 0.020f;
    mash += mashIncrement;
    Audio::play(SND_STEP, 0.3f, 1.4f);
}

void Game::updateKnockdown(float dt) {
    if (pendingTKO >= 0.0f) return;

    countTimer -= dt;
    if (countTimer <= 0.0f) {
        count++;
        countTimer = 1.0f;
        Audio::play(SND_COUNT, 0.9f);
        addMessage(std::to_string(count), 1.0f, 1.0f, 1.0f, 0.9f, 2.2f);
        if (count >= 10) {
            addMessage("NOCAUTE!", 1.0f, 0.2f, 0.2f, 2.0f, 1.8f);
            finishFight(whoDown == DOWN_OPPONENT, "Nocaute");
            return;
        }
    }

    if (whoDown == DOWN_OPPONENT && count >= getUpAt) {
        standUpFighter(opp);
        ai.reset();
        addMessage(opp.name + " LEVANTOU!", 1.0f, 0.6f, 0.3f, 1.2f, 0.9f);
        return;
    }

    if (whoDown == DOWN_PLAYER) {
        const float decayRate = (player.knockdowns == 1) ? 0.030f
                              : (player.knockdowns == 2 ? 0.045f : 0.058f);
        mash = std::max(0.0f, mash - dt * decayRate);
        if (mash >= 1.0f) {
            standUpFighter(player);
            addMessage("DE PÉ! CONTINUE!", 0.3f, 1.0f, 0.4f, 1.2f, 1.1f);
        }
    }
}

// ============================================================================
//  Treino tatico (manoplas, esquiva, bloqueio, aparar e contra-ataque)
// ============================================================================
void Game::startTraining() {
    trainTime = 0.0f;
    trainScore = 0.0f;
    trainHits = trainCombo = trainBest = 0;
    trainDodges = trainBlocks = trainParries = trainCounters = trainDefCalls = 0;
    trainStarted = false;
    curDrill = DRILL_NONE;
    drillSeq = 0;
    mittIsCounter = false;
    popups.clear();
    particles.clear();
    messages.clear();

    player = Fighter();
    player.name = "Você";
    player.isPlayer = true;
    player.base = Vec3(0.0f, 0.0f, 0.0f);
    player.facing = -1.0f;
    player.setupStats(6.0f, 6.0f, 6.0f);
    player.resetForFight();
    punchBuffer[0] = punchBuffer[1] = 0.0f;

    opp = Fighter();
    opp.name = "Treinador";
    opp.isPlayer = false;
    opp.base = Vec3(0.0f, 0.0f, -1.2f);
    opp.facing = 1.0f;
    opp.bulk = 1.15f;
    opp.setupStats(4.0f, 4.0f, 5.0f);
    opp.useMitts = true;
    opp.mittTarget[0] = opp.local(0.18f, 1.3f, 0.25f);
    opp.mittTarget[1] = opp.local(-0.18f, 1.3f, 0.25f);
    opp.resetForFight();

    mittTarget = -1;
    mittCooldown = 0.7f;
    mittWindow = 1.7f;
    mittCalls = 0;
    coachSwinging = false;
    changeState(GS_TRAIN);
}

void Game::startCoachDrill() {
    curDrill = (drillSeq < NUM_DRILLS) ? static_cast<DefDrill>(drillSeq)
                                       : static_cast<DefDrill>(randi(0, NUM_DRILLS - 1));
    drillSeq++;
    trainDefCalls++;

    switch (curDrill) {
        case DRILL_BLOCK_HIGH: coachPunch = chance(0.55f) ? RETO : GANCHO; break;
        case DRILL_SLIP:       coachPunch = chance(0.75f) ? UPPER : RETO;  break;
        case DRILL_BLOCK_LOW:  coachPunch = CORPO;                         break;
        case DRILL_DUCK:       coachPunch = chance(0.70f) ? GANCHO : RETO; break;
        case DRILL_PARRY:      coachPunch = RETO;                          break;
        default:               coachPunch = RETO;                          break;
    }

    coachHand = randi(0, 1);
    coachSwinging = true;
    mittTarget = -1;
    mittIsCounter = false;
    opp.useMitts = false;

    const float didacticWindup = std::max(0.68f, 0.96f - std::min(8, drillSeq - 1) * 0.032f);
    opp.startPunch(coachHand, coachPunch, didacticWindup);
    Audio::play(SND_UI, 0.55f, 0.85f);
}

void Game::spawnCounterMitt() {
    coachSwinging = false;
    curDrill = DRILL_NONE;
    opp.useMitts = true;
    mittTarget = (player.lean < -0.2f) ? 0 : (player.lean > 0.2f ? 1 : randi(0, 1));
    mittIsCounter = true;
    mittTimer = 1.25f;
    player.counterTimer = 1.25f;
    setMittPose();
    Audio::play(SND_UI, 0.6f, 1.3f);
}

void Game::updateTraining(float dt) {
    if (!trainStarted && stateTimer >= 3.0f) {
        trainStarted = true;
        Audio::play(SND_BELL, 0.6f);
        addMessage("VAI!", 0.3f, 1.0f, 0.4f, 0.8f, 1.6f);
    }
    if (trainStarted) {
        trainTime += dt;
        if (trainTime >= TRAIN_LEN) {
            finishTraining();
            return;
        }
    }
    updateMitts(dt);
}

void Game::setMittPose() {
    if (!opp.useMitts) return;
    opp.mittTarget[0] = opp.local(0.18f, 1.32f, 0.25f);
    opp.mittTarget[1] = opp.local(-0.18f, 1.32f, 0.25f);
    if (mittTarget >= 0 && mittTarget < NUM_MITT_TARGETS) {
        opp.mittTarget[MITT_SPECS[mittTarget].holdingCoachHand] = MITT_SPECS[mittTarget].worldPos;
    }
}

void Game::updateIdleMittSchedule(float dt) {
    if (mittTarget < 0) {
        mittCooldown -= dt;
        if (mittCooldown > 0.0f || !trainStarted) return;

        mittCalls++;
        const bool shouldRunDefenseDrill = (trainFocus == TF_DEFENSE) ||
                                           (trainFocus == TF_COMPLETE && (mittCalls % 3 == 0));
        if (shouldRunDefenseDrill) {
            startCoachDrill();
        } else {
            mittTarget = randi(0, NUM_MITT_TARGETS - 1);
            mittIsCounter = false;
            mittTimer = mittWindow;
            Audio::play(SND_UI, 0.5f);
        }
        return;
    }

    mittTimer -= dt;
    if (mittTimer > 0.0f) return;

    if (!mittIsCounter) {
        trainCombo = 0;
        addPopup(mittPosition(mittTarget), "TEMPO ESGOTADO!", 1.0f, 0.4f, 0.3f);
    } else {
        addPopup(mittPosition(mittTarget), "PERDEU A JANELA!", 1.0f, 0.7f, 0.3f);
    }
    mittTarget = -1;
    mittIsCounter = false;
    mittCooldown = 0.45f;
}

std::string Game::diagnoseFailedDrillDefense() const {
    if (coachPunch == UPPER && player.duck > 0.3f) {
        return "UPPERCUT ACERTA QUEM ABAIXA! INCLINE COM [A] OU [D]!";
    }
    if (coachPunch == CORPO && player.guardMode == GUARD_HIGH) {
        return "GUARDA ALTA NÃO PROTEGE O CORPO! USE [ESPAÇO + S]!";
    }
    if (coachPunch == CORPO && (std::fabs(player.lean) > 0.3f || player.duck > 0.3f)) {
        return "ESQUIVA NÃO EVITA GOLPE NO CORPO! USE [ESPAÇO + S]!";
    }
    if (coachPunch != CORPO && player.guardMode == GUARD_LOW) {
        return "GUARDA BAIXA EXPÕE A CABEÇA! SOLTE O [S]!";
    }
    return std::string("ATINGIDO! ") + drillCommand(curDrill);
}

bool Game::resolveCoachDrillContacts() {
    bool openCounterPad = false;
    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        const HitInfo hitInfo = Combat::testPunch(opp, handIndex, player);
        if (hitInfo.kind == HIT_NONE) continue;

        opp.hands[handIndex].resolved = true;
        opp.hands[handIndex].pos = hitInfo.point;
        opp.beginRetract(handIndex);

        if (hitInfo.kind != HIT_BLOCK) {
            trainScore = std::max(0.0f, trainScore - 10.0f);
            trainCombo = 0;
            shake = 0.18f;
            redFlash = 0.32f;
            Audio::play(SND_MITT, 0.9f, 0.7f);
            addMessage(diagnoseFailedDrillDefense(), 1.0f, 0.35f, 0.3f, 1.35f, 0.72f);
            continue;
        }

        trainBlocks++;
        const bool isParry = player.guardRaisedTime < 0.22f;
        if (isParry) {
            trainParries++;
            const float points = 35.0f + trainCombo * 2.0f;
            trainScore += points;
            trainCombo++;
            trainBest = std::max(trainBest, trainCombo);
            Audio::play(SND_PARRY, 0.95f);
            hitStop = 0.05f;
            addPopup(hitInfo.point, "APAROU PERFEITO! +" + std::to_string(static_cast<int>(points)), 0.35f, 0.9f, 1.0f);
            addMessage("APAROU! CONTRA-ATAQUE!", 0.4f, 0.9f, 1.0f, 0.85f, 0.95f);
            openCounterPad = (trainFocus != TF_DEFENSE || chance(0.65f));
            continue;
        }

        const bool drillAskedForBlock = (curDrill == DRILL_BLOCK_HIGH || curDrill == DRILL_BLOCK_LOW);
        const float points = drillAskedForBlock ? (25.0f + trainCombo * 2.0f) : 14.0f;
        trainScore += points;
        if (drillAskedForBlock || curDrill == DRILL_PARRY) {
            trainCombo++;
            trainBest = std::max(trainBest, trainCombo);
        }
        Audio::play(SND_BLOCK, 0.8f);

        if (drillAskedForBlock) {
            const char* prefix = (curDrill == DRILL_BLOCK_LOW) ? "GUARDA BAIXA! +" : "GUARDA ALTA! +";
            addPopup(hitInfo.point, std::string(prefix) + std::to_string(static_cast<int>(points)), 0.5f, 0.95f, 1.0f);
        } else if (curDrill == DRILL_PARRY) {
            addPopup(hitInfo.point, "BLOQUEOU +" + std::to_string(static_cast<int>(points)), 0.8f, 0.85f, 1.0f);
            addMessage("APERTE ESPAÇO MAIS PERTO DO IMPACTO P/ APARAR!", 1.0f, 0.85f, 0.25f, 1.1f, 0.7f);
        } else {
            addPopup(hitInfo.point, "BLOQUEOU +" + std::to_string(static_cast<int>(points)), 0.8f, 0.85f, 1.0f);
            addMessage("BOM BLOQUEIO! TENTE ESQUIVAR NESTE EXERCÍCIO!", 1.0f, 0.85f, 0.25f, 1.0f, 0.7f);
        }
    }
    return openCounterPad;
}

void Game::updateActiveCoachDrill() {
    bool openCounterPad = resolveCoachDrillContacts();

    opp.finishExtends();
    for (const FighterEvent& event : opp.events) {
        if (event.type != FighterEvent::WHIFF) continue;

        const bool slipped = std::fabs(player.lean) > 0.32f;
        const bool ducked = player.duck > 0.32f;
        const bool matchedRequestedDodge = (curDrill == DRILL_SLIP && slipped) || (curDrill == DRILL_DUCK && ducked);

        trainDodges++;
        trainCombo++;
        trainBest = std::max(trainBest, trainCombo);

        const float points = (matchedRequestedDodge ? 25.0f : 18.0f) + trainCombo * 2.0f;
        trainScore += points;
        Audio::play(SND_WHOOSH, 0.5f, 1.25f);

        if (matchedRequestedDodge) {
            const char* label = slipped ? "ESQUIVA LATERAL! +" : "ESQUIVA ABAIXANDO! +";
            addMessage(std::string(label) + std::to_string(static_cast<int>(points)), 0.3f, 1.0f, 0.45f, 0.9f, 0.95f);
        } else {
            addMessage("ESQUIVOU! +" + std::to_string(static_cast<int>(points)), 0.4f, 0.95f, 0.5f, 0.85f, 0.9f);
        }
        openCounterPad = true;
    }
    opp.events.clear();

    if (openCounterPad) {
        opp.hands[0].phase = HAND_IDLE;
        opp.hands[1].phase = HAND_IDLE;
        spawnCounterMitt();
    } else if (!opp.hands[0].busy() && !opp.hands[1].busy()) {
        coachSwinging = false;
        curDrill = DRILL_NONE;
        opp.useMitts = true;
        mittCooldown = 0.55f;
    }
}

void Game::resolvePlayerMittStrikes() {
    if (mittTarget < 0) return;

    const MittTargetSpec& spec = MITT_SPECS[mittTarget];
    for (int handIndex = 0; handIndex < 2; ++handIndex) {
        Hand& hand = player.hands[handIndex];
        if (hand.phase != HAND_EXTEND || hand.resolved) continue;

        const float hitParam = Collision::sweptSphere(hand.prevPos, hand.pos, GLOVE_R, spec.worldPos, 0.14f);
        if (hitParam < 0.0f) continue;

        hand.resolved = true;
        hand.pos = lerp(hand.prevPos, hand.pos, hitParam);
        player.beginRetract(handIndex);

        if (player.cannotDealDamage(handIndex)) {
            addPopup(spec.worldPos, "SEM FÔLEGO!", 0.7f, 0.5f, 0.4f);
            return;
        }

        if (mittIsCounter) {
            const float points = 30.0f + trainCombo * 2.0f;
            if (trainStarted) {
                trainScore += points;
                trainHits++;
                trainCounters++;
                trainCombo++;
                trainBest = std::max(trainBest, trainCombo);
            }
            Audio::play(SND_MITT, 1.0f, 1.25f);
            addPopup(spec.worldPos, "CONTRA-ATAQUE! +" + std::to_string(static_cast<int>(points)), 1.0f, 0.85f, 0.15f);
            player.counterTimer = 0.0f;
        } else {
            const bool matchingTechnique = (hand.type == spec.expectedPunch) &&
                                           (spec.expectedPlayerHand < 0 || spec.expectedPlayerHand == handIndex);
            const float points = 10.0f + (matchingTechnique ? 12.0f : 0.0f) + trainCombo * 2.0f;
            if (trainStarted) {
                trainScore += points;
                trainHits++;
                trainCombo++;
                trainBest = std::max(trainBest, trainCombo);
            }
            Audio::play(SND_MITT, 0.9f, matchingTechnique ? 1.15f : 0.95f);
            const std::string popupPrefix = matchingTechnique ? "PERFEITO +" : "ACERTOU +";
            addPopup(spec.worldPos, popupPrefix + std::to_string(static_cast<int>(points)),
                     matchingTechnique ? 0.3f : 1.0f, 1.0f, matchingTechnique ? 0.4f : 1.0f);
        }

        mittTarget = -1;
        mittIsCounter = false;
        mittCooldown = randf(0.25f, 0.50f);
        mittWindow = std::max(0.85f, mittWindow - 0.03f);
        return;
    }
}

void Game::updateMitts(float dt) {
    updatePlayerInput(dt);
    const Vec3 aimTarget = (mittTarget >= 0) ? mittPosition(mittTarget) : opp.headPos();
    tryBufferedPunches();
    player.update(dt, aimTarget, aimTarget);
    opp.update(dt, player.headPos(), player.torsoPos());

    if (coachSwinging) {
        updateActiveCoachDrill();
    } else {
        updateIdleMittSchedule(dt);
    }
    setMittPose();

    resolvePlayerMittStrikes();
    player.finishExtends();
    player.events.clear();
}

void Game::finishTraining() {
    const int successfulDefenses = trainBlocks + trainDodges;
    char summary[256];
    std::snprintf(summary, sizeof summary,
                  "Pontos: %.0f      Melhor combo: %d\n"
                  "Manoplas: %d      Contra-ataques: %d\n"
                  "Defesas certas: %d / %d\n"
                  "Esquivas: %d   Bloqueios: %d   Aparadas: %d",
                  trainScore, trainBest,
                  trainHits, trainCounters,
                  successfulDefenses, trainDefCalls,
                  trainDodges, trainBlocks, trainParries);
    trainResultText = summary;
    Audio::play(SND_BELL, 0.6f);
    changeState(GS_TRAIN_RESULT);
}

// ============================================================================
//  Persistencia e controle de opcoes de volume
// ============================================================================
void Game::saveOptions() {
    std::ofstream file(OPTIONS_FILE);
    for (int i = 0; i < NUM_VOL; ++i) {
        file << static_cast<int>(std::lround(Audio::volume(static_cast<VolumeChannel>(i)) * 10.0f)) << ' ';
    }
}

void Game::loadOptions() {
    std::ifstream file(OPTIONS_FILE);
    int savedSteps[NUM_VOL];
    for (int i = 0; i < NUM_VOL; ++i) {
        if (!(file >> savedSteps[i])) return;
    }
    for (int i = 0; i < NUM_VOL; ++i) {
        Audio::setVolume(static_cast<VolumeChannel>(i), clampf(savedSteps[i] / 10.0f, 0.0f, 1.0f));
    }
}

bool Game::handleVolumeOptionsInput(unsigned char key, int rowCount) {
    if (key == 'w') {
        optSel = (optSel + rowCount - 1) % rowCount;
        Audio::play(SND_UI, 0.4f);
        return true;
    }
    if (key == 's') {
        optSel = (optSel + 1) % rowCount;
        Audio::play(SND_UI, 0.4f);
        return true;
    }
    if ((key == 'a' || key == 'd') && optSel < NUM_VOL) {
        const VolumeChannel channel = static_cast<VolumeChannel>(optSel);
        const float nextVol = Audio::volume(channel) + (key == 'd' ? 0.1f : -0.1f);
        Audio::setVolume(channel, std::lround(clampf(nextVol, 0.0f, 1.0f) * 10.0f) / 10.0f);
        saveOptions();
        Audio::play(channel == VOL_TORCIDA ? SND_CHEER : SND_PUNCH_HEAD, channel == VOL_TORCIDA ? 0.5f : 0.6f);
        return true;
    }
    return false;
}

// ============================================================================
//  Camera
// ============================================================================
void Game::updateOrbitCamera(float orbitAngle, float radius, float height, const Vec3& lookTarget) {
    cam.eye = Vec3(std::sin(orbitAngle) * radius, height, -0.6f + std::cos(orbitAngle) * radius);
    cam.target = lookTarget;
    cam.up = Vec3(0.0f, 1.0f, 0.0f);
}

void Game::updatePrefightCamera() {
    const float progress = clampf(stateTimer / PREFIGHT_INTRO_DURATION, 0.0f, 1.0f);
    const float smoothT = easeInOut(progress);
    const float angle = lerpf(1.1f, -0.38f, smoothT);
    const float radius = lerpf(2.6f, 1.55f, smoothT);

    cam.eye = opp.base + Vec3(std::sin(angle) * radius, 1.55f + 0.35f * (1.0f - progress), std::cos(angle) * radius);
    cam.target = opp.headPos() - Vec3(0.0f, 0.1f, 0.0f);
    cam.up = Vec3(0.0f, 1.0f, 0.0f);
}

void Game::updateFirstPersonCamera() {
    Vec3 eye = player.headPos() + Vec3(0.0f, 0.03f, 0.08f);
    Vec3 target(
        eye.x * 0.65f,
        1.50f - player.duck * 0.30f - player.punchDip() * 0.35f + player.snap.y * 0.6f,
        -1.2f
    );

    const float headRoll = player.lean * 0.14f;
    Vec3 up(std::sin(headRoll), std::cos(headRoll), 0.0f);

    const float knockdownBlend = easeInOut(player.downAnim);
    if (knockdownBlend > 0.001f) {
        eye = lerp(eye, Vec3(0.25f, 0.32f, 0.4f), knockdownBlend);
        target = lerp(target, Vec3(-0.3f, 3.5f, -2.0f), knockdownBlend);
        up = normalize(lerp(up, Vec3(0.5f, 0.2f, -1.0f), knockdownBlend));
    }

    const Vec3 shakeJitter = (shake > 0.001f)
        ? Vec3(randf(-1.0f, 1.0f), randf(-1.0f, 1.0f), randf(-0.3f, 0.3f))
        : Vec3();
    cam.eye = eye + shakeJitter * (shake * 0.05f);
    cam.target = target + shakeJitter * (shake * 0.08f);
    cam.up = up;
}

void Game::updateCamera(float dt) {
    float targetFov = 62.0f;

    switch (state) {
        case GS_MENU:
        case GS_HELP:
        case GS_SELECT:
        case GS_OPTIONS:
            updateOrbitCamera(gameTime * 0.15f, 5.5f, 2.6f, Vec3(0.0f, 1.2f, -0.6f));
            break;

        case GS_TRAIN_RESULT:
            updateOrbitCamera(gameTime * 0.10f + 1.0f, 4.0f, 2.2f, Vec3(0.0f, 1.4f, -0.8f));
            break;

        case GS_PREFIGHT:
            updatePrefightCamera();
            targetFov = 55.0f;
            break;

        case GS_ROUNDBREAK:
        case GS_RESULT:
            updateOrbitCamera(0.6f + gameTime * 0.08f, 2.8f, 1.9f, Vec3(opp.base.x, 1.2f, -0.9f));
            break;

        case GS_FIGHT:
        case GS_TRAIN:
            updateFirstPersonCamera();
            targetFov = (player.furyTimer > 0.0f) ? 78.0f : 68.0f;
            break;
    }

    cam.fov = (std::fabs(cam.fov - targetFov) < 1e-4f) ? targetFov : approach(cam.fov, targetFov, 5.0f, dt);
}

// ============================================================================
//  Roteamento de entrada (teclado e mouse)
// ============================================================================
void Game::handleMainMenuInput(unsigned char key, bool isConfirm) {
    if (key == 'w') {
        menuSel = (menuSel + MAIN_MENU_ITEM_COUNT - 1) % MAIN_MENU_ITEM_COUNT;
        Audio::play(SND_UI, 0.4f);
        return;
    }
    if (key == 's') {
        menuSel = (menuSel + 1) % MAIN_MENU_ITEM_COUNT;
        Audio::play(SND_UI, 0.4f);
        return;
    }
    if (!isConfirm) return;

    Audio::play(SND_UI, 0.7f);
    switch (menuSel) {
        case 0: changeState(GS_SELECT); break;
        case 1: startTraining();        break;
        case 2: changeState(GS_HELP);   break;
        case 3: optSel = 0; changeState(GS_OPTIONS); break;
        case 4: Audio::shutdown(); std::exit(0);
    }
}

void Game::handleOpponentSelectInput(unsigned char key, bool isConfirm) {
    if (key == 'a') {
        selectSel = (selectSel + numOpponents() - 1) % numOpponents();
        oppIndex = selectSel;
        Audio::play(SND_UI, 0.4f);
    } else if (key == 'd') {
        selectSel = (selectSel + 1) % numOpponents();
        oppIndex = selectSel;
        Audio::play(SND_UI, 0.4f);
    } else if (isConfirm) {
        startFight(selectSel);
    } else if (key == 27) {
        changeState(GS_MENU);
    }
}

void Game::handlePausedGameplayInput(unsigned char key) {
    if (handleVolumeOptionsInput(key, NUM_VOL)) return;
    if (key == 27 || key == 'p') {
        paused = false;
    } else if (key == 'q') {
        changeState(state == GS_FIGHT ? GS_SELECT : GS_MENU);
    }
}

void Game::handleActiveGameplayInput(unsigned char key) {
    if (key == 27 || key == 'p') {
        paused = true;
        optSel = 0;
        return;
    }
    if (key == 'h') {
        hints = !hints;
        return;
    }
    if (key == 9 && state == GS_TRAIN) { // TAB alterna foco do treino
        trainFocus = static_cast<TrainFocus>((trainFocus + 1) % NUM_TRAIN_FOCUS);
        if (!coachSwinging) {
            mittTarget = -1;
            mittIsCounter = false;
            mittCooldown = 0.25f;
        }
        Audio::play(SND_UI, 0.6f);
        addMessage(std::string("TREINO: ") + trainFocusName(trainFocus), 0.35f, 0.85f, 1.0f, 1.0f, 0.8f);
        return;
    }
    if (key == 'j' || key == 'l') {
        const int handIndex = (key == 'j') ? 0 : 1;
        if (state == GS_FIGHT && whoDown == DOWN_PLAYER) {
            applyKnockdownRecoveryClick();
        } else {
            requestPunch(handIndex);
        }
        return;
    }
    if (key == 'f' && state == GS_FIGHT && player.fury >= 100.0f && player.canAct()) {
        player.fury = 0.0f;
        player.furyTimer = 4.0f;
        addMessage("FÚRIA!", 1.0f, 0.2f, 0.1f, 1.2f, 1.6f);
        Audio::play(SND_HEART, 1.0f, 0.8f);
        Audio::play(SND_CHEER, 0.6f);
    }
}

void Game::keyDown(unsigned char key) {
    if (key >= 'A' && key <= 'Z') {
        key = static_cast<unsigned char>(std::tolower(key));
    }
    keys[key] = true;

    if (key == 'm') {
        Audio::toggleMute();
        return;
    }
    const bool isConfirm = (key == 13 || key == ' ');

    switch (state) {
        case GS_MENU:
            handleMainMenuInput(key, isConfirm);
            break;
        case GS_HELP:
            if (isConfirm || key == 27) changeState(GS_MENU);
            break;
        case GS_OPTIONS:
            if (handleVolumeOptionsInput(key, NUM_VOL + 1)) break;
            if (key == 27 || (isConfirm && optSel == NUM_VOL)) {
                Audio::play(SND_UI, 0.7f);
                changeState(GS_MENU);
            }
            break;
        case GS_SELECT:
            handleOpponentSelectInput(key, isConfirm);
            break;
        case GS_PREFIGHT:
            if (isConfirm) startRound();
            break;
        case GS_FIGHT:
        case GS_TRAIN:
            if (paused) handlePausedGameplayInput(key);
            else handleActiveGameplayInput(key);
            break;
        case GS_ROUNDBREAK:
            if (isConfirm) { round++; startRound(); }
            break;
        case GS_RESULT:
            if (isConfirm && stateTimer > 1.0f) changeState(GS_SELECT);
            break;
        case GS_TRAIN_RESULT:
            if (key == 'r') startTraining();
            else if (isConfirm || key == 27) changeState(GS_MENU);
            break;
    }
}

void Game::keyUp(unsigned char key) {
    if (key >= 'A' && key <= 'Z') {
        key = static_cast<unsigned char>(std::tolower(key));
    }
    keys[key] = false;
}

void Game::specialDown(int specialKey) {
    switch (specialKey) {
        case GLUT_KEY_F1: showDebug = !showDebug; break;
        case GLUT_KEY_F2: shadows = !shadows;     break;
        case GLUT_KEY_F3: fog = !fog;             break;
        case GLUT_KEY_F4: smooth = !smooth;       break;
        case GLUT_KEY_F5: Textures::enabled = !Textures::enabled; break;
        case GLUT_KEY_F6: lighting = !lighting;   break;
        case GLUT_KEY_F7: wire = !wire;           break;
        case GLUT_KEY_F8: cones = !cones;         break;
        case GLUT_KEY_F9: ps1 = !ps1;             break;

        case GLUT_KEY_UP:
            if (state == GS_MENU || state == GS_OPTIONS || paused) { keyDown('w'); keyUp('w'); }
            break;
        case GLUT_KEY_DOWN:
            if (state == GS_MENU || state == GS_OPTIONS || paused) { keyDown('s'); keyUp('s'); }
            break;
        case GLUT_KEY_LEFT:
            if (state == GS_SELECT || state == GS_OPTIONS || paused) { keyDown('a'); keyUp('a'); }
            break;
        case GLUT_KEY_RIGHT:
            if (state == GS_SELECT || state == GS_OPTIONS || paused) { keyDown('d'); keyUp('d'); }
            break;
    }
}

void Game::mouseButton(int button, bool isPressed) {
    if (!isPressed) return;
    if (button == GLUT_LEFT_BUTTON)  { keyDown('j'); keyUp('j'); }
    if (button == GLUT_RIGHT_BUTTON) { keyDown('l'); keyUp('l'); }
}
