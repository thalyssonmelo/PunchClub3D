// ============================================================================
//  Game.h - Estado global do jogo: menus, lutas em primeira pessoa
//  (estilo Wii Sports Boxing) e modo de treinamento com manoplas.
// ============================================================================
#pragma once
#include "Fighter.h"
#include "AI.h"
#include "Combat.h"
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

// Aparencia do modelo 3D (modelagem hierarquica feita com primitivas)
struct Appearance {
    float skin[3], shorts[3], gloves[3], hair[3];
    int hairStyle;      // 0 careca, 1 curto, 2 moicano, 3 rabo de cavalo, 4 bone
    bool beard;
    float bulk;
    bool mitts;
};

struct OpponentDef {
    const char* name;
    const char* nick;
    const char* desc;
    float forca, agilidade, resistencia;
    float tracking;
    Personality p;
    Appearance look;
};

struct Popup   { Vec3 pos; std::string text; float t, life; float r, g, b; };
struct Particle{ Vec3 p, v; float life, maxLife; float r, g, b; };
struct Message { std::string text; float t, life; float r, g, b; float scale; };

struct CameraState { Vec3 eye, target, up; float fov = 68; };

class Game {
public:
    GameState state = GS_MENU;
    bool paused = false;
    float gameTime = 0, stateTimer = 0;
    int winW = 1280, winH = 720;
    float fps = 60;

    // Lutadores
    Fighter player, opp;
    OpponentAI ai;
    int oppIndex = 0;

    // Luta
    int round = 1;
    float roundTime = 0;
    static constexpr float ROUND_LEN = 60.0f;
    static constexpr int NUM_ROUNDS = 3;
    static constexpr int MAX_KNOCKDOWNS = 4; // 1o, 2o e 3o permitem levantar; 4o = nocaute tecnico
    int whoDown = 0;            // 0 ninguem, 1 jogador, 2 adversario
    float countTimer = 0; int count = 0; int getUpAt = 99;
    float mash = 0;
    bool playerWon = false;
    std::string resultTitle, resultMethod, resultExtra;
    float hitStop = 0, shake = 0, redFlash = 0, whiteFlash = 0;
    float flashTimer = 0; Vec3 flashPos;
    float crowdHype = 0.3f;
    float punchBuffer[2] = { 0, 0 }; PunchType bufferedType[2] = { RETO, RETO };
    float noStamMsgTimer = 0;
    float pendingTKO = -1;

    // Treino tatico com manoplas (ataque, esquiva, bloqueio, aparar e contra-ataque)
    static constexpr float TRAIN_LEN = 45.0f;
    TrainFocus trainFocus = TF_COMPLETE;
    DefDrill curDrill = DRILL_NONE;
    PunchType coachPunch = RETO;
    int coachHand = 0;
    int drillSeq = 0;
    bool mittIsCounter = false;
    float trainTime = 0, trainScore = 0;
    int trainHits = 0, trainCombo = 0, trainBest = 0;
    int trainDodges = 0, trainBlocks = 0, trainParries = 0, trainCounters = 0, trainDefCalls = 0;
    bool trainStarted = false;
    int mittTarget = -1; float mittTimer = 0, mittWindow = 1.4f, mittCooldown = 0.5f;
    int mittCalls = 0; bool coachSwinging = false;
    std::string trainResultText;

    // Menus
    int menuSel = 0, selectSel = 0;
    int optSel = 0;           // linha escolhida na tela de Opcoes / na pausa

    // Opcoes graficas (teclas F1..F9)
    bool showDebug = false, shadows = true, fog = true, smooth = true, hints = true;
    bool wire = false, lighting = true, cones = true;
    bool ps1 = false;         // F9: cena em baixa resolucao (estilo PS1)
    int crowdDrawn = 0, crowdTotal = 0;

    // Entrada
    bool keys[256] = {};
    bool mouseL = false, mouseR = false;

    // Efeitos
    std::vector<Popup> popups;
    std::vector<Particle> particles;
    std::vector<Message> messages;
    CameraState cam;

    // ---- ciclo ----
    void init();
    void update(float dt);
    void keyDown(unsigned char k);
    void keyUp(unsigned char k);
    void specialDown(int k);
    void mouseButton(int button, bool down);

    // ---- dados ----
    static int numOpponents();
    static const OpponentDef& opponentDef(int i);
    const Appearance& oppLook() const;
    static const Appearance& playerLook();
    static const Appearance& coachLook();
    static const char* mittLabel(int t);
    static const char* trainFocusName(TrainFocus f);
    static const char* drillTitle(DefDrill d);
    static const char* drillCommand(DefDrill d);
    static const char* drillExplanation(DefDrill d, PunchType p);
    bool isPlayerInDrillPosture() const;
    float coachAttackProgress() const; // 0..1 durante o preparo do golpe do treinador
    int litMittHand() const;   // mao do treinador com a manopla acesa (-1 nenhuma)

    // ---- efeitos ----
    void addMessage(const std::string& s, float r, float g, float b, float life = 1.1f, float scale = 1.0f);
    void addPopup(const Vec3& p, const std::string& s, float r, float g, float b);
    void spawnParticles(const Vec3& p, const Vec3& dir, int n, float r, float g, float b);

private:
    void changeState(GameState s);
    void setupFighters(int idx);
    void startFight(int idx);
    void startRound();
    void endRound();
    void finishFight(bool won, const std::string& method);
    void updateFight(float dt);
    void updatePlayerInput(float dt, bool allowPunch);
    void tryBufferedPunches(float dt, const Vec3& tgtHead, const Vec3& tgtBody);
    void processEvents(Fighter& a, Fighter& d, bool aIsPlayer);
    void resolveHits(Fighter& a, Fighter& d, bool aIsPlayer);
    void onKnockdown(int who);
    void updateKnockdown(float dt);
    void requestPunch(int hand);

    void startTraining();
    void startCoachDrill();
    void spawnCounterMitt();
    void updateTraining(float dt);
    void updateMitts(float dt);
    void finishTraining();
    void setMittPose();

    void saveOptions();
    void loadOptions();
    bool optionsKey(unsigned char k, int rows);

    void updateCamera(float dt);
    void updateEffects(float dt);
};

extern Game game;
