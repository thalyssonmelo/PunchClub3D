// ============================================================================
//  Fighter.h - Modelo cinematico, atributos e maquina de estados do lutador
//
//  Sistema de coordenadas: eixo Y aponta para cima. O jogador posiciona-se em
//  z = 0 olhando para -Z; o adversario fica em z < 0 olhando para +Z. Todos os
//  pontos anatomicos sao derivados do referencial local (right, up, fwd).
// ============================================================================
#pragma once

#include "Common.h"
#include <string>
#include <vector>

enum PunchType { RETO = 0, GANCHO, UPPER, CORPO, NUM_PUNCH };
enum HandPhase { HAND_IDLE, HAND_WINDUP, HAND_EXTEND, HAND_RETRACT };
enum GuardMode { GUARD_NONE, GUARD_HIGH, GUARD_LOW };
enum FighterStatus { ST_ACTIVE, ST_DOWN, ST_OUT };

const char* punchName(PunchType type);
RgbColor punchTelegraphColor(PunchType type);

// Raios das esferas de colisao anatomicas
constexpr float GLOVE_R = 0.10f;
constexpr float HEAD_R  = 0.15f;
constexpr float TORSO_R = 0.23f;

struct Hand {
    HandPhase phase = HAND_IDLE;
    PunchType type = RETO;
    float t = 0.0f;
    float dWindup = 0.10f;
    float dExtend = 0.15f;
    float dRetract = 0.16f;

    Vec3 pos;
    Vec3 prevPos;
    Vec3 start;
    Vec3 ctrl;
    Vec3 end;
    Vec3 retractFrom;
    Vec3 retractCtrl;
    Vec3 windFrom;

    bool resolved = false;   // golpe ja colidiu ou foi bloqueado neste ciclo
    bool counter = false;    // iniciado durante janela de contra-ataque
    bool fury = false;       // iniciado durante modo furia
    bool tired = false;      // iniciado com estamina insuficiente para o custo cheio
    bool feint = false;      // finta: aborta ao fim do preparo
    bool extendDone = false; // atingiu o fim da trajetoria de extensao
    bool aimSet = false;     // posicao-alvo capturada no inicio do preparo
    Vec3 aimHead;
    Vec3 aimBody;
    int id = 0;              // identificador sequencial do golpe (usado pela percepcao da IA)

    bool busy() const { return phase != HAND_IDLE; }
    bool attacking() const { return phase == HAND_WINDUP || phase == HAND_EXTEND; }
    float extension() const; // 0..1: fracao atual de extensao do braco
};

struct FighterEvent {
    enum Type { LAUNCH, WHIFF, FEINT_DONE } type;
    int hand;
};

struct Fighter {
    std::string name;
    bool isPlayer = false;   // jogador permanece 100% imovel quando nao ha entrada
    Vec3 base;               // posicao dos pes no plano do ringue
    float facing = -1.0f;    // -1: olha para -Z (jogador) ; +1: olha para +Z (adversario)
    float bulk = 1.0f;       // escala fisica corporal
    float tracking = 0.0f;   // 0..1: correcao de mira ao final do preparo

    // Atributos principais (escala 1..10)
    float forca = 2.0f;
    float agilidade = 2.0f;
    float resistencia = 2.0f;

    float hp = 160.0f;
    float maxHp = 160.0f;
    float stamina = 100.0f;
    float maxStamina = 100.0f;
    bool exhausted = false;  // trava golpes quando a estamina zera ate recuperar o minimo
    float staminaDelay = 0.0f;
    float fury = 0.0f;       // 0..100
    float furyTimer = 0.0f;  // > 0 enquanto o modo furia esta ativo

    // Postura defensiva e movimentacao do tronco
    float lean = 0.0f;
    float leanTarget = 0.0f; // -1 (esquerda) .. +1 (direita) no referencial local
    float duck = 0.0f;
    float duckTarget = 0.0f; // 0 (ereto) .. 1 (abaixado)
    GuardMode guardMode = GUARD_NONE;
    float guardAmt = 0.0f;   // 0..1 suavizado
    float guardLow = 0.0f;   // 0 (alta) .. 1 (baixa) suavizado
    float guardRaisedTime = 99.0f;

    Hand hands[2];           // 0 = mao esquerda, 1 = mao direita

    // Temporizadores de condicao
    float stunTimer = 0.0f;
    float counterTimer = 0.0f;
    float exposedTimer = 0.0f;
    float liverTimer = 0.0f;
    float hitFlash = 0.0f;
    float animTime = 0.0f;

    // Sistema massa-mola de recuo da cabeca ao receber impacto
    Vec3 snap;
    Vec3 snapVel;

    FighterStatus status = ST_ACTIVE;
    float downAnim = 0.0f;   // 0 (em pe) .. 1 (caido na lona)
    int knockdowns = 0;

    // Alvos das manoplas do treinador no modo de treino
    bool useMitts = false;
    Vec3 mittTarget[2];

    // Estatisticas acumuladas na luta
    int thrown = 0;
    int landed = 0;
    int blockedHits = 0;
    int dodges = 0;
    int counters = 0;
    float damageDealt = 0.0f;

    std::vector<FighterEvent> events;

    static int nextPunchId;

    // ---- Inicializacao e reset ----
    void setupStats(float strength, float agility, float endurance);
    void resetForFight();
    void resetForRound();

    // ---- Referencial local ----
    Vec3 right() const { return Vec3(-facing, 0.0f, 0.0f); }
    Vec3 fwd() const { return Vec3(0.0f, 0.0f, facing); }
    Vec3 local(float localX, float localY, float localZ) const;

    // ---- Cinematica corporal (coordenadas de mundo) ----
    float lungeAmount() const;
    float punchDip() const;
    float torsoTwist() const;
    Vec3 headPos() const;
    Vec3 torsoPos() const;
    Vec3 shoulderPos(int handIndex) const;
    Vec3 restGlovePos(int handIndex) const;
    int guardSpheres(Vec3* sphereCenters, float* sphereRadii) const;

    // ---- Regras e acoes de combate ----
    bool canAct() const { return status == ST_ACTIVE && stunTimer <= 0.0f; }
    bool isStaminaDepleted() const { return stamina <= 0.01f || exhausted; }
    bool cannotDealDamage(int handIndex) const {
        return isPlayer && (exhausted || (stamina <= 0.01f && hands[handIndex].tired));
    }
    float speedFactor() const { return 1.22f - agilidade * 0.035f; }

    static float baseDamage(PunchType type);
    static float staminaCost(PunchType type);

    void drainStamina(float amount, bool latchExhausted = true);
    bool startPunch(int handIndex, PunchType type, float windupOverride = -1.0f, bool isFeint = false);
    void beginRetract(int handIndex);
    void setGuard(GuardMode mode);
    void takeSnap(const Vec3& impactDirection, float impactPower);

    void update(float dt, const Vec3& targetHeadPos, const Vec3& targetBodyPos);
    void finishExtends();

private:
    static float handSign(int handIndex) { return handIndex == 0 ? -1.0f : 1.0f; }

    void advanceTimers(float dt);
    void updatePostureAndGuard(float dt);
    void updateHeadSnapSpring(float dt);
    void regenerateStamina(float dt);
    void updateHandState(int handIndex, float dt, const Vec3& targetHeadPos, const Vec3& targetBodyPos);
    void advanceHandWindup(int handIndex, float dt, const Vec3& restPos, const Vec3& targetHeadPos, const Vec3& targetBodyPos);
    void launchPunchExtension(int handIndex, const Vec3& targetHeadPos, const Vec3& targetBodyPos);

    Vec3 computeWindupOffset(int handIndex, PunchType type) const;
    Vec3 computeExtendControlPoint(int handIndex, PunchType type, const Vec3& midpoint) const;
    Vec3 computeRetractControlPoint(int handIndex, PunchType type, const Vec3& midpoint) const;
};
