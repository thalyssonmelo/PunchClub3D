// ============================================================================
//  Game.cpp - Logica do jogo: estados, luta estrategica e treino com manoplas
// ============================================================================
#include "Game.h"
#include "Audio.h"
#include "Collision.h"
#include "Textures.h"
#include "GLInclude.h"
#include <cstdio>
#include <cctype>
#include <fstream>

Game game;

static const char* OPTIONS_FILE = "punchclub3d_opcoes.txt";

// ============================================================================
//  DADOS: adversarios e aparencias
// ============================================================================
static std::vector<OpponentDef> buildOpponents() {
    std::vector<OpponentDef> v;
    auto add = [&](const char* n, const char* nick, const char* d, float f, float a, float r, float track) -> OpponentDef& {
        OpponentDef o{};
        o.name = n; o.nick = nick; o.desc = d;
        o.forca = f; o.agilidade = a; o.resistencia = r; o.tracking = track;
        v.push_back(o);
        return v.back();
    };
    auto look = [](Appearance& L, float sr, float sg, float sb, float hr, float hg, float hb,
                   float gr, float gg, float gb, float cr, float cg, float cb, int style, bool beard, float bulk) {
        L.skin[0] = sr; L.skin[1] = sg; L.skin[2] = sb;
        L.shorts[0] = hr; L.shorts[1] = hg; L.shorts[2] = hb;
        L.gloves[0] = gr; L.gloves[1] = gg; L.gloves[2] = gb;
        L.hair[0] = cr; L.hair[1] = cg; L.hair[2] = cb;
        L.hairStyle = style; L.beard = beard; L.bulk = bulk; L.mitts = false;
    };

    {   OpponentDef& o = add("Zé Pancada", "O Cadenciado", "Golpes pesados e cadenciados. Mantém guarda firme contra ataques diretos.", 3.8f, 3.0f, 4.8f, 0.05f);
        o.p.aggression = 0.44f; o.p.defense = 0.54f; o.p.counter = 0.20f; o.p.reaction = 0.24f; o.p.telegraph = 0.56f;
        o.p.combo = 0.20f; o.p.learning = 0.15f; o.p.feint = 0.05f; o.p.readSkill = 0.64f;
        float pr[4] = { 1.4f, 1.1f, 0.7f, 0.7f }; std::copy(pr, pr + 4, o.p.prefer);
        look(o.look, 0.85f, 0.64f, 0.50f, 0.45f, 0.45f, 0.50f, 0.45f, 0.25f, 0.12f, 0.2f, 0.15f, 0.1f, 0, true, 1.12f); }
    {   OpponentDef& o = add("Rita Furacão", "A Agressiva", "Pressiona com combinações variadas, esquivas rápidas e boa leitura.", 4.8f, 5.8f, 5.2f, 0.08f);
        o.p.aggression = 0.76f; o.p.defense = 0.66f; o.p.counter = 0.36f; o.p.reaction = 0.18f; o.p.telegraph = 0.46f;
        o.p.combo = 0.52f; o.p.learning = 0.30f; o.p.feint = 0.12f; o.p.readSkill = 0.74f;
        float pr[4] = { 1.4f, 1.2f, 0.7f, 0.9f }; std::copy(pr, pr + 4, o.p.prefer);
        look(o.look, 0.75f, 0.52f, 0.38f, 0.80f, 0.12f, 0.12f, 0.92f, 0.92f, 0.92f, 0.15f, 0.08f, 0.05f, 3, false, 0.9f); }
    {   OpponentDef& o = add("Muralha Souza", "O Tanque", "Guarda inteligente alta e baixa, altíssima resistência e golpes no corpo.", 6.2f, 3.8f, 8.5f, 0.10f);
        o.p.aggression = 0.42f; o.p.defense = 0.86f; o.p.counter = 0.30f; o.p.reaction = 0.16f; o.p.telegraph = 0.50f;
        o.p.combo = 0.30f; o.p.learning = 0.45f; o.p.feint = 0.12f; o.p.readSkill = 0.82f;
        float pr[4] = { 0.8f, 1.0f, 0.9f, 1.6f }; std::copy(pr, pr + 4, o.p.prefer);
        look(o.look, 0.55f, 0.38f, 0.27f, 0.10f, 0.55f, 0.20f, 0.08f, 0.08f, 0.08f, 0.08f, 0.06f, 0.05f, 1, true, 1.25f); }
    {   OpponentDef& o = add("Kenji Sato", "O Contra-Atacante", "Mestre nas esquivas e bloqueios perfeitos. Faz fintas e pune erros.", 5.6f, 7.6f, 6.5f, 0.16f);
        o.p.aggression = 0.50f; o.p.defense = 0.84f; o.p.counter = 0.88f; o.p.reaction = 0.13f; o.p.telegraph = 0.42f;
        o.p.combo = 0.42f; o.p.learning = 0.70f; o.p.feint = 0.30f; o.p.readSkill = 0.88f;
        float pr[4] = { 1.2f, 1.1f, 1.0f, 0.8f }; std::copy(pr, pr + 4, o.p.prefer);
        look(o.look, 0.93f, 0.78f, 0.62f, 0.12f, 0.25f, 0.75f, 0.15f, 0.30f, 0.80f, 0.05f, 0.05f, 0.06f, 1, false, 0.95f); }
    {   OpponentDef& o = add("Diabo Loiro", "O Campeão", "Adapta guarda e esquivas aos seus padrões durante a luta com precisão letal.", 7.5f, 7.8f, 8.2f, 0.22f);
        o.p.aggression = 0.68f; o.p.defense = 0.90f; o.p.counter = 0.72f; o.p.reaction = 0.11f; o.p.telegraph = 0.38f;
        o.p.combo = 0.55f; o.p.learning = 1.0f; o.p.feint = 0.38f; o.p.readSkill = 0.93f;
        float pr[4] = { 1.0f, 1.0f, 1.0f, 1.0f }; std::copy(pr, pr + 4, o.p.prefer);
        look(o.look, 0.90f, 0.72f, 0.60f, 0.85f, 0.65f, 0.10f, 0.80f, 0.05f, 0.05f, 0.95f, 0.85f, 0.40f, 2, false, 1.05f); }
    return v;
}
static std::vector<OpponentDef>& opponents() { static std::vector<OpponentDef> v = buildOpponents(); return v; }

int Game::numOpponents() { return (int)opponents().size(); }
const OpponentDef& Game::opponentDef(int i) { return opponents()[std::max(0, std::min(i, numOpponents() - 1))]; }

const Appearance& Game::playerLook() {
    static Appearance a = { { 0.85f, 0.66f, 0.52f }, { 0.1f, 0.1f, 0.3f }, { 0.75f, 0.06f, 0.06f }, { 0.1f, 0.1f, 0.1f }, 1, false, 1.0f, false };
    return a;
}
const Appearance& Game::coachLook() {
    static Appearance a = { { 0.45f, 0.30f, 0.20f }, { 0.3f, 0.3f, 0.32f }, { 0.22f, 0.20f, 0.22f }, { 0.8f, 0.1f, 0.1f }, 4, true, 1.15f, true };
    return a;
}
const Appearance& Game::oppLook() const {
    if (state == GS_TRAIN) return coachLook();
    return opponentDef(oppIndex).look;
}

// ---------------------------------------------------------------------------
// Manoplas: alvos (no mundo), golpe esperado e mao esperada
// ---------------------------------------------------------------------------
static const Vec3 MITT_POS[6] = {
    Vec3(-0.14f, 1.58f, -0.72f), Vec3(0.14f, 1.58f, -0.72f),
    Vec3(-0.36f, 1.52f, -0.66f), Vec3(0.36f, 1.52f, -0.66f),
    Vec3(0.0f, 1.12f, -0.70f),   Vec3(0.0f, 1.32f, -0.62f)
};
static const PunchType MITT_TYPE[6] = { RETO, RETO, GANCHO, GANCHO, CORPO, UPPER };
static const int MITT_HAND[6] = { 0, 1, 0, 1, -1, -1 };          // mao do jogador (-1 qualquer)
static const int MITT_COACH_HAND[6] = { 1, 0, 1, 0, 0, 1 };      // mao do treinador que segura
const char* Game::mittLabel(int t) {
    static const char* L[6] = { "JAB (J)", "DIRETO (L)", "GANCHO ESQ (A+J)", "GANCHO DIR (D+L)", "CORPO (S+J/L)", "UPPER (W+J/L)" };
    return (t >= 0 && t < 6) ? L[t] : "";
}

const char* Game::trainFocusName(TrainFocus f) {
    switch (f) {
        case TF_COMPLETE: return "COMPLETO (ATAQUE + DEFESA)";
        case TF_DEFENSE:  return "SÓ DEFESA (ESQUIVA E BLOQUEIO)";
        case TF_ATTACK:   return "SÓ ATAQUE (MANOPLAS)";
        default:          return "";
    }
}

const char* Game::drillTitle(DefDrill d) {
    switch (d) {
        case DRILL_BLOCK_HIGH: return "BLOQUEIO ALTO (GUARDA ALTA)";
        case DRILL_SLIP:       return "ESQUIVA LATERAL (INCLINAR)";
        case DRILL_BLOCK_LOW:  return "BLOQUEIO BAIXO (GUARDA BAIXA)";
        case DRILL_DUCK:       return "ESQUIVA ABAIXANDO";
        case DRILL_PARRY:      return "APARAR (BLOQUEIO NO ÚLTIMO INSTANTE)";
        default:               return "";
    }
}

const char* Game::drillCommand(DefDrill d) {
    switch (d) {
        case DRILL_BLOCK_HIGH: return "SEGURE [ESPAÇO]";
        case DRILL_SLIP:       return "SEGURE [A] OU [D]";
        case DRILL_BLOCK_LOW:  return "SEGURE [ESPAÇO + S]";
        case DRILL_DUCK:       return "SEGURE [S]";
        case DRILL_PARRY:      return "APERTE [ESPAÇO] NA ZONA DOURADA!";
        default:               return "";
    }
}

const char* Game::drillExplanation(DefDrill d, PunchType p) {
    switch (d) {
        case DRILL_BLOCK_HIGH:
            return p == GANCHO ? "Luva AMARELA = Gancho na cabeça. Feche a guarda alta para absorver o impacto!"
                               : "Luva BRANCA = Direto na cabeça. Segure Espaço para proteger o rosto!";
        case DRILL_SLIP:
            return p == UPPER ? "Luva VERMELHA = Uppercut! Abaixar (S) NÃO funciona — incline com A ou D!"
                              : "Luva BRANCA = Direto! Saia da linha inclinando com A ou D para contra-atacar!";
        case DRILL_BLOCK_LOW:
            return "Luva AZUL = Golpe no corpo! Guarda alta e esquivas NÃO evitam — use Espaço + S!";
        case DRILL_DUCK:
            return p == GANCHO ? "Luva AMARELA = Gancho alto! Abaixe com S para passar por baixo do braço!"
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
    const Hand& hd = opp.hands[coachHand];
    if (hd.phase == HAND_WINDUP) return clampf(hd.t * 0.85f, 0.0f, 0.85f);
    if (hd.phase == HAND_EXTEND) return clampf(0.85f + hd.t * 0.15f, 0.85f, 1.0f);
    return 1.0f;
}

int Game::litMittHand() const { return mittTarget >= 0 ? MITT_COACH_HAND[mittTarget] : -1; }

// ============================================================================
//  EFEITOS
// ============================================================================
void Game::addMessage(const std::string& s, float r, float g, float b, float life, float scale) {
    messages.push_back({ s, 0, life, r, g, b, scale });
    if (messages.size() > 4) messages.erase(messages.begin());
}
void Game::addPopup(const Vec3& p, const std::string& s, float r, float g, float b) {
    popups.push_back({ p, s, 0, 0.9f, r, g, b });
}
void Game::spawnParticles(const Vec3& p, const Vec3& dir, int n, float r, float g, float b) {
    for (int i = 0; i < n; ++i) {
        Vec3 v = dir * randf(1.0f, 2.5f) + Vec3(randf(-1, 1), randf(0, 1.5f), randf(-1, 1)) * 0.9f;
        float life = randf(0.4f, 0.9f);
        particles.push_back({ p, v, life, life, r, g, b });
    }
}

// ============================================================================
//  CICLO PRINCIPAL
// ============================================================================
void Game::init() {
    std::srand(42);
    menuSel = 0;
    selectSel = 0;
    loadOptions();
    setupFighters(0);
    changeState(GS_MENU);
}

void Game::changeState(GameState s) {
    state = s;
    stateTimer = 0;
    paused = false;
}

void Game::update(float dt) {
    dt = std::min(dt, 0.05f);
    if (!paused) { gameTime += dt; stateTimer += dt; noStamMsgTimer = std::max(0.0f, noStamMsgTimer - dt); }

    switch (state) {
    case GS_PREFIGHT:
        player.update(dt, opp.headPos(), opp.torsoPos());
        opp.update(dt, player.headPos(), player.torsoPos());
        if (stateTimer > 4.2f) startRound();
        break;
    case GS_FIGHT:
        if (!paused) updateFight(dt);
        break;
    case GS_ROUNDBREAK:
    case GS_RESULT:
        player.update(dt, opp.headPos(), opp.torsoPos());
        opp.update(dt, player.headPos(), player.torsoPos());
        player.events.clear(); opp.events.clear();
        if (state == GS_ROUNDBREAK && stateTimer > 6.0f) { round++; startRound(); }
        break;
    case GS_TRAIN:
        if (!paused) updateTraining(dt);
        break;
    default:
        // Menu/selecao: o adversario fica se aquecendo no ringue
        opp.update(dt, Vec3(0, 1.6f, 0), Vec3(0, 1.2f, 0));
        opp.events.clear();
        break;
    }
    if (!paused) updateEffects(dt);
    updateCamera(dt);

    crowdHype = approach(crowdHype, 0.25f, 0.4f, dt);
    bool arena = state != GS_TRAIN && state != GS_TRAIN_RESULT;
    Audio::setCrowdLevel(arena ? 0.12f + crowdHype * 0.25f : 0.0f);
    Audio::update(dt);
}

void Game::updateEffects(float dt) {
    for (size_t i = 0; i < popups.size();) {
        popups[i].t += dt;
        popups[i].pos.y += dt * 0.35f;
        if (popups[i].t > popups[i].life) popups.erase(popups.begin() + i); else ++i;
    }
    for (size_t i = 0; i < particles.size();) {
        Particle& p = particles[i];
        p.v.y -= 9.8f * dt;
        p.p += p.v * dt;
        p.life -= dt;
        if (p.life <= 0 || p.p.y < 0) particles.erase(particles.begin() + i); else ++i;
    }
    for (size_t i = 0; i < messages.size();) {
        messages[i].t += dt;
        if (messages[i].t > messages[i].life) messages.erase(messages.begin() + i); else ++i;
    }
    shake = std::max(0.0f, shake - dt * 1.5f);
    redFlash = std::max(0.0f, redFlash - dt * 1.8f);
    whiteFlash = std::max(0.0f, whiteFlash - dt * 3.0f);
    flashTimer = std::max(0.0f, flashTimer - dt);
    // flashes aleatorios de cameras na plateia
    if (state == GS_FIGHT && flashTimer <= 0 && chance(dt * (0.3f + crowdHype * 2.0f))) {
        flashTimer = 0.12f;
        float a = randf(0, 2 * PI);
        flashPos = Vec3(std::cos(a) * 8.0f, randf(2.0f, 5.0f), -0.6f + std::sin(a) * 8.0f);
    }
}

// ============================================================================
//  PREPARACAO DA LUTA
// ============================================================================
void Game::setupFighters(int idx) {
    const OpponentDef& d = opponentDef(idx);
    player = Fighter();
    player.name = "Você";
    player.isPlayer = true;
    player.base = Vec3(0, 0, 0);
    player.facing = -1;
    player.setupStats(6.0f, 6.0f, 6.0f);

    opp = Fighter();
    opp.name = d.name;
    opp.isPlayer = false;
    opp.base = Vec3(0, 0, -1.2f);
    opp.facing = +1;
    opp.bulk = d.look.bulk;
    opp.tracking = d.tracking;
    opp.setupStats(d.forca, d.agilidade, d.resistencia);
    player.resetForFight();
    opp.resetForFight();
    ai = OpponentAI();
    ai.p = d.p;
    ai.reset();
}

void Game::startFight(int idx) {
    oppIndex = idx;
    setupFighters(idx);
    round = 1;
    whoDown = 0; pendingTKO = -1;
    popups.clear(); particles.clear(); messages.clear();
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
    opp.base.x = 0;
    whoDown = 0; pendingTKO = -1;
    punchBuffer[0] = punchBuffer[1] = 0;
    ai.reset();
    changeState(GS_FIGHT);
    Audio::play(SND_BELL, 0.9f);
    messages.clear();
    addMessage("ROUND " + std::to_string(round), 1, 0.85f, 0.2f, 1.3f, 1.4f);
    messages.push_back({ "LUTE!", -1.2f, 0.8f, 1, 0.3f, 0.2f, 1.6f });
}

void Game::endRound() {
    Audio::play(SND_BELL, 0.9f);
    Audio::playDelayed(SND_BELL, 0.35f, 0.9f);
    Audio::playDelayed(SND_BELL, 0.7f, 0.9f);
    if (round < NUM_ROUNDS) {
        player.hp = std::min(player.maxHp, player.hp + (player.maxHp - player.hp) * 0.22f);
        opp.hp = std::min(opp.maxHp, opp.hp + (opp.maxHp - opp.hp) * 0.22f);
        player.resetForRound(); opp.resetForRound();
        changeState(GS_ROUNDBREAK);
    } else {
        float pP = player.damageDealt + player.landed * 1.5f + opp.knockdowns * 35.0f;
        float pO = opp.damageDealt + opp.landed * 1.5f + player.knockdowns * 35.0f;
        char buf[96];
        std::snprintf(buf, sizeof buf, "Pontos dos juízes: %d x %d", (int)pP, (int)pO);
        finishFight(pP >= pO, "Decisão dos juízes");
        resultExtra = buf;
    }
}

void Game::finishFight(bool won, const std::string& method) {
    playerWon = won;
    resultMethod = method;
    resultTitle = won ? "VITÓRIA!" : "DERROTA";
    resultExtra.clear();
    pendingTKO = -1;
    changeState(GS_RESULT);
    Audio::play(SND_CHEER, 1.0f);
    crowdHype = 1.0f;
}

// ============================================================================
//  LUTA
// ============================================================================
void Game::requestPunch(int hand) {
    if (player.isStaminaDepleted()) {
        punchBuffer[hand] = 0;
        if (noStamMsgTimer <= 0 && player.canAct()) {
            addMessage("SEM ESTAMINA!", 1.0f, 0.4f, 0.2f, 0.7f, 0.75f);
            noStamMsgTimer = 0.9f;
        }
        return;
    }
    PunchType t = RETO;
    if (keys['w']) t = UPPER;
    else if (keys['s']) t = CORPO;
    else if (keys['a'] || keys['d']) t = GANCHO;
    punchBuffer[hand] = 0.20f;   // buffer de entrada
    bufferedType[hand] = t;
}

void Game::updatePlayerInput(float dt, bool allowPunch) {
    (void)allowPunch;
    for (int h = 0; h < 2; ++h) punchBuffer[h] = std::max(0.0f, punchBuffer[h] - dt);
    if (!player.canAct()) return;
    bool g = keys[' '];
    bool s = keys['s'];
    if (g) player.setGuard(s ? GUARD_LOW : GUARD_HIGH);
    else player.setGuard(GUARD_NONE);
    // Movimentacao / esquiva nao consome estamina
    player.leanTarget = (keys['d'] ? 1.0f : 0.0f) - (keys['a'] ? 1.0f : 0.0f);
    player.duckTarget = (s && !g) ? 1.0f : 0.0f;
}

void Game::tryBufferedPunches(float /*dt*/, const Vec3& /*tgtHead*/, const Vec3& /*tgtBody*/) {
    for (int h = 0; h < 2; ++h) {
        if (punchBuffer[h] <= 0) continue;
        if (keys[' '] || player.isStaminaDepleted()) { punchBuffer[h] = 0; continue; }
        if (player.startPunch(h, bufferedType[h])) {
            punchBuffer[h] = 0;
            if (state == GS_FIGHT) ai.observePlayerPunch(h, bufferedType[h], gameTime);
        }
    }
}

void Game::updateFight(float dt) {
    float dtW = dt;
    if (hitStop > 0) { hitStop -= dt; dtW = dt * 0.08f; }        // "congelamento" no impacto
    float dtP = dtW;
    float dtO = dtW * (player.furyTimer > 0 ? 0.55f : 1.0f);    // furia: camera lenta para o adversario

    bool active = whoDown == 0 && pendingTKO < 0;
    if (active) roundTime -= dt;

    updatePlayerInput(dt, active);
    if (active) {
        ai.update(dtO, opp, player);
        tryBufferedPunches(dt, opp.headPos(), opp.torsoPos());
    }
    player.update(dtP, opp.headPos(), opp.torsoPos());
    opp.update(dtO, player.headPos(), player.torsoPos());

    if (active) {
        resolveHits(player, opp, true);
        if (whoDown == 0) resolveHits(opp, player, false);
    }
    player.finishExtends(); opp.finishExtends();
    processEvents(player, opp, true);
    processEvents(opp, player, false);

    if (whoDown != 0) updateKnockdown(dt);
    if (pendingTKO >= 0) {
        pendingTKO -= dt;
        if (pendingTKO < 0) finishFight(whoDown == 2, "Nocaute técnico (4 quedas)");
        return;
    }
    if (whoDown == 0 && roundTime <= 0) { endRound(); return; }

    // Batimento cardiaco com pouca vida
    static float heart = 0;
    heart -= dt;
    if (player.hp < player.maxHp * 0.25f && heart <= 0 && whoDown == 0) { Audio::play(SND_HEART, 0.7f); heart = 0.9f; }
    if (player.furyTimer > 0 && heart <= 0) { Audio::play(SND_HEART, 0.5f, 1.3f); heart = 0.5f; }
}

void Game::resolveHits(Fighter& a, Fighter& d, bool aIsPlayer) {
    for (int h = 0; h < 2; ++h) {
        HitInfo hi = Combat::testPunch(a, h, d);
        if (hi.kind == HIT_NONE) continue;
        HitResult r = Combat::applyHit(a, h, d, hi);

        if (r.kind == HIT_BLOCK) {
            if (r.perfectBlock) {
                Audio::play(SND_PARRY, 0.9f);
                addMessage(aIsPlayer ? "APARADO!" : "VOCÊ APAROU!", 0.4f, 0.8f, 1.0f, 0.9f, 1.0f);
                addPopup(hi.point, "APARADO", 0.4f, 0.8f, 1.0f);
                if (!aIsPlayer) { shake = 0.05f; }
                hitStop = 0.05f;
            } else {
                Audio::play(SND_BLOCK, 0.8f, randf(0.9f, 1.1f));
                addPopup(hi.point, "BLOQ", 0.7f, 0.7f, 0.8f);
                if (!aIsPlayer) shake = std::max(shake, 0.08f);
            }
            if (r.guardBreak) addMessage("GUARDA QUEBRADA!", 1, 0.5f, 0.1f, 1.0f, 1.0f);
            if (!aIsPlayer) ai.observeMyResult(r.type, 1);
            continue;
        }

        if (r.damage <= 0.001f) {
            Audio::play(SND_BLOCK, 0.4f, 0.75f);
            addPopup(hi.point, "0", 0.6f, 0.6f, 0.6f);
            continue;
        }

        // Acerto na cabeca ou no corpo
        Audio::play(r.kind == HIT_HEAD ? SND_PUNCH_HEAD : SND_PUNCH_BODY,
                    clampf(0.6f + r.damage / 20.0f, 0, 1), randf(0.9f, 1.1f));
        char buf[16]; std::snprintf(buf, sizeof buf, "%d", (int)std::round(r.damage));
        if (r.critical) addPopup(hi.point, std::string(buf) + "!", 1.0f, 0.85f, 0.1f);
        else addPopup(hi.point, buf, 1.0f, 1.0f, 1.0f);
        if (r.kind == HIT_HEAD) spawnParticles(hi.point, normalize(a.hands[h].end - a.hands[h].start), 10, 0.75f, 0.85f, 1.0f);
        crowdHype = std::min(1.0f, crowdHype + r.damage / 40.0f);
        if (r.damage > 9.5f) Audio::play(SND_CHEER, 0.4f);
        if (r.critical) { hitStop = 0.08f; flashTimer = 0.12f; }
        if (r.counter) addMessage("CONTRA-ATAQUE!", 1.0f, 0.75f, 0.1f, 1.0f, 1.1f);
        if (r.kind == HIT_BODY && r.type == CORPO) addPopup(hi.point + Vec3(0, -0.15f, 0), "-FÔLEGO", 1.0f, 0.8f, 0.2f);

        if (aIsPlayer) {
            if (r.counter || d.exposedTimer > 0) ai.observePlayerCounter();
            ai.observeHitTaken(d);
        } else {
            shake = std::max(shake, 0.25f + r.damage / 35.0f);
            redFlash = std::max(redFlash, 0.45f + r.damage / 45.0f);
            ai.observeMyResult(r.type, 0);
        }
        if (d.hp <= 0) { onKnockdown(aIsPlayer ? 2 : 1); return; }
    }
}

void Game::processEvents(Fighter& a, Fighter& d, bool aIsPlayer) {
    for (const FighterEvent& ev : a.events) {
        PunchType t = a.hands[ev.hand].type;
        switch (ev.type) {
        case FighterEvent::LAUNCH:
            Audio::play(SND_WHOOSH, aIsPlayer ? 0.35f : 0.5f, t == GANCHO ? 0.85f : (t == UPPER ? 0.95f : 1.1f));
            break;
        case FighterEvent::WHIFF: {
            if (whoDown != 0) break;
            bool dodge = Combat::applyWhiff(a, ev.hand, d);
            if (!aIsPlayer) {
                if (dodge) addMessage("ESQUIVA!", 0.3f, 1.0f, 0.4f, 0.7f, 0.9f);
                ai.observeMyResult(t, 2);
            }
            break;
        }
        case FighterEvent::FEINT_DONE:
            // Sem indicadores de texto acima do adversario (apenas leitura visual das luvas)
            break;
        }
    }
    a.events.clear();
}

void Game::onKnockdown(int who) {
    Fighter& d = (who == 1) ? player : opp;
    Fighter& a = (who == 1) ? opp : player;
    d.hp = 0;
    d.status = ST_DOWN;
    d.knockdowns++;
    // Ao sofrer knockdown, perde toda a furia acumulada e eventual furia ativa,
    // precisando recomecar a evolucao da barra do zero
    d.fury = 0.0f;
    d.furyTimer = 0.0f;

    whoDown = who;
    count = 0; countTimer = 1.3f; mash = 0;
    for (int h = 0; h < 2; ++h) {
        if (a.hands[h].busy()) a.beginRetract(h);
        if (d.hands[h].busy()) d.beginRetract(h);
    }
    a.setGuard(GUARD_NONE); a.leanTarget = 0; a.duckTarget = 0;
    a.events.clear(); d.events.clear();
    Audio::play(SND_KO, 1.0f);
    Audio::play(SND_CHEER, 1.0f);
    crowdHype = 1.0f;
    hitStop = 0.18f;
    whiteFlash = 0.6f;
    addMessage("KNOCKDOWN!", 1, 0.3f, 0.2f, 1.6f, 1.6f);
    if (d.knockdowns >= MAX_KNOCKDOWNS) {
        pendingTKO = 2.5f;
        addMessage("NOCAUTE TÉCNICO!", 1, 0.8f, 0.2f, 2.5f, 1.3f);
        return;
    }
    if (who == 2) {
        // Vitorias no 1o round sao raras e dependem da dificuldade do adversario
        float c = 0.95f;
        if (d.knockdowns == 1) c = (oppIndex == 0) ? 0.88f : clampf(0.95f + oppIndex * 0.012f, 0.95f, 0.99f);
        else if (d.knockdowns == 2) c = clampf(0.60f + d.resistencia * 0.035f, 0.65f, 0.92f);
        else c = clampf(0.25f + d.resistencia * 0.045f, 0.35f, 0.72f);
        int minCnt = std::min(8, 3 + d.knockdowns);
        getUpAt = chance(c) ? randi(minCnt, 8) : 99;
    }
}

void Game::updateKnockdown(float dt) {
    if (pendingTKO >= 0) return;
    countTimer -= dt;
    if (countTimer <= 0) {
        count++;
        countTimer = 1.0f;
        Audio::play(SND_COUNT, 0.9f);
        addMessage(std::to_string(count), 1, 1, 1, 0.9f, 2.2f);
        if (count >= 10) {
            addMessage("NOCAUTE!", 1, 0.2f, 0.2f, 2.0f, 1.8f);
            finishFight(whoDown == 2, "Nocaute");
            return;
        }
    }
    auto standUp = [&](Fighter& f) {
        f.status = ST_ACTIVE;
        f.hp = f.maxHp * std::max(0.22f, 0.50f - 0.10f * (f.knockdowns - 1));
        f.stamina = f.maxStamina * 0.65f;
        f.exhausted = false;
        f.stunTimer = 0.4f;
        whoDown = 0;
        Audio::play(SND_CHEER, 0.7f);
    };
    if (whoDown == 2 && count >= getUpAt) {
        standUp(opp);
        ai.reset();
        addMessage(std::string(opp.name) + " LEVANTOU!", 1, 0.6f, 0.3f, 1.2f, 0.9f);
    }
    if (whoDown == 1) {
        // Decaimento progressivo por knockdown (exige manter ritmo mais intenso de cliques)
        float decay = (player.knockdowns == 1) ? 0.030f : (player.knockdowns == 2 ? 0.045f : 0.058f);
        mash = std::max(0.0f, mash - dt * decay);
        if (mash >= 1.0f) {
            standUp(player);
            addMessage("DE PÉ! CONTINUE!", 0.3f, 1, 0.4f, 1.2f, 1.1f);
        }
    }
}

// ============================================================================
//  TREINO TATICO COM MANOPLAS (ATAQUE, ESQUIVA, BLOQUEIO, APARAR E CONTRA-ATAQUE)
// ============================================================================
void Game::startTraining() {
    trainTime = 0; trainScore = 0; trainHits = 0; trainCombo = 0; trainBest = 0;
    trainDodges = 0; trainBlocks = 0; trainParries = 0; trainCounters = 0; trainDefCalls = 0;
    trainStarted = false;
    curDrill = DRILL_NONE; drillSeq = 0; mittIsCounter = false;
    popups.clear(); particles.clear(); messages.clear();
    player = Fighter();
    player.name = "Você";
    player.isPlayer = true;
    player.base = Vec3(0, 0, 0); player.facing = -1;
    player.setupStats(6.0f, 6.0f, 6.0f);
    player.resetForFight();
    punchBuffer[0] = punchBuffer[1] = 0;

    opp = Fighter();
    opp.name = "Treinador";
    opp.isPlayer = false;
    opp.base = Vec3(0, 0, -1.2f); opp.facing = +1; opp.bulk = 1.15f;
    opp.setupStats(4, 4, 5);
    opp.useMitts = true;
    opp.mittTarget[0] = opp.local(0.18f, 1.3f, 0.25f);
    opp.mittTarget[1] = opp.local(-0.18f, 1.3f, 0.25f);
    opp.resetForFight();
    mittTarget = -1; mittCooldown = 0.7f; mittWindow = 1.7f; mittCalls = 0; coachSwinging = false;
    changeState(GS_TRAIN);
}

void Game::startCoachDrill() {
    // Nas primeiras 5 defesas, apresenta didaticamente cada fundamento em ordem; depois varia
    if (drillSeq < NUM_DRILLS) curDrill = (DefDrill)drillSeq;
    else curDrill = (DefDrill)randi(0, NUM_DRILLS - 1);
    drillSeq++;
    trainDefCalls++;

    switch (curDrill) {
        case DRILL_BLOCK_HIGH: coachPunch = chance(0.55f) ? RETO : GANCHO; break;
        case DRILL_SLIP:       coachPunch = chance(0.75f) ? UPPER : RETO; break;
        case DRILL_BLOCK_LOW:  coachPunch = CORPO; break;
        case DRILL_DUCK:       coachPunch = chance(0.70f) ? GANCHO : RETO; break;
        case DRILL_PARRY:      coachPunch = RETO; break;
        default:               coachPunch = RETO; break;
    }
    coachHand = randi(0, 1);
    coachSwinging = true;
    mittTarget = -1;
    mittIsCounter = false;
    opp.useMitts = false;
    // Tempo de preparo didatico: mais generoso nas primeiras licoes e gradualmente realista
    float windup = std::max(0.68f, 0.96f - std::min(8, drillSeq - 1) * 0.032f);
    opp.startPunch(coachHand, coachPunch, windup);
    Audio::play(SND_UI, 0.55f, 0.85f);
}

void Game::spawnCounterMitt() {
    coachSwinging = false;
    curDrill = DRILL_NONE;
    opp.useMitts = true;
    // Alvo de contra-ataque rapido na altura da cabeca logo apos esquivar ou aparar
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
        addMessage("VAI!", 0.3f, 1, 0.4f, 0.8f, 1.6f);
    }
    if (trainStarted) {
        trainTime += dt;
        if (trainTime >= TRAIN_LEN) { finishTraining(); return; }
    }
    updateMitts(dt);
}

void Game::setMittPose() {
    if (!opp.useMitts) return;
    opp.mittTarget[0] = opp.local(0.18f, 1.32f, 0.25f);
    opp.mittTarget[1] = opp.local(-0.18f, 1.32f, 0.25f);
    if (mittTarget >= 0) opp.mittTarget[MITT_COACH_HAND[mittTarget]] = MITT_POS[mittTarget];
}

void Game::updateMitts(float dt) {
    updatePlayerInput(dt, true);
    Vec3 tgt = mittTarget >= 0 ? MITT_POS[mittTarget] : opp.headPos();
    tryBufferedPunches(dt, tgt, tgt);
    player.update(dt, tgt, tgt);
    opp.update(dt, player.headPos(), player.torsoPos());

    if (!coachSwinging) {
        if (mittTarget < 0) {
            mittCooldown -= dt;
            if (mittCooldown <= 0 && trainStarted) {
                mittCalls++;
                bool doDefense = (trainFocus == TF_DEFENSE) ||
                                 (trainFocus == TF_COMPLETE && (mittCalls % 3 == 0));
                if (doDefense) {
                    startCoachDrill();
                } else {
                    mittTarget = randi(0, 5);
                    mittIsCounter = false;
                    mittTimer = mittWindow;
                    Audio::play(SND_UI, 0.5f);
                }
            }
        } else {
            mittTimer -= dt;
            if (mittTimer <= 0) {
                if (!mittIsCounter) {
                    trainCombo = 0;
                    addPopup(MITT_POS[mittTarget], "TEMPO ESGOTADO!", 1, 0.4f, 0.3f);
                } else {
                    addPopup(MITT_POS[mittTarget], "PERDEU A JANELA!", 1, 0.7f, 0.3f);
                }
                mittTarget = -1;
                mittIsCounter = false;
                mittCooldown = 0.45f;
            }
        }
    } else {
        bool spawnCounterAfter = false;
        for (int h = 0; h < 2; ++h) {
            HitInfo hi = Combat::testPunch(opp, h, player);
            if (hi.kind == HIT_NONE) continue;
            opp.hands[h].resolved = true; opp.hands[h].pos = hi.point; opp.beginRetract(h);
            if (hi.kind == HIT_BLOCK) {
                bool parry = player.guardRaisedTime < 0.22f;
                trainBlocks++;
                if (parry) {
                    trainParries++;
                    float pts = 35.0f + trainCombo * 2.0f;
                    trainScore += pts; trainCombo++; trainBest = std::max(trainBest, trainCombo);
                    Audio::play(SND_PARRY, 0.95f);
                    hitStop = 0.05f;
                    addPopup(hi.point, "APAROU PERFEITO! +" + std::to_string((int)pts), 0.35f, 0.9f, 1.0f);
                    addMessage("APAROU! CONTRA-ATAQUE!", 0.4f, 0.9f, 1.0f, 0.85f, 0.95f);
                    spawnCounterAfter = (trainFocus != TF_DEFENSE || chance(0.65f));
                } else {
                    bool askedBlock = (curDrill == DRILL_BLOCK_HIGH || curDrill == DRILL_BLOCK_LOW);
                    float pts = askedBlock ? (25.0f + trainCombo * 2.0f) : 14.0f;
                    trainScore += pts;
                    if (askedBlock || curDrill == DRILL_PARRY) {
                        trainCombo++; trainBest = std::max(trainBest, trainCombo);
                    }
                    Audio::play(SND_BLOCK, 0.8f);
                    if (askedBlock) {
                        addPopup(hi.point, (curDrill == DRILL_BLOCK_LOW ? "GUARDA BAIXA! +" : "GUARDA ALTA! +") + std::to_string((int)pts), 0.5f, 0.95f, 1.0f);
                    } else if (curDrill == DRILL_PARRY) {
                        addPopup(hi.point, "BLOQUEOU +" + std::to_string((int)pts), 0.8f, 0.85f, 1.0f);
                        addMessage("APERTE ESPAÇO MAIS PERTO DO IMPACTO P/ APARAR!", 1.0f, 0.85f, 0.25f, 1.1f, 0.7f);
                    } else {
                        addPopup(hi.point, "BLOQUEOU +" + std::to_string((int)pts), 0.8f, 0.85f, 1.0f);
                        addMessage("BOM BLOQUEIO! TENTE ESQUIVAR NESTE EXERCÍCIO!", 1.0f, 0.85f, 0.25f, 1.0f, 0.7f);
                    }
                }
            } else {
                // Diagnostico didatico preciso explicando POR QUE o golpe acertou
                trainScore = std::max(0.0f, trainScore - 10.0f);
                trainCombo = 0;
                shake = 0.18f; redFlash = 0.32f;
                Audio::play(SND_MITT, 0.9f, 0.7f);
                std::string diag;
                if (coachPunch == UPPER && player.duck > 0.3f)
                    diag = "UPPERCUT ACERTA QUEM ABAIXA! INCLINE COM [A] OU [D]!";
                else if (coachPunch == CORPO && player.guardMode == GUARD_HIGH)
                    diag = "GUARDA ALTA NÃO PROTEGE O CORPO! USE [ESPAÇO + S]!";
                else if (coachPunch == CORPO && (std::fabs(player.lean) > 0.3f || player.duck > 0.3f))
                    diag = "ESQUIVA NÃO EVITA GOLPE NO CORPO! USE [ESPAÇO + S]!";
                else if (coachPunch != CORPO && player.guardMode == GUARD_LOW)
                    diag = "GUARDA BAIXA EXPÕE A CABEÇA! SOLTE O [S]!";
                else
                    diag = std::string("ATINGIDO! ") + drillCommand(curDrill);
                addMessage(diag, 1.0f, 0.35f, 0.3f, 1.35f, 0.72f);
            }
        }
        opp.finishExtends();
        for (auto& ev : opp.events) {
            if (ev.type == FighterEvent::WHIFF) {
                bool slipped = std::fabs(player.lean) > 0.32f;
                bool ducked = player.duck > 0.32f;
                trainDodges++;
                trainCombo++; trainBest = std::max(trainBest, trainCombo);
                bool exact = (curDrill == DRILL_SLIP && slipped) || (curDrill == DRILL_DUCK && ducked);
                float pts = (exact ? 25.0f : 18.0f) + trainCombo * 2.0f;
                trainScore += pts;
                Audio::play(SND_WHOOSH, 0.5f, 1.25f);
                if (exact) {
                    addMessage((slipped ? "ESQUIVA LATERAL! +" : "ESQUIVA ABAIXANDO! +") + std::to_string((int)pts), 0.3f, 1.0f, 0.45f, 0.9f, 0.95f);
                } else {
                    addMessage("ESQUIVOU! +" + std::to_string((int)pts), 0.4f, 0.95f, 0.5f, 0.85f, 0.9f);
                }
                spawnCounterAfter = true;
            }
        }
        opp.events.clear();
        if (spawnCounterAfter) {
            for (int k = 0; k < 2; ++k) { opp.hands[k].phase = HAND_IDLE; }
            spawnCounterMitt();
        } else if (!opp.hands[0].busy() && !opp.hands[1].busy()) {
            coachSwinging = false; curDrill = DRILL_NONE; opp.useMitts = true; mittCooldown = 0.55f;
        }
    }
    setMittPose();

    if (mittTarget >= 0) {
        Vec3 mp = MITT_POS[mittTarget];
        for (int h = 0; h < 2; ++h) {
            Hand& hd = player.hands[h];
            if (hd.phase != HAND_EXTEND || hd.resolved) continue;
            float t = Collision::sweptSphere(hd.prevPos, hd.pos, GLOVE_R, mp, 0.14f);
            if (t < 0) continue;
            hd.resolved = true; hd.pos = lerp(hd.prevPos, hd.pos, t);
            player.beginRetract(h);
            if (player.cannotDealDamage(h)) {
                addPopup(mp, "SEM FÔLEGO!", 0.7f, 0.5f, 0.4f);
                break;
            }
            if (mittIsCounter) {
                float pts = 30.0f + trainCombo * 2.0f;
                if (trainStarted) {
                    trainScore += pts; trainHits++; trainCounters++; trainCombo++;
                    trainBest = std::max(trainBest, trainCombo);
                }
                Audio::play(SND_MITT, 1.0f, 1.25f);
                addPopup(mp, "CONTRA-ATAQUE! +" + std::to_string((int)pts), 1.0f, 0.85f, 0.15f);
                player.counterTimer = 0;
            } else {
                bool correct = hd.type == MITT_TYPE[mittTarget] && (MITT_HAND[mittTarget] < 0 || MITT_HAND[mittTarget] == h);
                float pts = 10.0f + (correct ? 12.0f : 0.0f) + trainCombo * 2.0f;
                if (trainStarted) {
                    trainScore += pts; trainHits++; trainCombo++;
                    trainBest = std::max(trainBest, trainCombo);
                }
                Audio::play(SND_MITT, 0.9f, correct ? 1.15f : 0.95f);
                addPopup(mp, correct ? "PERFEITO +" + std::to_string((int)pts) : "ACERTOU +" + std::to_string((int)pts),
                         correct ? 0.3f : 1, 1, correct ? 0.4f : 1);
            }
            mittTarget = -1;
            mittIsCounter = false;
            mittCooldown = randf(0.25f, 0.50f);
            mittWindow = std::max(0.85f, mittWindow - 0.03f);
            break;
        }
    }
    player.finishExtends();
    player.events.clear();
}

void Game::finishTraining() {
    int defOk = trainBlocks + trainDodges;
    char buf[256];
    std::snprintf(buf, sizeof buf,
                  "Pontos: %.0f      Melhor combo: %d\n"
                  "Manoplas: %d      Contra-ataques: %d\n"
                  "Defesas certas: %d / %d\n"
                  "Esquivas: %d   Bloqueios: %d   Aparadas: %d",
                  trainScore, trainBest,
                  trainHits, trainCounters,
                  defOk, trainDefCalls,
                  trainDodges, trainBlocks, trainParries);
    trainResultText = buf;
    Audio::play(SND_BELL, 0.6f);
    changeState(GS_TRAIN_RESULT);
}

// ============================================================================
//  OPCOES DE VOLUME
// ============================================================================
void Game::saveOptions() {
    std::ofstream f(OPTIONS_FILE);
    for (int i = 0; i < NUM_VOL; ++i) f << (int)std::lround(Audio::volume((VolumeChannel)i) * 10) << " ";
}

void Game::loadOptions() {
    std::ifstream f(OPTIONS_FILE);
    int v[NUM_VOL];
    for (int i = 0; i < NUM_VOL; ++i) if (!(f >> v[i])) return;
    for (int i = 0; i < NUM_VOL; ++i) Audio::setVolume((VolumeChannel)i, clampf(v[i] / 10.0f, 0, 1));
}

bool Game::optionsKey(unsigned char k, int rows) {
    if (k == 'w') { optSel = (optSel + rows - 1) % rows; Audio::play(SND_UI, 0.4f); return true; }
    if (k == 's') { optSel = (optSel + 1) % rows; Audio::play(SND_UI, 0.4f); return true; }
    if ((k == 'a' || k == 'd') && optSel < NUM_VOL) {
        VolumeChannel ch = (VolumeChannel)optSel;
        float v = Audio::volume(ch) + (k == 'd' ? 0.1f : -0.1f);
        Audio::setVolume(ch, std::lround(clampf(v, 0, 1) * 10) / 10.0f);
        saveOptions();
        if (ch == VOL_TORCIDA) Audio::play(SND_CHEER, 0.5f);
        else Audio::play(SND_PUNCH_HEAD, 0.6f);
        return true;
    }
    return false;
}

// ============================================================================
//  CAMERA
// ============================================================================
void Game::updateCamera(float dt) {
    float targetFov = 62;
    Vec3 ringC(0, 1.2f, -0.6f);
    switch (state) {
    case GS_MENU: case GS_HELP: case GS_SELECT: case GS_OPTIONS: {
        float a = gameTime * 0.15f;
        cam.eye = Vec3(std::sin(a) * 5.5f, 2.6f, -0.6f + std::cos(a) * 5.5f);
        cam.target = ringC; cam.up = Vec3(0, 1, 0);
        break;
    }
    case GS_TRAIN_RESULT: {
        float a = gameTime * 0.1f + 1.0f;
        cam.eye = Vec3(std::sin(a) * 4.0f, 2.2f, -0.6f + std::cos(a) * 4.0f);
        cam.target = Vec3(0, 1.4f, -0.8f); cam.up = Vec3(0, 1, 0);
        break;
    }
    case GS_PREFIGHT: {
        float t = clampf(stateTimer / 4.2f, 0, 1);
        float a = lerpf(1.1f, -0.38f, easeInOut(t));
        float r = lerpf(2.6f, 1.55f, easeInOut(t));
        cam.eye = opp.base + Vec3(std::sin(a) * r, 1.55f + 0.35f * (1 - t), std::cos(a) * r);
        cam.target = opp.headPos() - Vec3(0, 0.1f, 0); cam.up = Vec3(0, 1, 0);
        targetFov = 55;
        break;
    }
    case GS_ROUNDBREAK: case GS_RESULT: {
        float a = 0.6f + gameTime * 0.08f;
        cam.eye = Vec3(std::sin(a) * 2.8f, 1.9f, -0.6f + std::cos(a) * 2.8f);
        cam.target = Vec3(opp.base.x, 1.2f, -0.9f); cam.up = Vec3(0, 1, 0);
        break;
    }
    case GS_FIGHT: case GS_TRAIN: {
        // Camera em primeira pessoa ancorada exclusivamente na postura do jogador:
        // permanece 100% imovel quando nao ha interacao do usuario.
        Vec3 eye = player.headPos() + Vec3(0, 0.03f, 0.08f);
        Vec3 tgt(eye.x * 0.65f,
                 1.50f - player.duck * 0.30f - player.punchDip() * 0.35f + player.snap.y * 0.6f,
                 -1.2f);
        float roll = player.lean * 0.14f;
        Vec3 up(std::sin(roll), std::cos(roll), 0);
        // Jogador caido: a camera vai ao chao olhando para as luzes do teto
        float down = easeInOut(player.downAnim);
        if (down > 0.001f) {
            eye = lerp(eye, Vec3(0.25f, 0.32f, 0.4f), down);
            tgt = lerp(tgt, Vec3(-0.3f, 3.5f, -2.0f), down);
            up = normalize(lerp(up, Vec3(0.5f, 0.2f, -1.0f), down));
        }
        Vec3 sh = shake > 0.001f ? Vec3(randf(-1, 1), randf(-1, 1), randf(-0.3f, 0.3f)) : Vec3();
        cam.eye = eye + sh * (shake * 0.05f);
        cam.target = tgt + sh * (shake * 0.08f);
        cam.up = up;
        targetFov = (player.furyTimer > 0) ? 78 : 68;
        break;
    }
    }
    cam.fov = std::fabs(cam.fov - targetFov) < 1e-4f ? targetFov : approach(cam.fov, targetFov, 5.0f, dt);
}

// ============================================================================
//  ENTRADA
// ============================================================================
static int menuCount() { return 5; }

void Game::keyDown(unsigned char k) {
    if (k >= 'A' && k <= 'Z') k = (unsigned char)std::tolower(k);
    keys[k] = true;
    bool enter = (k == 13 || k == ' ');
    if (k == 'm') { Audio::toggleMute(); return; }

    switch (state) {
    case GS_MENU:
        if (k == 'w') { menuSel = (menuSel + menuCount() - 1) % menuCount(); Audio::play(SND_UI, 0.4f); }
        if (k == 's') { menuSel = (menuSel + 1) % menuCount(); Audio::play(SND_UI, 0.4f); }
        if (enter) {
            Audio::play(SND_UI, 0.7f);
            switch (menuSel) {
            case 0: changeState(GS_SELECT); break;
            case 1: startTraining(); break;
            case 2: changeState(GS_HELP); break;
            case 3: optSel = 0; changeState(GS_OPTIONS); break;
            case 4: Audio::shutdown(); std::exit(0);
            }
        }
        break;
    case GS_HELP:
        if (enter || k == 27) changeState(GS_MENU);
        break;
    case GS_OPTIONS:
        if (optionsKey(k, NUM_VOL + 1)) break;
        if (k == 27 || (enter && optSel == NUM_VOL)) { Audio::play(SND_UI, 0.7f); changeState(GS_MENU); }
        break;
    case GS_SELECT:
        if (k == 'a') { selectSel = (selectSel + numOpponents() - 1) % numOpponents(); oppIndex = selectSel; Audio::play(SND_UI, 0.4f); }
        if (k == 'd') { selectSel = (selectSel + 1) % numOpponents(); oppIndex = selectSel; Audio::play(SND_UI, 0.4f); }
        if (enter) startFight(selectSel);
        if (k == 27) changeState(GS_MENU);
        break;
    case GS_PREFIGHT:
        if (enter) startRound();
        break;
    case GS_FIGHT:
    case GS_TRAIN:
        if (paused) {
            if (optionsKey(k, NUM_VOL)) break;
            if (k == 27 || k == 'p') paused = false;
            if (k == 'q') changeState(state == GS_FIGHT ? GS_SELECT : GS_MENU);
            break;
        }
        if (k == 27 || k == 'p') { paused = true; optSel = 0; break; }
        if (k == 'h') hints = !hints;
        if (k == 9 && state == GS_TRAIN) { // TAB alterna o foco do treino (Completo / So Defesa / So Ataque)
            trainFocus = (TrainFocus)((trainFocus + 1) % NUM_TRAIN_FOCUS);
            if (!coachSwinging) { mittTarget = -1; mittIsCounter = false; mittCooldown = 0.25f; }
            Audio::play(SND_UI, 0.6f);
            addMessage(std::string("TREINO: ") + trainFocusName(trainFocus), 0.35f, 0.85f, 1.0f, 1.0f, 0.8f);
            break;
        }
        if (k == 'j' || k == 'l') {
            int h = (k == 'j') ? 0 : 1;
            if (state == GS_FIGHT && whoDown == 1) {
                // Dificuldade progressiva significativa no 1o, 2o e 3o knockdowns:
                // 1o knockdown: ~12-13 cliques | 2o knockdown: ~32-36 cliques | 3o knockdown: ~58-65 cliques
                float step = (player.knockdowns == 1) ? 0.090f
                           : (player.knockdowns == 2) ? 0.035f
                           : 0.020f;
                mash += step;
                Audio::play(SND_STEP, 0.3f, 1.4f);
            } else requestPunch(h);
        }
        if (k == 'f' && state == GS_FIGHT && player.fury >= 100 && player.canAct()) {
            player.fury = 0;
            player.furyTimer = 4.0f;
            addMessage("FÚRIA!", 1, 0.2f, 0.1f, 1.2f, 1.6f);
            Audio::play(SND_HEART, 1.0f, 0.8f);
            Audio::play(SND_CHEER, 0.6f);
        }
        break;
    case GS_ROUNDBREAK:
        if (enter) { round++; startRound(); }
        break;
    case GS_RESULT:
        if (enter && stateTimer > 1.0f) changeState(GS_SELECT);
        break;
    case GS_TRAIN_RESULT:
        if (k == 'r') startTraining();
        else if (enter || k == 27) changeState(GS_MENU);
        break;
    }
}

void Game::keyUp(unsigned char k) {
    if (k >= 'A' && k <= 'Z') k = (unsigned char)std::tolower(k);
    keys[k] = false;
}

void Game::specialDown(int k) {
    switch (k) {
    case GLUT_KEY_F1: showDebug = !showDebug; break;
    case GLUT_KEY_F2: shadows = !shadows; break;
    case GLUT_KEY_F3: fog = !fog; break;
    case GLUT_KEY_F4: smooth = !smooth; break;
    case GLUT_KEY_F5: Textures::enabled = !Textures::enabled; break;
    case GLUT_KEY_F6: lighting = !lighting; break;
    case GLUT_KEY_F7: wire = !wire; break;
    case GLUT_KEY_F8: cones = !cones; break;
    case GLUT_KEY_F9: ps1 = !ps1; break;
    // Setas navegam nos menus
    case GLUT_KEY_UP:    if (state == GS_MENU || state == GS_OPTIONS || paused) { keyDown('w'); keyUp('w'); } break;
    case GLUT_KEY_DOWN:  if (state == GS_MENU || state == GS_OPTIONS || paused) { keyDown('s'); keyUp('s'); } break;
    case GLUT_KEY_LEFT:  if (state == GS_SELECT || state == GS_OPTIONS || paused) { keyDown('a'); keyUp('a'); } break;
    case GLUT_KEY_RIGHT: if (state == GS_SELECT || state == GS_OPTIONS || paused) { keyDown('d'); keyUp('d'); } break;
    }
}

void Game::mouseButton(int button, bool down) {
    if (!down) return;
    if (button == GLUT_LEFT_BUTTON) { keyDown('j'); keyUp('j'); }
    if (button == GLUT_RIGHT_BUTTON) { keyDown('l'); keyUp('l'); }
}
