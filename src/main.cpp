// ============================================================================
//  main.cpp - Inicializacao da janela GLUT, callbacks e laco de tempo
// ============================================================================
#include "Audio.h"
#include "GLInclude.h"
#include "Game.h"
#include "Hud.h"
#include "Scene.h"
#include "Textures.h"
#include <cstdio>
#include <cstring>

namespace {

constexpr float FIXED_TEST_TIMESTEP = 1.0f / 60.0f;
constexpr int TIMER_INTERVAL_MS = 16;

int previousElapsedMs = 0;
int fpsSampleFrames = 0;
int fpsWindowStartMs = 0;
int targetScreenshotFrame = -1;
const char* screenshotOutputPath = "screenshot.ppm";
int renderedFrameCount = 0;

void saveFramebufferToPpm(const char* outputPath) {
    const int width = game.winW;
    const int height = game.winH;
    std::vector<unsigned char> rgbPixels(width * height * 3);

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, rgbPixels.data());

    FILE* file = std::fopen(outputPath, "wb");
    if (!file) return;
    std::fprintf(file, "P6\n%d %d\n255\n", width, height);
    for (int y = height - 1; y >= 0; --y) {
        std::fwrite(&rgbPixels[y * width * 3], 1, width * 3, file);
    }
    std::fclose(file);
}

void parseCommandLineArgs(int argc, char** argv, std::vector<std::string>& outKeyScripts) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--screenshot") == 0 && i + 2 < argc) {
            targetScreenshotFrame = std::atoi(argv[i + 1]);
            screenshotOutputPath = argv[i + 2];
            i += 2;
        } else if (std::strcmp(argv[i], "--keys") == 0 && i + 1 < argc) {
            outKeyScripts.push_back(argv[++i]);
        }
    }
}

void executeAutomatedKeySequence(const std::string& sequence) {
    size_t start = 0;
    while (start < sequence.size()) {
        size_t end = sequence.find(',', start);
        if (end == std::string::npos) end = sequence.size();
        const std::string token = sequence.substr(start, end - start);

        if (token == "enter") {
            game.keyDown(13); game.keyUp(13);
        } else if (token == "esc") {
            game.keyDown(27); game.keyUp(27);
        } else if (token.rfind("wait", 0) == 0) {
            const int frameSteps = std::atoi(token.c_str() + 4);
            for (int step = 0; step < frameSteps; ++step) game.update(FIXED_TEST_TIMESTEP);
        } else if (token.rfind("hold", 0) == 0 && token.size() > 4) {
            game.keyDown(static_cast<unsigned char>(token[4]));
        } else if (token.rfind("rel", 0) == 0 && token.size() > 3) {
            game.keyUp(static_cast<unsigned char>(token[3]));
        } else if (token.rfind("F", 0) == 0 && token.size() > 1) {
            game.specialDown(GLUT_KEY_F1 + std::atoi(token.c_str() + 1) - 1);
        } else if (!token.empty()) {
            const unsigned char ch = static_cast<unsigned char>(token[0]);
            game.keyDown(ch); game.keyUp(ch);
        }
        start = end + 1;
    }
}

void onDisplay() {
    Scene::render(game);
    Hud::render(game);

    if (renderedFrameCount == targetScreenshotFrame) {
        glFinish();
        saveFramebufferToPpm(screenshotOutputPath);
        Audio::shutdown();
        std::exit(0);
    }

    glutSwapBuffers();
    renderedFrameCount++;
}

void onReshape(int width, int height) {
    game.winW = std::max(1, width);
    game.winH = std::max(1, height);
    glViewport(0, 0, game.winW, game.winH);
}

void onTimer(int) {
    const int currentElapsedMs = glutGet(GLUT_ELAPSED_TIME);
    float dt = (currentElapsedMs - previousElapsedMs) / 1000.0f;
    previousElapsedMs = currentElapsedMs;
    if (targetScreenshotFrame >= 0) dt = FIXED_TEST_TIMESTEP;

    game.update(dt);

    fpsSampleFrames++;
    const int fpsWindowElapsed = currentElapsedMs - fpsWindowStartMs;
    if (fpsWindowElapsed >= 500) {
        game.fps = fpsSampleFrames * 1000.0f / fpsWindowElapsed;
        fpsSampleFrames = 0;
        fpsWindowStartMs = currentElapsedMs;
    }

    glutPostRedisplay();
    glutTimerFunc(TIMER_INTERVAL_MS, onTimer, 0);
}

void onKeyDown(unsigned char key, int, int) { game.keyDown(key); }
void onKeyUp(unsigned char key, int, int)   { game.keyUp(key); }
void onSpecialKey(int key, int, int)        { game.specialDown(key); }
void onMouseButton(int button, int state, int, int) {
    game.mouseButton(button, state == GLUT_DOWN);
}

} // namespace

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH | GLUT_STENCIL);
    glutInitWindowSize(1280, 720);
    glutCreateWindow("Punch Club 3D - Computacao Grafica");

    std::vector<std::string> automatedScripts;
    parseCommandLineArgs(argc, argv, automatedScripts);

    std::printf("OpenGL: %s | %s\n",
                reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
                reinterpret_cast<const char*>(glGetString(GL_VERSION)));

    Textures::init();
    Scene::init();
    Audio::init();
    game.init();

    for (const std::string& script : automatedScripts) {
        executeAutomatedKeySequence(script);
    }

    glutDisplayFunc(onDisplay);
    glutReshapeFunc(onReshape);
    glutKeyboardFunc(onKeyDown);
    glutKeyboardUpFunc(onKeyUp);
    glutSpecialFunc(onSpecialKey);
    glutMouseFunc(onMouseButton);
    glutIgnoreKeyRepeat(1);

    previousElapsedMs = fpsWindowStartMs = glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(TIMER_INTERVAL_MS, onTimer, 0);

    std::printf("Punch Club 3D iniciado. Boa luta!\n");
    glutMainLoop();
    Audio::shutdown();
    return 0;
}
