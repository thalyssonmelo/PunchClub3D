// ============================================================================
//  AI.h - Inteligencia Artificial adaptativa do adversario
//
//  Arquitetura em tres camadas:
//   1) Maquina de estados finitos (Neutro, Atacando, Defendendo, Recuperando,
//      Atordoado e Caido).
//   2) Percepcao com tempo de reacao humano e leitura imperfeita do preparo.
//   3) Aprendizado online durante a luta:
//      - Cadeia de Markov de 1a ordem para prever o proximo golpe do jogador.
//      - Algoritmo UCB1 (bandido multi-bracos) para priorizar golpes eficazes.
//      - Adaptacao dinamica entre guarda alta e baixa conforme habitos do rival.
// ============================================================================
#pragma once

#include "Fighter.h"
#include <deque>
#include <string>
#include <vector>

struct Personality {
    float aggression = 0.5f;  // propensao ofensiva
    float defense = 0.4f;     // probabilidade base de reagir a um ataque
    float counter = 0.2f;     // preferencia por esquivar e contra-atacar
    float reaction = 0.3f;    // atraso medio de percepcao (segundos)
    float telegraph = 0.55f;  // duracao base do preparo dos golpes (segundos)
    float combo = 0.2f;       // chance de encadear sequencias
    float learning = 0.0f;    // 0..1: peso atribuido aos modelos de aprendizado
    float feint = 0.0f;       // probabilidade de iniciar combo com finta
    float readSkill = 0.6f;   // acuracia na identificacao do golpe inimigo
    float prefer[NUM_PUNCH] = { 1.0f, 1.0f, 1.0f, 1.0f };
};

class OpponentAI {
public:
    enum Mode { NEUTRO, ATACANDO, DEFENDENDO, RECUPERANDO, ATORDOADO, CAIDO };
    enum AttackOutcome { OUTCOME_LANDED = 0, OUTCOME_BLOCKED = 1, OUTCOME_DODGED = 2 };

    Personality p;
    Mode mode = NEUTRO;
    std::string thought;      // estado cognitivo exibido no painel de depuracao (F1)

    int predHits = 0;
    int predTotal = 0;

    void reset();
    void update(float dt, Fighter& self, const Fighter& player);

    // Eventos observados pelo motor de combate (alimentam a adaptacao online)
    void observePlayerPunch(int handIndex, PunchType punchType, float gameTime);
    void observeMyResult(PunchType punchType, int outcome);
    void observePlayerCounter();
    void observeHitTaken(Fighter& self);

    // Consultas para telemetria / depuracao
    int predictNext(float& outProbability, int& outSampleCount) const;
    float successRate(int punchType) const { return (successesByPunch[punchType] + 1.0f) / (attemptsByPunch[punchType] + 2.0f); }
    int triesOf(int punchType) const { return static_cast<int>(attemptsByPunch[punchType]); }
    const char* modeName() const;

private:
    static constexpr int MARKOV_START_SYMBOL = 8;
    static constexpr int NUM_PLAYER_SYMBOLS = 8; // 2 maos x 4 tipos de golpe

    struct QueuedPunch {
        int handIndex;
        PunchType type;
        float delayBeforeLaunch;
        bool isFeint;
        bool isFollowUp;
        bool isCounter;
    };

    struct PendingPerception {
        int punchId;
        int playerHandIndex;
        PunchType perceivedType;
        float reactionTimeRemaining;
        bool anticipatedByMarkov;
    };

    struct DefenseWeights {
        float lateralDodge = 0.0f;
        float duck = 0.0f;
        float highGuard = 0.0f;
        float lowGuard = 0.0f;
    };

    std::deque<QueuedPunch> attackQueue;
    std::vector<PendingPerception> pendingPerceptions;
    int lastObservedPunchId[2] = { 0, 0 };

    float thinkTimer = 0.0f;
    float actionTimer = 0.0f;
    float defenseTimer = 0.0f;
    float guardTimer = 0.0f;
    float circleDirection = 1.0f;
    float circleTimer = 0.0f;
    float elapsedAiTime = 0.0f;
    float recoverTimer = 0.0f;
    bool counterQueued = false;

    float playerPressure = 0.0f;
    float recentHitsTaken = 0.0f;
    float playerBodyPunchRatio = 0.15f;

    // Modelos de aprendizado (Markov 1a ordem + UCB1)
    int transitionCounts[MARKOV_START_SYMBOL + 1][NUM_PLAYER_SYMBOLS] = {};
    int previousPlayerSymbol = MARKOV_START_SYMBOL;
    float lastPlayerPunchTime = -10.0f;
    float attemptsByPunch[NUM_PUNCH] = {};
    float successesByPunch[NUM_PUNCH] = {};
    int totalLaunchedAttacks = 0;
    int observedPlayerCounters = 0;

    int latestPrediction = -1;
    float latestPredictionProb = 0.0f;
    int latestPredictionSamples = 0;

    // Decisao tatica
    GuardMode choosePreferredGuard() const;
    PunchType chooseAttackPunchType(const Fighter& self, const Fighter& player) const;
    DefenseWeights computeDefenseWeights(PunchType incomingType, float staminaRatio) const;
    float computePunchWindupDuration(const QueuedPunch& action, const Fighter& self) const;

    void buildAttackCombo(const Fighter& self, const Fighter& player);
    void reactToIncomingPunch(Fighter& self, const Fighter& player, int playerHandIndex, PunchType incomingType);

    // Sub-etapas da atualizacao por quadro
    void decayShortTermMemory(float dt);
    void perceiveIncomingPlayerPunches(const Fighter& player);
    void processPendingPerceptions(float dt, Fighter& self, const Fighter& player);
    void tryQueueCounterAttack(Fighter& self, const Fighter& player);
    void circleAroundRing(float dt, Fighter& self);

    void updateDefendingState(float dt, Fighter& self, const Fighter& player);
    void updateAttackingState(float dt, Fighter& self);
    void updateRecoveringState(float dt, Fighter& self);
    void updateNeutralState(float dt, Fighter& self, const Fighter& player);
};
