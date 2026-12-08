// ============================================================================
//  Textures.cpp - Geracao procedural deterministica das texturas com mipmaps
// ============================================================================
#include "Textures.h"
#include "Common.h"
#include <cstdint>
#include <cstring>
#include <vector>

namespace Textures {

bool enabled = true;

namespace {

GLuint glTextureIds[NUM_TEX] = {};

struct RgbImage {
    int width;
    int height;
    std::vector<unsigned char> pixels;

    RgbImage(int w, int h) : width(w), height(h), pixels(w * h * 3, 0) {}

    int wrappedIndex(int x, int y) const {
        const int wx = ((x % width) + width) % width;
        const int wy = ((y % height) + height) % height;
        return (wy * width + wx) * 3;
    }

    void setPixel(int x, int y, float r, float g, float b) {
        unsigned char* dst = &pixels[wrappedIndex(x, y)];
        dst[0] = static_cast<unsigned char>(clampf(r, 0.0f, 255.0f));
        dst[1] = static_cast<unsigned char>(clampf(g, 0.0f, 255.0f));
        dst[2] = static_cast<unsigned char>(clampf(b, 0.0f, 255.0f));
    }

    void getPixel(int x, int y, float& outR, float& outG, float& outB) const {
        const unsigned char* src = &pixels[wrappedIndex(x, y)];
        outR = src[0];
        outG = src[1];
        outB = src[2];
    }

    void blendPixel(int x, int y, float r, float g, float b, float alpha) {
        float curR, curG, curB;
        getPixel(x, y, curR, curG, curB);
        setPixel(x, y, lerpf(curR, r, alpha), lerpf(curG, g, alpha), lerpf(curB, b, alpha));
    }

    void drawSoftDisc(float cx, float cy, float radius, float r, float g, float b, float alpha = 1.0f) {
        for (int y = static_cast<int>(cy - radius - 1); y <= static_cast<int>(cy + radius + 1); ++y) {
            for (int x = static_cast<int>(cx - radius - 1); x <= static_cast<int>(cx + radius + 1); ++x) {
                const float dist = std::sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy));
                const float coverage = clampf(radius - dist + 0.5f, 0.0f, 1.0f);
                if (coverage > 0.0f) blendPixel(x, y, r, g, b, coverage * alpha);
            }
        }
    }

    void drawFilledEllipse(float cx, float cy, float rx, float ry, float r, float g, float b) {
        for (int y = static_cast<int>(cy - ry - 1); y <= static_cast<int>(cy + ry + 1); ++y) {
            for (int x = static_cast<int>(cx - rx - 1); x <= static_cast<int>(cx + rx + 1); ++x) {
                const float nx = (x - cx) / rx;
                const float ny = (y - cy) / ry;
                if (nx * nx + ny * ny <= 1.0f) setPixel(x, y, r, g, b);
            }
        }
    }
};

// Ruido fractal periodico 2D (garante repeticao de texturas sem costuras)
float hashGrid2D(int x, int y, int seed) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u +
                 static_cast<uint32_t>(y) * 668265263u +
                 static_cast<uint32_t>(seed) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}

float periodicValueNoise(float x, float y, int seed, int period) {
    const int x0 = static_cast<int>(std::floor(x));
    const int y0 = static_cast<int>(std::floor(y));
    const float fx = x - x0;
    const float fy = y - y0;

    auto sampleGrid = [&](int gx, int gy) {
        const int wrappedX = ((gx % period) + period) % period;
        const int wrappedY = ((gy % period) + period) % period;
        return hashGrid2D(wrappedX, wrappedY, seed);
    };

    const float smoothX = fx * fx * (3.0f - 2.0f * fx);
    const float smoothY = fy * fy * (3.0f - 2.0f * fy);
    const float row0 = lerpf(sampleGrid(x0, y0), sampleGrid(x0 + 1, y0), smoothX);
    const float row1 = lerpf(sampleGrid(x0, y0 + 1), sampleGrid(x0 + 1, y0 + 1), smoothX);
    return lerpf(row0, row1, smoothY);
}

float periodicFractalNoise(float x, float y, int seed, int basePeriod, int octaves = 4) {
    float total = 0.0f;
    float amplitude = 0.5f;
    int freq = 1;
    for (int i = 0; i < octaves; ++i) {
        total += amplitude * periodicValueNoise(x * freq, y * freq, seed + i, basePeriod * freq);
        amplitude *= 0.5f;
        freq *= 2;
    }
    return total;
}

// Fonte bitmap 5x7 embutida para logotipos nas texturas
const char* textureGlyph5x7(char ch) {
    switch (ch) {
        case 'A': return "01110100011000111111100011000110001";
        case 'B': return "11110100011000111110100011000111110";
        case 'C': return "01110100011000010000100001000101110";
        case 'D': return "11110100011000110001100011000111110";
        case 'E': return "11111100001000011110100001000011111";
        case 'F': return "11111100001000011110100001000010000";
        case 'G': return "01110100011000010111100011000101111";
        case 'H': return "10001100011000111111100011000110001";
        case 'I': return "01110001000010000100001000010001110";
        case 'J': return "00111000100001000010000101001001100";
        case 'K': return "10001100101010011000101001001010001";
        case 'L': return "10000100001000010000100001000011111";
        case 'M': return "10001110111010110101100011000110001";
        case 'N': return "10001100011100110101100111000110001";
        case 'O': return "01110100011000110001100011000101110";
        case 'P': return "11110100011000111110100001000010000";
        case 'Q': return "01110100011000110001101011001001101";
        case 'R': return "11110100011000111110101001001010001";
        case 'S': return "01111100001000001110000010000111110";
        case 'T': return "11111001000010000100001000010000100";
        case 'U': return "10001100011000110001100011000101110";
        case 'V': return "10001100011000110001100010101000100";
        case 'W': return "10001100011000110101101011010101010";
        case 'X': return "10001100010101000100010101000110001";
        case 'Y': return "10001100010101000100001000010000100";
        case 'Z': return "11111000010001000100010001000011111";
        case '0': return "01110100011001110101110011000101110";
        case '1': return "00100011000010000100001000010001110";
        case '2': return "01110100010000100010001000100011111";
        case '3': return "11111000100010000010000011000101110";
        case '4': return "00010001100101010010111110001000010";
        case '5': return "11111100001111000001000011000101110";
        case '6': return "00110010001000011110100011000101110";
        case '7': return "11111000010001000100010000100001000";
        case '8': return "01110100011000101110100011000101110";
        case '9': return "01110100011000101111000010001001100";
        case '-': return "00000000000000011111000000000000000";
        case '!': return "00100001000010000100001000000000100";
        default:  return nullptr;
    }
}

void drawBitmapString(RgbImage& img, int cursorX, int baseY, int pixelScale, const char* text, float r, float g, float b) {
    for (; *text; ++text) {
        const char* bits = textureGlyph5x7(*text);
        if (bits) {
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if (bits[row * 5 + col] != '1') continue;
                    for (int dy = 0; dy < pixelScale; ++dy) {
                        for (int dx = 0; dx < pixelScale; ++dx) {
                            img.setPixel(cursorX + col * pixelScale + dx, baseY + (6 - row) * pixelScale + dy, r, g, b);
                        }
                    }
                }
            }
        }
        cursorX += 6 * pixelScale;
    }
}

int bitmapStringWidth(const char* text, int pixelScale) {
    return static_cast<int>(std::strlen(text)) * 6 * pixelScale - pixelScale;
}

GLuint uploadMipmappedTexture(const RgbImage& img) {
    GLuint texId = 0;
    glGenTextures(1, &texId);
    glBindTexture(GL_TEXTURE_2D, texId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGB, img.width, img.height, GL_RGB, GL_UNSIGNED_BYTE, img.pixels.data());
    return texId;
}

// ---------------------------------------------------------------------------
// Geradores individuais de texturas
// ---------------------------------------------------------------------------
RgbImage generateRingCanvasTexture() {
    constexpr int SIZE = 512;
    RgbImage img(SIZE, SIZE);
    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            const float weave = ((x / 2 + y / 2) % 2) ? 1.0f : 0.93f;
            const float wear = periodicFractalNoise(x / 64.0f, y / 64.0f, 7, 8);
            const float shade = weave * (0.85f + 0.30f * wear);
            img.setPixel(x, y, 40.0f * shade, 78.0f * shade, 150.0f * shade);
            if (x < 10 || y < 10 || x >= SIZE - 10 || y >= SIZE - 10) {
                img.setPixel(x, y, 225, 225, 230);
            }
        }
    }

    const float center = SIZE * 0.5f;
    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            const float dist = std::sqrt((x - center) * (x - center) + (y - center) * (y - center));
            if (dist < 150.0f) img.blendPixel(x, y, 20, 30, 60, 0.45f);
            else if (dist < 162.0f) img.setPixel(x, y, 235, 235, 240);
            else if (dist > 168.0f && dist < 172.0f) img.setPixel(x, y, 200, 40, 40);
        }
    }

    drawBitmapString(img, static_cast<int>(center) - bitmapStringWidth("PUNCH", 7) / 2, static_cast<int>(center) + 12, 7, "PUNCH", 240, 240, 245);
    drawBitmapString(img, static_cast<int>(center) - bitmapStringWidth("CLUB 3D", 5) / 2, static_cast<int>(center) - 50, 5, "CLUB 3D", 230, 60, 50);

    for (int i = 0; i < 25; ++i) {
        img.drawSoftDisc(randf(40, SIZE - 40), randf(40, SIZE - 40), randf(3, 9), 90, 30, 40, 0.18f);
    }
    return img;
}

RgbImage generateRingApronTexture() {
    RgbImage img(512, 128);
    for (int y = 0; y < 128; ++y) {
        for (int x = 0; x < 512; ++x) {
            const float grad = 0.75f + 0.25f * (y / 128.0f);
            const float noise = 0.90f + 0.10f * periodicFractalNoise(x / 32.0f, y / 32.0f, 3, 16);
            img.setPixel(x, y, 150 * grad * noise, 18 * grad * noise, 22 * grad * noise);
            if (y < 10 || y > 117) img.setPixel(x, y, 230, 200, 60);
        }
    }
    drawBitmapString(img, 256 - bitmapStringWidth("PUNCH CLUB 3D", 6) / 2, 43, 6, "PUNCH CLUB 3D", 250, 250, 250);
    return img;
}

RgbImage generateCrowdTexture() {
    RgbImage img(512, 256);
    for (int y = 0; y < 256; ++y) {
        for (int x = 0; x < 512; ++x) img.setPixel(x, y, 14, 12, 18);
    }

    constexpr int NUM_ROWS = 5;
    for (int row = NUM_ROWS - 1; row >= 0; --row) {
        const float baseY = 18.0f + row * 48.0f;
        const float depthShade = 1.0f - row * 0.13f;
        for (float x = randf(0, 10); x < 520.0f; x += randf(20, 28)) {
            const float px = x + randf(-3, 3);
            const float py = baseY + randf(-4, 4);
            float shirtR = randf(40, 230), shirtG = randf(30, 200), shirtB = randf(30, 220);
            if (chance(0.3f)) shirtR = shirtG = shirtB = randf(30, 70);

            img.drawFilledEllipse(px, py, 11, 16, shirtR * depthShade, shirtG * depthShade, shirtB * depthShade);
            const float skinTone = randf(0.45f, 1.0f);
            img.drawSoftDisc(px, py + 21, 7.5f, 220 * skinTone * depthShade, 170 * skinTone * depthShade, 130 * skinTone * depthShade);

            if (chance(0.4f)) img.drawSoftDisc(px + randf(-2, 2), py + 26, 6, 30 * depthShade, 22 * depthShade, 18 * depthShade);
            if (chance(0.12f)) {
                const float side = chance(0.5f) ? 1.0f : -1.0f;
                for (int k = 0; k < 18; ++k) {
                    img.drawSoftDisc(px + side * (9 + k * 0.35f), py + 8 + k, 2.5f, shirtR * depthShade, shirtG * depthShade, shirtB * depthShade);
                }
            }
            if (chance(0.06f)) img.drawSoftDisc(px + 6, py + 20, 2.0f, 255, 255, 240);
        }
    }
    return img;
}

RgbImage generateWoodFloorTexture() {
    RgbImage img(256, 256);
    for (int y = 0; y < 256; ++y) {
        const int plankIdx = y / 32;
        const float plankTone = 0.75f + 0.35f * hashGrid2D(plankIdx, 0, 11);
        for (int x = 0; x < 256; ++x) {
            const float grain = std::sin((x + plankIdx * 50) * 0.08f + periodicFractalNoise(x / 32.0f, y / 8.0f, 5, 8) * 6.0f) * 0.5f + 0.5f;
            float shade = plankTone * (0.8f + 0.2f * grain);
            if (y % 32 < 2) shade *= 0.45f;
            if ((x + plankIdx * 97) % 256 < 2) shade *= 0.50f;
            img.setPixel(x, y, 120 * shade, 74 * shade, 40 * shade);
        }
    }
    return img;
}

RgbImage generateLeatherTexture() {
    RgbImage img(128, 128);
    for (int y = 0; y < 128; ++y) {
        for (int x = 0; x < 128; ++x) {
            const float v = 205.0f + 50.0f * periodicFractalNoise(x / 8.0f, y / 8.0f, 21, 16, 3);
            img.setPixel(x, y, v, v, v);
        }
    }
    return img;
}

RgbImage generateHeavyBagTexture() {
    RgbImage img(256, 256);
    for (int y = 0; y < 256; ++y) {
        for (int x = 0; x < 256; ++x) {
            float v = 190.0f + 60.0f * periodicFractalNoise(x / 16.0f, y / 16.0f, 31, 16, 3);
            if (x % 64 < 2) v *= 0.60f;
            if (y > 112 && y < 144) v *= 0.35f;
            img.setPixel(x, y, v, v, v);
        }
    }
    drawBitmapString(img, 128 - bitmapStringWidth("PC3D", 4) / 2, 180, 4, "PC3D", 250, 250, 250);
    return img;
}

RgbImage generateRoadTexture() {
    RgbImage img(256, 256);
    for (int y = 0; y < 256; ++y) {
        for (int x = 0; x < 256; ++x) {
            const float n = hashGrid2D(x, y, 41) * 0.5f + periodicFractalNoise(x / 16.0f, y / 16.0f, 43, 16) * 0.5f;
            const float v = 55.0f + 40.0f * n;
            img.setPixel(x, y, v, v, v * 1.05f);
            if (x > 124 && x < 132 && (y % 128) < 70) img.setPixel(x, y, 230, 200, 40);
            if (x < 6 || x > 249) img.setPixel(x, y, 220, 220, 220);
        }
    }
    return img;
}

RgbImage generateGrassTexture() {
    RgbImage img(128, 128);
    for (int y = 0; y < 128; ++y) {
        for (int x = 0; x < 128; ++x) {
            const float n = periodicFractalNoise(x / 8.0f, y / 8.0f, 51, 16) * 0.6f + hashGrid2D(x, y, 52) * 0.4f;
            img.setPixel(x, y, 40 + 40 * n, 100 + 70 * n, 30 + 30 * n);
        }
    }
    return img;
}

RgbImage generateChampionshipBannerTexture() {
    RgbImage img(256, 64);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 256; ++x) {
            img.setPixel(x, y, 230, 180, 30);
            if (y < 5 || y > 58) img.setPixel(x, y, 120, 20, 20);
        }
    }
    drawBitmapString(img, 128 - bitmapStringWidth("CAMPEONATO", 3) / 2, 22, 3, "CAMPEONATO", 120, 20, 20);
    return img;
}

RgbImage generateConcreteTexture() {
    RgbImage img(128, 128);
    for (int y = 0; y < 128; ++y) {
        for (int x = 0; x < 128; ++x) {
            const float n = periodicFractalNoise(x / 16.0f, y / 16.0f, 61, 8) * 0.7f + hashGrid2D(x, y, 62) * 0.3f;
            const float v = 60.0f + 50.0f * n;
            img.setPixel(x, y, v, v * 0.97f, v * 0.95f);
        }
    }
    return img;
}

} // namespace

// ============================================================================
//  Interface publica de Textures
// ============================================================================
void init() {
    std::srand(1234);
    glTextureIds[TEX_CANVAS]   = uploadMipmappedTexture(generateRingCanvasTexture());
    glTextureIds[TEX_APRON]    = uploadMipmappedTexture(generateRingApronTexture());
    glTextureIds[TEX_CROWD]    = uploadMipmappedTexture(generateCrowdTexture());
    glTextureIds[TEX_WOOD]     = uploadMipmappedTexture(generateWoodFloorTexture());
    glTextureIds[TEX_LEATHER]  = uploadMipmappedTexture(generateLeatherTexture());
    glTextureIds[TEX_BAG]      = uploadMipmappedTexture(generateHeavyBagTexture());
    glTextureIds[TEX_ROAD]     = uploadMipmappedTexture(generateRoadTexture());
    glTextureIds[TEX_GRASS]    = uploadMipmappedTexture(generateGrassTexture());
    glTextureIds[TEX_BANNER]   = uploadMipmappedTexture(generateChampionshipBannerTexture());
    glTextureIds[TEX_CONCRETE] = uploadMipmappedTexture(generateConcreteTexture());
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
}

GLuint get(TexId id) {
    return glTextureIds[id];
}

void bind(TexId id) {
    if (!enabled) {
        glDisable(GL_TEXTURE_2D);
        return;
    }
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, glTextureIds[id]);
}

void unbind() {
    glDisable(GL_TEXTURE_2D);
}

void setNearest(bool useNearest) {
    for (GLuint texId : glTextureIds) {
        glBindTexture(GL_TEXTURE_2D, texId);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, useNearest ? GL_NEAREST : GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, useNearest ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR);
    }
}

} // namespace Textures
