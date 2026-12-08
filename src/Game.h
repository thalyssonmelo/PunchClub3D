// ============================================================================
//  Game.h - Orquestracao global de estados, combates, treino tatico e camera
// ============================================================================
#pragma once

#include "AI.h"
#include "Combat.h"
#include "Fighter.h"
#include <string>
#include <vector>

enum GameState {
    GS_MENU, GS_HELP, GS_SELECT, GS_PREFIGHT, GS_FIGHT, GS_ROUNDBREAK,
    GS_RESULT, GS_TRAIN, GS_TRAIN_RESULT, GS_OPTIONS
};

enum TrainFocus { TF_COMPLETE = 0, TF_DEFENSE, TF_ATTACK, NUM_TRAIN_FOCUS };

enum DefDrill {
    DRILL_NONE = -1,
    DRILL_BLOCK_HIGH = 0, // Guarda alta contra golpe na cabeca
    DRILL_SLIP,           // Esquiva lateral contra uppercut/direto
    DRILL_BLOCK_LOW,      // Guarda baixa contra golpe no corpo
    DRILL_DUCK,           // Abaixar contra gancho/direto
    DRILL_PARRY,          // Aparar (bloqueio perfeito no ultimo instante)
    NUM_DRILLS
};

// Aparencia visual do modelo hierarquico 3D
struct Appearance {
    float skin[3];
    float shorts[3];
    float gloves[3];
    float hair[3];
    int hairStyle; // 0 careca, 1 curto, 2 moicano, 3 rabo de cavalo, 4 bone
    bool beard;
    float bulk;
    bool mitts;
};

struct OpponentDef {
    const char* name;
    const char* nick;
    const char* desc;
    float forca;
    float agilidade;
    float resistencia;
    float tracking;
    Personality p;
    Appearance look;
};

struct Popup    { Vec3 pos; std::string text; float t, life; float r, g, b; };
struct Particle { Vec3 p, v; float life, maxLife; float r, g, b; };
struct Message  { std::string text; float t, life; float r, g, b; float scale; };

struct CameraState {
    Vec3 eye;
    Vec3 target;
    Vec3 up;
    float fov = 68.0f;
};

class Game {
public:
    static constexpr float ROUND_LEN = 60.0f;
    static constexpr int NUM_ROUNDS = 3;
    static constexpr int MAX_KNOCKDOWNS = 4; // 1o..3o permitem levantar; 4o = nocaute tecnico
    static constexpr float TRAIN_LEN = 45.0f;
    static constexpr int NUM_MITT_TARGETS = 6;

    GameState state = GS_MENU;
    bool paused = false;
    float gameTime = 0.0f;
    float stateTimer = 0.0f;
    int winW = 1280;
    int winH = 720;
    float fps = 60.0f;

    // Lutadores
    Fighter player;
    Fighter opp;
    OpponentAI ai;
    int oppIndex = 0;

    // Estado da luta e knockdowns
    int round = 1;
    float roundTime = 0.0f;
    int whoDown = 0; // 0 ninguem, 1 jogador, 2 adversario
    float countTimer = 0.0f;
    int count = 0;
    int getUpAt = 99;
    float mash = 0.0f;
    bool playerWon = false;
    std::string resultTitle;
    std::string resultMethod;
    std::string resultExtra;

    // Feedback sensorial e buffers de entrada
    float hitStop = 0.0f;
    float shake = 0.0f;
    float redFlash = 0.0f;
    float whiteFlash = 0.0f;
    float flashTimer = 0.0f;
    Vec3 flashPos;
    float crowdHype = 0.3f;
    float punchBuffer[2] = { 0.0f, 0.0f };
    PunchType bufferedType[2] = { RETO, RETO };
    float noStamMsgTimer = 0.0f;
    float heartbeatTimer = 0.0f;
    float pendingTKO = -1.0f;

    // Estado do treino tatico (manoplas, esquiva, bloqueio, aparada e contra-ataque)
    TrainFocus trainFocus = TF_COMPLETE;
    DefDrill curDrill = DRILL_NONE;
    PunchType coachPunch = RETO;
    int coachHand = 0;
    int drillSeq = 0;
    bool mittIsCounter = false;
    float trainTime = 0.0f;
    float trainScore = 0.0f;
    int trainHits = 0;
    int trainCombo = 0;
    int trainBest = 0;
    int trainDodges = 0;
    int trainBlocks = 0;
    int trainParries = 0;
    int trainCounters = 0;
    int trainDefCalls = 0;
    bool trainStarted = false;
    int mittTarget = -1;
    float mittTimer = 0.0f;
    float mittWindow = 1.4f;
    float mittCooldown = 0.5f;
    int mittCalls = 0;
    bool coachSwinging = false;
    std::string trainResultText;

    // Selecao de menus
    int menuSel = 0;
    int selectSel = 0;
    int optSel = 0;

    // Recursos graficos alternaveis (F1..F9)
    bool showDebug = false;
    bool shadows = true;
    bool fog = true;
    bool smooth = true;
    bool hints = true;
    bool wire = false;
    bool lighting = true;
    bool cones = true;
    bool ps1 = false;
    int crowdDrawn = 0;
    int crowdTotal = 0;

    // Estado dos dispositivos de entrada
    bool keys[256] = {};
    bool mouseL = false;
    bool mouseR = false;

    // Efeitos visuais e camera
    std::vector<Popup> popups;
    std::vector<Particle> particles;
    std::vector<Message> messages;
    CameraState cam;

    // ---- Ciclo principal e entrada ----
    void init();
    void update(float dt);
    void keyDown(unsigned char key);
    void keyUp(unsigned char key);
    void specialDown(int specialKey);
    void mouseButton(int button, bool isPressed);

    // ---- Consultas de dados e textos didaticos ----
    static int numOpponents();
    static const OpponentDef& opponentDef(int index);
    const Appearance& oppLook() const;
    static const Appearance& playerLook();
    static const Appearance& coachLook();

    static const Vec3& mittPosition(int targetIndex);
    static const char* mittLabel(int targetIndex);
    static const char* trainFocusName(TrainFocus focus);
    static const char* drillTitle(DefDrill drill);
    static const char* drillCommand(DefDrill drill);
    static const char* drillExplanation(DefDrill drill, PunchType punch);

    bool isPlayerInDrillPosture() const;
    float coachAttackProgress() const;
    int litMittHand() const;

    // ---- Criacao de efeitos visuais ----
    void addMessage(const std::string& text, float r, float g, float b, float life = 1.1f, float scale = 1.0f);
    void addPopup(const Vec3& worldPos, const std::string& text, float r, float g, float b);
    void spawnParticles(const Vec3& origin, const Vec3& direction, int count, float r, float g, float b);

private:
    void changeState(GameState nextState);

    // Fluxo de luta
    void setupFighters(int opponentIdx);
    void startFight(int opponentIdx);
    void startRound();
    void endRound();
    void finishFight(bool won, const std::string& method);
    void updateFight(float dt);
    void updateHeartbeatAudio(float dt);

    // Entrada e resolucao de combate
    void updatePlayerInput(float dt);
    void tryBufferedPunches();
    void requestPunch(int handIndex);
    void resolveHits(Fighter& attacker, Fighter& defender, bool attackerIsPlayer);
    bool resolveSingleHit(Fighter& attacker, int handIndex, Fighter& defender, bool attackerIsPlayer);
    void emitBlockedHitFeedback(const HitInfo& hitInfo, const HitResult& hitResult, bool attackerIsPlayer);
    void emitCleanHitFeedback(const Fighter& attacker, int handIndex, Fighter& defender, const HitInfo& hitInfo, const HitResult& hitResult, bool attackerIsPlayer);
    void processEvents(Fighter& attacker, Fighter& defender, bool attackerIsPlayer);

    // Knockdown
    void onKnockdown(int downedFighterId);
    int computeOpponentGetUpCount(const Fighter& downedOpponent) const;
    void standUpFighter(Fighter& fighter);
    void updateKnockdown(float dt);
    void applyKnockdownRecoveryClick();

    // Treino tatico com manoplas e defesa guiada
    void startTraining();
    void startCoachDrill();
    void spawnCounterMitt();
    void updateTraining(float dt);
    void updateMitts(float dt);
    void updateIdleMittSchedule(float dt);
    void updateActiveCoachDrill();
    bool resolveCoachDrillContacts();
    std::string diagnoseFailedDrillDefense() const;
    void resolvePlayerMittStrikes();
    void finishTraining();
    void setMittPose();

    // Opcoes de audio
    void saveOptions();
    void loadOptions();
    bool handleVolumeOptionsInput(unsigned char key, int rowCount);

    // Sub-rotinas de teclado por tela
    void handleMainMenuInput(unsigned char key, bool isConfirm);
    void handleOpponentSelectInput(unsigned char key, bool isConfirm);
    void handlePausedGameplayInput(unsigned char key);
    void handleActiveGameplayInput(unsigned char key);

    // Camera e efeitos
    void updateCamera(float dt);
    void updateOrbitCamera(float orbitAngle, float radius, float height, const Vec3& lookTarget);
    void updatePrefightCamera();
    void updateFirstPersonCamera();
    void updateEffects(float dt);
};

extern Game game;
