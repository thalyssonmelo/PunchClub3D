// ============================================================================
//  Hud.cpp - Interface 2D em pixel art (zero alocacoes por texto em UTF-8)
// ============================================================================
#include "Hud.h"
#include "Audio.h"
#include "GLInclude.h"
#include "Game.h"
#include "Scene.h"
#include "Textures.h"
#include <cstdio>

namespace Hud {

namespace {

float virtualWidth = 1280.0f;
float virtualHeight = 720.0f;
float hudTime = 0.0f;
float windowWidth = 1280.0f;
float windowHeight = 720.0f;

// Paleta visual
constexpr RgbColor COL_INK   = { 0.10f, 0.06f, 0.07f };
constexpr RgbColor COL_PAPER = { 0.96f, 0.95f, 0.92f };
constexpr RgbColor COL_MUTED = { 0.79f, 0.78f, 0.75f };
constexpr RgbColor COL_DIM   = { 0.45f, 0.45f, 0.50f };
constexpr RgbColor COL_RED   = { 0.91f, 0.25f, 0.16f };
constexpr RgbColor COL_BLUE  = { 0.18f, 0.48f, 1.00f };
constexpr RgbColor COL_GOLD  = { 0.96f, 0.72f, 0.00f };
constexpr RgbColor COL_GREEN = { 0.40f, 0.85f, 0.40f };
constexpr RgbColor COL_PANEL = { 0.09f, 0.08f, 0.11f };

// Escalas de pixel da fonte bitmap 5x7
constexpr int FONT_SMALL  = 2;
constexpr int FONT_MEDIUM = 3;
constexpr int FONT_LARGE  = 4;

// ---------------------------------------------------------------------------
// Primitivas 2D em estilo pixel art
// ---------------------------------------------------------------------------
void drawRect(float x, float y, float w, float h, const RgbColor& color, float alpha = 1.0f) {
    glColor4f(color.r, color.g, color.b, alpha);
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void drawBorderedBox(float x, float y, float w, float h, const RgbColor& fill,
                     float alpha = 1.0f, float border = 4.0f, float shadow = 4.0f) {
    if (shadow > 0.0f) drawRect(x + shadow, y - shadow, w, h, COL_INK, alpha);
    drawRect(x, y, w, h, COL_INK, alpha);
    drawRect(x + border, y + border, w - 2.0f * border, h - 2.0f * border, fill, alpha);
}

void drawPanel(float x, float y, float w, float h, const RgbColor& topAccent, float alpha = 0.93f) {
    drawBorderedBox(x, y, w, h, COL_PANEL, alpha);
    drawRect(x + 4.0f, y + h - 8.0f, w - 8.0f, 4.0f, topAccent, alpha);
}

void drawProgressBar(float x, float y, float w, float h, float fraction,
                     const RgbColor& fillColor, bool rightToLeft = false, float alpha = 1.0f) {
    fraction = clampf(fraction, 0.0f, 1.0f);
    drawBorderedBox(x, y, w, h, lerpColor(fillColor, COL_INK, 0.78f), alpha);

    const float innerW = w - 8.0f;
    const float innerH = h - 8.0f;
    const float filledW = std::floor(innerW * fraction);
    if (filledW < 1.0f) return;

    const float fillX = rightToLeft ? (x + 4.0f + innerW - filledW) : (x + 4.0f);
    drawRect(fillX, y + 4.0f, filledW, innerH, fillColor, alpha);

    const float highlightH = std::max(2.0f, std::floor(innerH / 4.0f));
    drawRect(fillX, y + 4.0f + innerH - highlightH, filledW, highlightH, lerpColor(fillColor, COL_PAPER, 0.45f), alpha);
    drawRect(fillX, y + 4.0f, filledW, highlightH, lerpColor(fillColor, COL_INK, 0.30f), alpha);
}

void drawSegmentedBar(float x, float y, float w, float h, float value, float maxValue, const RgbColor& color) {
    constexpr int NUM_SEGMENTS = 10;
    constexpr float GAP = 4.0f;
    const float segmentW = (w - GAP * (NUM_SEGMENTS - 1)) / NUM_SEGMENTS;
    const float filledSegments = clampf(value / maxValue, 0.0f, 1.0f) * NUM_SEGMENTS;

    for (int i = 0; i < NUM_SEGMENTS; ++i) {
        const float segX = x + i * (segmentW + GAP);
        drawRect(segX, y, segmentW, h, COL_INK);
        const float segFill = clampf(filledSegments - i, 0.0f, 1.0f);
        drawRect(segX + 2.0f, y + 2.0f, segmentW - 4.0f, h - 4.0f, lerpColor(color, COL_INK, 0.75f));
        if (segFill > 0.0f) {
            drawRect(segX + 2.0f, y + 2.0f, (segmentW - 4.0f) * segFill, h - 4.0f, color);
            drawRect(segX + 2.0f, y + h - 4.0f, (segmentW - 4.0f) * segFill, 2.0f, lerpColor(color, COL_PAPER, 0.45f));
        }
    }
}

void drawScreenVignette(float r, float g, float b, float alpha) {
    if (alpha <= 0.001f) return;
    const float margin = std::min(virtualWidth, virtualHeight) * 0.28f;
    glBegin(GL_QUADS);
    auto drawEdge = [&](float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3) {
        glColor4f(r, g, b, alpha); glVertex2f(x0, y0); glVertex2f(x1, y1);
        glColor4f(r, g, b, 0.0f);  glVertex2f(x2, y2); glVertex2f(x3, y3);
    };
    drawEdge(0, 0, virtualWidth, 0, virtualWidth - margin, margin, margin, margin);
    drawEdge(virtualWidth, virtualHeight, 0, virtualHeight, margin, virtualHeight - margin, virtualWidth - margin, virtualHeight - margin);
    drawEdge(0, virtualHeight, 0, 0, margin, margin, margin, virtualHeight - margin);
    drawEdge(virtualWidth, 0, virtualWidth, virtualHeight, virtualWidth - margin, virtualHeight - margin, virtualWidth - margin, margin);
    glEnd();
}

// ---------------------------------------------------------------------------
// Fonte bitmap 5x7 com suporte a UTF-8 em portugues (zero alocacoes por chamada)
// ---------------------------------------------------------------------------
constexpr unsigned char BITMAP_FONT[95][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},
    {0x00,0x01,0x02,0x04,0x00},{0x20,0x54,0x54,0x54,0x78},{0x7F,0x48,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x20},
    {0x38,0x44,0x44,0x48,0x7F},{0x38,0x54,0x54,0x54,0x18},{0x08,0x7E,0x09,0x01,0x02},{0x0C,0x52,0x52,0x52,0x3E},
    {0x7F,0x08,0x04,0x04,0x78},{0x00,0x44,0x7D,0x40,0x00},{0x20,0x40,0x44,0x3D,0x00},{0x7F,0x10,0x28,0x44,0x00},
    {0x00,0x41,0x7F,0x40,0x00},{0x7C,0x04,0x18,0x04,0x78},{0x7C,0x08,0x04,0x04,0x78},{0x38,0x44,0x44,0x44,0x38},
    {0x7C,0x14,0x14,0x14,0x08},{0x08,0x14,0x14,0x18,0x7C},{0x7C,0x08,0x04,0x04,0x08},{0x48,0x54,0x54,0x54,0x20},
    {0x04,0x3F,0x44,0x40,0x20},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},{0x3C,0x40,0x30,0x40,0x3C},
    {0x44,0x28,0x10,0x28,0x44},{0x0C,0x50,0x50,0x50,0x3C},{0x44,0x64,0x54,0x4C,0x44},{0x00,0x08,0x36,0x41,0x00},
    {0x00,0x00,0x7F,0x00,0x00},{0x00,0x41,0x36,0x08,0x00},{0x08,0x04,0x08,0x10,0x08},
};

struct DescenderGlyph { char ch; unsigned short cols[5]; };
constexpr DescenderGlyph DESCENDER_GLYPHS[] = {
    { 'g', { 0x038, 0x144, 0x144, 0x144, 0x0FC } },
    { 'j', { 0x080, 0x100, 0x104, 0x0FD, 0x000 } },
    { 'p', { 0x1FC, 0x044, 0x044, 0x044, 0x038 } },
    { 'q', { 0x038, 0x044, 0x044, 0x044, 0x1FC } },
    { 'y', { 0x03C, 0x140, 0x140, 0x140, 0x0FC } },
};

constexpr unsigned short DOTLESS_I_COLS[5] = { 0x00, 0x44, 0x7C, 0x40, 0x00 };
constexpr const char* ACCENT_PATTERNS[6][2] = {
    { "", "" },
    { "00010", "00100" }, // agudo
    { "01000", "00100" }, // grave
    { "00100", "01010" }, // circunflexo
    { "01101", "10010" }, // til
    { "00100", "01000" }  // cedilha
};

// Leitor incremental de codepoints UTF-8 sem alocar std::vector
unsigned nextUtf8Codepoint(const std::string& str, size_t& index) {
    const unsigned char lead = static_cast<unsigned char>(str[index]);
    if (lead < 0x80u) {
        index += 1;
        return lead;
    }
    if ((lead & 0xE0u) == 0xC0u && index + 1 < str.size()) {
        const unsigned cp = ((lead & 0x1Fu) << 6) | (static_cast<unsigned char>(str[index + 1]) & 0x3Fu);
        index += 2;
        return cp;
    }
    if ((lead & 0xF0u) == 0xE0u && index + 2 < str.size()) {
        const unsigned cp = ((lead & 0x0Fu) << 12) |
                            ((static_cast<unsigned char>(str[index + 1]) & 0x3Fu) << 6) |
                            (static_cast<unsigned char>(str[index + 2]) & 0x3Fu);
        index += 3;
        return cp;
    }
    index += 1;
    return '?';
}

unsigned decomposeAccentedChar(unsigned codepoint, int& outAccent) {
    outAccent = 0;
    struct AccentEntry { unsigned cp; char base; int accentId; };
    static constexpr AccentEntry ACCENT_MAP[] = {
        { 0xE1, 'a', 1 }, { 0xE0, 'a', 2 }, { 0xE2, 'a', 3 }, { 0xE3, 'a', 4 },
        { 0xE9, 'e', 1 }, { 0xEA, 'e', 3 }, { 0xED, 'i', 1 }, { 0xF3, 'o', 1 },
        { 0xF4, 'o', 3 }, { 0xF5, 'o', 4 }, { 0xFA, 'u', 1 }, { 0xE7, 'c', 5 },
        { 0xC1, 'A', 1 }, { 0xC0, 'A', 2 }, { 0xC2, 'A', 3 }, { 0xC3, 'A', 4 },
        { 0xC9, 'E', 1 }, { 0xCA, 'E', 3 }, { 0xCD, 'I', 1 }, { 0xD3, 'O', 1 },
        { 0xD4, 'O', 3 }, { 0xD5, 'O', 4 }, { 0xDA, 'U', 1 }, { 0xC7, 'C', 5 },
    };
    for (const AccentEntry& entry : ACCENT_MAP) {
        if (entry.cp == codepoint) {
            outAccent = entry.accentId;
            return static_cast<unsigned>(entry.base);
        }
    }
    if (codepoint == 0xAA || codepoint == 0xBA) return 'o'; // ordinais ª / º
    if (codepoint == 0xB7) return '.';
    return (codepoint >= 32 && codepoint < 127) ? codepoint : '?';
}

const unsigned short* glyphColumns(unsigned baseChar, int accentId) {
    static unsigned short glyphTable[95][5];
    static bool initialized = false;
    if (!initialized) {
        for (int i = 0; i < 95; ++i) {
            for (int col = 0; col < 5; ++col) glyphTable[i][col] = BITMAP_FONT[i][col];
        }
        for (const DescenderGlyph& desc : DESCENDER_GLYPHS) {
            for (int col = 0; col < 5; ++col) glyphTable[desc.ch - 32][col] = desc.cols[col];
        }
        initialized = true;
    }
    if (baseChar == 'i' && accentId != 0) return DOTLESS_I_COLS;
    return glyphTable[baseChar - 32];
}

void computeActiveColumnSpan(const unsigned short* cols, int& outFirstCol, int& outLastCol) {
    outFirstCol = 5;
    outLastCol = -1;
    for (int col = 0; col < 5; ++col) {
        if (cols[col] != 0) {
            outFirstCol = std::min(outFirstCol, col);
            outLastCol = std::max(outLastCol, col);
        }
    }
}

float charAdvanceWidth(unsigned codepoint, int pixelSize) {
    int accentId = 0;
    const unsigned baseChar = decomposeAccentedChar(codepoint, accentId);
    if (baseChar == ' ') return 3.0f * pixelSize;

    int firstCol, lastCol;
    computeActiveColumnSpan(glyphColumns(baseChar, accentId), firstCol, lastCol);
    if (lastCol < 0) return 3.0f * pixelSize;
    return (lastCol - firstCol + 2) * static_cast<float>(pixelSize);
}

float measureTextWidth(const std::string& str, int pixelSize) {
    float totalWidth = 0.0f;
    size_t idx = 0;
    while (idx < str.size()) {
        totalWidth += charAdvanceWidth(nextUtf8Codepoint(str, idx), pixelSize);
    }
    return std::max(0.0f, totalWidth - pixelSize);
}

void emitRawBitmapText(float cursorX, float baselineY, const std::string& str, int pixelSize) {
    glBegin(GL_QUADS);
    size_t idx = 0;
    while (idx < str.size()) {
        const unsigned cp = nextUtf8Codepoint(str, idx);
        int accentId = 0;
        const unsigned baseChar = decomposeAccentedChar(cp, accentId);
        const unsigned short* cols = glyphColumns(baseChar, accentId);

        int firstCol, lastCol;
        computeActiveColumnSpan(cols, firstCol, lastCol);

        if (baseChar != ' ' && lastCol >= 0) {
            auto emitPixelSpan = [&](int col, int row, int spanCols) {
                const float qx = cursorX + (col - firstCol) * pixelSize;
                const float qy = baselineY + (6 - row) * pixelSize;
                glVertex2f(qx, qy);
                glVertex2f(qx + spanCols * pixelSize, qy);
                glVertex2f(qx + spanCols * pixelSize, qy + pixelSize);
                glVertex2f(qx, qy + pixelSize);
            };

            for (int row = 0; row < 9; ++row) {
                for (int col = 0; col < 5;) {
                    if (!((cols[col] >> row) & 1u)) {
                        ++col;
                        continue;
                    }
                    int runLen = 1;
                    while (col + runLen < 5 && ((cols[col + runLen] >> row) & 1u)) {
                        ++runLen;
                    }
                    emitPixelSpan(col, row, runLen);
                    col += runLen;
                }
            }

            if (accentId != 0) {
                const bool isUpper = (baseChar >= 'A' && baseChar <= 'Z');
                const int startRow = (accentId == 5) ? 7 : (isUpper ? -3 : -1);
                for (int r = 0; r < 2; ++r) {
                    for (int col = 0; col < 5; ++col) {
                        if (ACCENT_PATTERNS[accentId][r][col] == '1') {
                            emitPixelSpan(col, startRow + r, 1);
                        }
                    }
                }
            }
        }
        cursorX += charAdvanceWidth(cp, pixelSize);
    }
    glEnd();
}

void drawText(float x, float y, const std::string& str, int pixelSize, const RgbColor& color,
              float alpha = 1.0f, bool withShadow = true) {
    x = std::floor(x);
    y = std::floor(y);
    if (withShadow) {
        glColor4f(COL_INK.r, COL_INK.g, COL_INK.b, alpha * 0.9f);
        emitRawBitmapText(x + pixelSize, y - pixelSize, str, pixelSize);
    }
    glColor4f(color.r, color.g, color.b, alpha);
    emitRawBitmapText(x, y, str, pixelSize);
}

void drawTextCentered(float centerX, float y, const std::string& str, int pixelSize, const RgbColor& color, float alpha = 1.0f) {
    drawText(centerX - measureTextWidth(str, pixelSize) * 0.5f, y, str, pixelSize, color, alpha);
}

void drawTextRight(float rightX, float y, const std::string& str, int pixelSize, const RgbColor& color, float alpha = 1.0f) {
    drawText(rightX - measureTextWidth(str, pixelSize), y, str, pixelSize, color, alpha);
}

void drawOutlinedTitle(float x, float y, const std::string& str, int pixelSize, const RgbColor& color,
                       float alpha = 1.0f, bool centered = true) {
    if (centered) x -= measureTextWidth(str, pixelSize) * 0.5f;
    x = std::floor(x);
    y = std::floor(y);
    const float outline = static_cast<float>(std::max(2, pixelSize / 2));

    glColor4f(COL_INK.r, COL_INK.g, COL_INK.b, alpha);
    emitRawBitmapText(x + outline * 2.0f, y - outline * 2.0f, str, pixelSize);
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
            if (dx != 0 || dy != 0) emitRawBitmapText(x + dx * outline, y + dy * outline, str, pixelSize);
        }
    }
    glColor4f(color.r, color.g, color.b, alpha);
    emitRawBitmapText(x, y, str, pixelSize);
}

std::vector<std::string> splitTextLines(const std::string& multiline) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= multiline.size()) {
        size_t end = multiline.find('\n', start);
        if (end == std::string::npos) end = multiline.size();
        lines.push_back(multiline.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

void drawMultilineText(float x, float y, const std::string& multiline, int pixelSize, float lineHeight, const RgbColor& color) {
    size_t start = 0;
    while (start <= multiline.size()) {
        size_t end = multiline.find('\n', start);
        if (end == std::string::npos) end = multiline.size();
        drawText(x, y, multiline.substr(start, end - start), pixelSize, color);
        y -= lineHeight;
        start = end + 1;
    }
}

std::vector<std::string> wrapWordsToWidth(const std::string& str, float maxWidth, int pixelSize) {
    std::vector<std::string> lines;
    std::string currentLine;
    std::string currentWord;

    auto flushWord = [&]() {
        if (currentWord.empty()) return;
        const std::string candidate = currentLine.empty() ? currentWord : (currentLine + " " + currentWord);
        if (!currentLine.empty() && measureTextWidth(candidate, pixelSize) > maxWidth) {
            lines.push_back(currentLine);
            currentLine = currentWord;
        } else {
            currentLine = candidate;
        }
        currentWord.clear();
    };

    for (char ch : str) {
        if (ch == ' ') flushWord();
        else currentWord += ch;
    }
    flushWord();
    if (!currentLine.empty()) lines.push_back(currentLine);
    return lines;
}

float badgeHeight(int pixelSize) {
    return 7.0f * pixelSize + (pixelSize * 2 + 2) * 2.0f;
}

float drawBadge(float x, float y, const std::string& label, int pixelSize, const RgbColor& bg,
                const RgbColor& fg, float alpha = 1.0f, bool alignRight = false) {
    const float pad = pixelSize * 2.0f + 2.0f;
    const float width = measureTextWidth(label, pixelSize) + pad * 2.0f;
    const float height = 7.0f * pixelSize + pad * 2.0f;
    if (alignRight) x -= width;

    drawRect(x + 4.0f, y - 4.0f, width, height, COL_INK, alpha);
    drawRect(x, y, width, height, bg, alpha);
    drawText(x + pad, y + pad, label, pixelSize, fg, alpha, false);
    return width;
}

std::string toUpperUtf8(const std::string& str) {
    std::string result;
    size_t idx = 0;
    while (idx < str.size()) {
        unsigned cp = nextUtf8Codepoint(str, idx);
        if (cp >= 'a' && cp <= 'z') cp -= 32;
        else if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) cp -= 0x20;

        if (cp < 0x80) {
            result += static_cast<char>(cp);
        } else {
            result += static_cast<char>(0xC0 | (cp >> 6));
            result += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }
    return result;
}

std::string formatFloat(const char* pattern, double val) {
    char buf[64];
    std::snprintf(buf, sizeof buf, pattern, val);
    return buf;
}

std::string formatFloat2(const char* pattern, double a, double b) {
    char buf[96];
    std::snprintf(buf, sizeof buf, pattern, a, b);
    return buf;
}

bool projectToVirtualScreen(const Vec3& worldPos, float& outX, float& outY) {
    if (!Scene::project(worldPos, outX, outY)) return false;
    outX *= virtualWidth / windowWidth;
    outY *= virtualHeight / windowHeight;
    return true;
}

// ---------------------------------------------------------------------------
// Componentes de HUD compartilhados entre luta e treino
// ---------------------------------------------------------------------------
void drawCenterMessages(const Game& gameRef) {
    float y = virtualHeight * 0.62f;
    for (const Message& msg : gameRef.messages) {
        if (msg.t < 0.0f) continue;
        const float progress = msg.t / msg.life;
        const float alpha = (progress < 0.75f) ? 1.0f : (1.0f - (progress - 0.75f) / 0.25f);
        const float popScale = 1.0f + 0.35f * std::max(0.0f, 1.0f - msg.t * 6.0f);
        const int px = std::max(3, static_cast<int>(std::lround(6.5f * msg.scale * popScale)));
        drawOutlinedTitle(virtualWidth * 0.5f, y, msg.text, px, { msg.r, msg.g, msg.b }, alpha);
        y -= 70.0f * msg.scale;
    }
}

void drawWorldPopups(const Game& gameRef) {
    for (const Popup& popup : gameRef.popups) {
        float sx, sy;
        if (!projectToVirtualScreen(popup.pos, sx, sy)) continue;
        const float alpha = 1.0f - popup.t / popup.life;
        drawTextCentered(sx, sy, popup.text, FONT_MEDIUM, { popup.r, popup.g, popup.b }, alpha);
    }
}

void drawCrosshair(const Game& gameRef) {
    const float cx = std::floor(virtualWidth * 0.5f);
    const float cy = std::floor(virtualHeight * 0.5f);
    const bool counterActive = gameRef.player.counterTimer > 0.0f;
    const RgbColor color = counterActive ? COL_GOLD : COL_PAPER;
    const float alpha = counterActive ? 1.0f : 0.5f;

    drawRect(cx - 12, cy - 2, 8, 4, color, alpha);
    drawRect(cx + 4,  cy - 2, 8, 4, color, alpha);
    drawRect(cx - 2, cy - 12, 4, 8, color, alpha);
    drawRect(cx - 2, cy + 4,  4, 8, color, alpha);

    if (counterActive) {
        const float badgeW = measureTextWidth("CONTRA-ATAQUE!", FONT_MEDIUM) + 2.0f * (FONT_MEDIUM * 2 + 2);
        drawBadge(cx - badgeW * 0.5f, cy - 60.0f, "CONTRA-ATAQUE!", FONT_MEDIUM, COL_GOLD, COL_INK);
        drawProgressBar(cx - 70.0f, cy - 82.0f, 140.0f, 14.0f, gameRef.player.counterTimer / 0.72f, COL_GOLD);
    }
}

void drawControlsFooter() {
    drawRect(0.0f, 0.0f, virtualWidth, 44.0f, COL_INK, 0.75f);
    drawTextCentered(virtualWidth * 0.5f, 26.0f,
                     "J/clique esq.: soco esquerdo   L/clique dir.: soco direito   +W uppercut   +S corpo   +A/D gancho",
                     FONT_SMALL, COL_MUTED);
    drawTextCentered(virtualWidth * 0.5f, 8.0f,
                     "Espaço: guarda (+S baixa)   A/D: inclinar   S: abaixar   F: fúria   P: pausa   H: controles",
                     FONT_SMALL, COL_MUTED);
}

void drawFooterHint(const std::string& hint) {
    drawRect(0.0f, 0.0f, virtualWidth, 34.0f, COL_INK, 0.70f);
    drawTextCentered(virtualWidth * 0.5f, 11.0f, hint, FONT_SMALL, COL_MUTED);
}

// ---------------------------------------------------------------------------
// HUD da luta oficial
// ---------------------------------------------------------------------------
void drawFighterCornerHud(const Fighter& fighter, bool isLeftCorner, const std::string& displayName) {
    constexpr float BAR_WIDTH = 416.0f;
    const float x = isLeftCorner ? 24.0f : (virtualWidth - 24.0f - BAR_WIDTH);
    const float top = virtualHeight - 24.0f;
    const RgbColor& cornerColor = isLeftCorner ? COL_RED : COL_BLUE;

    const float nameBadgeH = badgeHeight(FONT_MEDIUM);
    const std::string upperName = toUpperUtf8(displayName);
    if (isLeftCorner) drawBadge(x, top - nameBadgeH, upperName, FONT_MEDIUM, cornerColor, COL_INK);
    else              drawBadge(x + BAR_WIDTH, top - nameBadgeH, upperName, FONT_MEDIUM, cornerColor, COL_INK, 1.0f, true);

    const std::string knockdownLabel = "QUEDAS " + std::to_string(fighter.knockdowns) + "/" + std::to_string(Game::MAX_KNOCKDOWNS);
    const RgbColor kdColor = fighter.knockdowns ? COL_GOLD : COL_MUTED;
    if (isLeftCorner) drawTextRight(x + BAR_WIDTH, top - nameBadgeH + 8.0f, knockdownLabel, FONT_SMALL, kdColor);
    else              drawText(x, top - nameBadgeH + 8.0f, knockdownLabel, FONT_SMALL, kdColor);

    const float hpRatio = fighter.hp / fighter.maxHp;
    RgbColor hpBarColor = cornerColor;
    if (hpRatio < 0.25f && std::sin(hudTime * 12.0f) > 0.0f) {
        hpBarColor = lerpColor(cornerColor, COL_PAPER, 0.5f);
    }
    const float hpY = top - nameBadgeH - 12.0f - 28.0f;
    drawProgressBar(x, hpY, BAR_WIDTH, 28.0f, hpRatio, hpBarColor, !isLeftCorner);

    constexpr float STAMINA_WIDTH = 256.0f;
    const float stamY = hpY - 12.0f - 16.0f;
    const RgbColor stamColor = fighter.isStaminaDepleted() ? COL_RED : RgbColor{ 0.91f, 0.89f, 0.85f };
    drawProgressBar(isLeftCorner ? x : (x + BAR_WIDTH - STAMINA_WIDTH), stamY, STAMINA_WIDTH, 16.0f,
                    fighter.stamina / fighter.maxStamina, stamColor, !isLeftCorner);

    std::string statusText;
    RgbColor statusColor = COL_GOLD;
    if (fighter.status != ST_ACTIVE) statusText = "CAÍDO";
    else if (fighter.stunTimer > 0.0f) statusText = "ATORDOADO";
    else if (fighter.isStaminaDepleted()) { statusText = "SEM ESTAMINA"; statusColor = COL_RED; }
    else if (fighter.stamina < fighter.maxStamina * 0.18f) statusText = "POUCO FÔLEGO";
    else if (fighter.exposedTimer > 0.0f) statusText = "EXPOSTO";

    if (fighter.furyTimer > 0.0f) {
        statusText = "FÚRIA " + formatFloat("%.1fs", fighter.furyTimer);
        statusColor = { 1.0f, 0.45f, 0.10f };
    }
    if (!statusText.empty()) {
        const float statusY = stamY - 10.0f - badgeHeight(FONT_SMALL);
        if (isLeftCorner) drawBadge(x, statusY, statusText, FONT_SMALL, statusColor, COL_INK);
        else              drawBadge(x + BAR_WIDTH, statusY, statusText, FONT_SMALL, statusColor, COL_INK, 1.0f, true);
    }
}

void drawRoundClock(const Game& gameRef) {
    const int secondsRemaining = static_cast<int>(std::ceil(std::max(0.0f, gameRef.roundTime)));
    char clockText[32];
    std::snprintf(clockText, sizeof clockText, "%d:%02d", secondsRemaining / 60, secondsRemaining % 60);

    constexpr float BOX_W = 136.0f, BOX_H = 84.0f;
    const float cx = std::floor(virtualWidth * 0.5f - BOX_W * 0.5f);
    const float cy = virtualHeight - 16.0f - BOX_H;

    drawRect(cx + 4.0f, cy - 4.0f, BOX_W, BOX_H, COL_INK);
    drawRect(cx, cy, BOX_W, BOX_H, COL_PAPER);
    drawRect(cx + 4.0f, cy + 4.0f, BOX_W - 8.0f, BOX_H - 8.0f, COL_INK);
    drawTextCentered(virtualWidth * 0.5f, cy + BOX_H - 26.0f,
                     "ROUND " + std::to_string(gameRef.round) + "/" + std::to_string(Game::NUM_ROUNDS),
                     FONT_SMALL, COL_GOLD);
    drawTextCentered(virtualWidth * 0.5f, cy + 14.0f, clockText, 5, secondsRemaining <= 10 ? COL_RED : COL_PAPER);
}

void drawFuryMeter(const Game& gameRef) {
    constexpr float METER_W = 320.0f;
    const float fx = std::floor(virtualWidth * 0.5f - METER_W * 0.5f);
    const float fy = gameRef.hints ? 56.0f : 24.0f;
    const bool isFull = gameRef.player.fury >= 100.0f;

    drawText(fx, fy + 30.0f, "FÚRIA", FONT_SMALL, COL_GOLD);
    if (isFull) {
        const bool pulseOn = std::sin(hudTime * 10.0f) > 0.0f;
        drawTextRight(fx + METER_W, fy + 30.0f, "PRONTA! APERTE [F]", FONT_SMALL, pulseOn ? COL_PAPER : COL_GOLD);
    } else {
        drawTextRight(fx + METER_W, fy + 30.0f, std::to_string(static_cast<int>(gameRef.player.fury)) + "%", FONT_SMALL, COL_MUTED);
    }

    const RgbColor barColor = isFull
        ? lerpColor(COL_GOLD, COL_PAPER, std::sin(hudTime * 10.0f) > 0.0f ? 0.35f : 0.0f)
        : COL_GOLD;
    drawProgressBar(fx, fy, METER_W, 22.0f, gameRef.player.fury / 100.0f, barColor);
}

void drawKnockdownOverlay(const Game& gameRef) {
    if (gameRef.whoDown == 1) {
        drawRect(0.0f, 0.0f, virtualWidth, virtualHeight, COL_INK, 0.30f);
        drawOutlinedTitle(virtualWidth * 0.5f, virtualHeight * 0.30f + 10.0f,
                          "LEVANTE! CLIQUE RÁPIDO OU APERTE J / L!", FONT_LARGE, COL_GOLD);
        drawProgressBar(virtualWidth * 0.5f - 200.0f, virtualHeight * 0.30f - 40.0f, 400.0f, 28.0f, gameRef.mash, COL_GREEN);
    }
    if (gameRef.whoDown != 0 && gameRef.pendingTKO < 0.0f) {
        drawTextCentered(virtualWidth * 0.5f, virtualHeight * 0.22f - 10.0f,
                         "CONTAGEM: " + std::to_string(gameRef.count), FONT_MEDIUM, COL_PAPER);
    }
}

void drawFightHud(const Game& gameRef) {
    const float lowHpVignette = (gameRef.player.hp < gameRef.player.maxHp * 0.3f)
        ? (0.25f + 0.15f * std::sin(hudTime * 6.0f))
        : 0.0f;
    drawScreenVignette(0.8f, 0.0f, 0.0f, std::max(gameRef.redFlash * 0.8f, lowHpVignette));
    if (gameRef.player.furyTimer > 0.0f) {
        drawScreenVignette(1.0f, 0.3f, 0.0f, 0.35f + 0.10f * std::sin(hudTime * 12.0f));
    }
    if (gameRef.whiteFlash > 0.0f) {
        drawRect(0.0f, 0.0f, virtualWidth, virtualHeight, COL_PAPER, gameRef.whiteFlash * 0.6f);
    }

    drawFighterCornerHud(gameRef.player, true, "Você");
    drawFighterCornerHud(gameRef.opp, false, gameRef.opp.name);
    drawRoundClock(gameRef);
    drawFuryMeter(gameRef);
    drawCrosshair(gameRef);
    drawKnockdownOverlay(gameRef);
    if (gameRef.hints) drawControlsFooter();
}

// ---------------------------------------------------------------------------
// Painel de depuracao (F1)
// ---------------------------------------------------------------------------
void drawDebugPanel(const Game& gameRef) {
    constexpr float PANEL_W = 600.0f, PANEL_H = 360.0f;
    const float x = virtualWidth - 24.0f - PANEL_W;
    const float y = virtualHeight - 150.0f - PANEL_H;
    drawPanel(x, y, PANEL_W, PANEL_H, COL_GOLD, 0.88f);

    float lineY = y + PANEL_H - 34.0f;
    auto addLine = [&](const std::string& str, const RgbColor& col = COL_PAPER) {
        drawText(x + 16.0f, lineY, str, FONT_SMALL, col);
        lineY -= 19.0f;
    };

    addLine("DEPURAÇÃO (F1)", COL_GOLD);
    addLine(formatFloat("FPS: %.0f", gameRef.fps));
    addLine(std::string("Sombras F2: ") + (gameRef.shadows ? "on" : "off") +
            "   Neblina F3: " + (gameRef.fog ? "on" : "off") +
            "   Smooth F4: " + (gameRef.smooth ? "on" : "off"));
    addLine(std::string("Texturas F5: ") + (Textures::enabled ? "on" : "off") +
            "   Luz F6: " + (gameRef.lighting ? "on" : "off") +
            "   Arame F7: " + (gameRef.wire ? "on" : "off"));
    addLine(std::string("Cones de luz F8: ") + (gameRef.cones ? "on" : "off") +
            "   PS1 F9: " + (gameRef.ps1 ? "on" : "off") +
            "   Som (M): " + (Audio::isMuted() ? "mudo" : (Audio::available() ? "on" : "indisp.")));
    addLine("Arquibancada visível (frustum): " + std::to_string(gameRef.crowdDrawn) + "/" + std::to_string(gameRef.crowdTotal));

    if (gameRef.state == GS_FIGHT) {
        lineY -= 6.0f;
        addLine(std::string("IA - estado: ") + gameRef.ai.modeName(), COL_GOLD);
        addLine("pensa: " + gameRef.ai.thought);
        float predProb = 0.0f;
        int sampleCount = 0;
        const int pred = gameRef.ai.predictNext(predProb, sampleCount);
        addLine(pred >= 0
            ? (std::string("Markov: próximo golpe = ") + punchName(static_cast<PunchType>(pred)) +
               formatFloat(" (p=%.2f)", predProb) + "  n=" + std::to_string(sampleCount))
            : "Markov: sem dados");
        addLine(gameRef.ai.predTotal > 0
            ? formatFloat2("Acurácia da previsão: %.0f%% de %.0f",
                           100.0 * gameRef.ai.predHits / gameRef.ai.predTotal,
                           static_cast<double>(gameRef.ai.predTotal))
            : "Acurácia da previsão: -");
        addLine("Taxa de sucesso dos golpes da IA (UCB1):");
        for (int t = 0; t < NUM_PUNCH; ++t) {
            addLine(std::string("   ") + punchName(static_cast<PunchType>(t)) +
                    formatFloat(": %.2f", gameRef.ai.successRate(t)) +
                    "  (" + std::to_string(gameRef.ai.triesOf(t)) + " tentativas)");
        }
        addLine(formatFloat2("Aprendizado: %.1f  Reação: %.2fs", gameRef.ai.p.learning, gameRef.ai.p.reaction));
    }
}

// ---------------------------------------------------------------------------
// Menus, opcoes, selecao de adversario e telas de resultado
// ---------------------------------------------------------------------------
void drawMainMenuScreen(const Game& gameRef) {
    drawRect(0.0f, 0.0f, 640.0f, virtualHeight, COL_INK, 0.60f);
    constexpr float LEFT_X = 64.0f;

    drawText(LEFT_X, virtualHeight - 72.0f, "TRABALHO FINAL - COMPUTAÇÃO GRÁFICA", FONT_SMALL, COL_MUTED);
    drawOutlinedTitle(LEFT_X, virtualHeight - 170.0f, "PUNCH", 12, COL_PAPER, 1.0f, false);
    drawOutlinedTitle(LEFT_X, virtualHeight - 270.0f, "CLUB", 12, COL_PAPER, 1.0f, false);

    const float badgeX = LEFT_X + measureTextWidth("CLUB", 12) + 28.0f;
    const float badgeW = measureTextWidth("3D", 9) + 36.0f;
    drawRect(badgeX + 6.0f, virtualHeight - 288.0f, badgeW, 9.0f * 7.0f + 28.0f, COL_INK);
    drawRect(badgeX, virtualHeight - 282.0f, badgeW, 9.0f * 7.0f + 28.0f, COL_RED);
    drawText(badgeX + 18.0f, virtualHeight - 268.0f, "3D", 9, COL_INK, 1.0f, false);
    drawText(LEFT_X, virtualHeight - 318.0f, "Boxe estratégico em primeira pessoa. Tempo, defesa e precisão.", FONT_SMALL, COL_MUTED);

    static constexpr const char* MENU_ITEMS[5] = { "LUTAR", "TREINO DE MANOPLAS", "COMO JOGAR", "OPÇÕES", "SAIR" };
    float itemY = virtualHeight - 392.0f;
    for (int i = 0; i < 5; ++i) {
        char indexLabel[8];
        std::snprintf(indexLabel, sizeof indexLabel, "%02d", i + 1);
        if (gameRef.menuSel == i) {
            drawRect(LEFT_X - 10.0f, itemY - 18.0f, 470.0f, 46.0f, COL_INK);
            drawRect(LEFT_X - 16.0f, itemY - 12.0f, 470.0f, 46.0f, COL_RED);
            drawText(LEFT_X, itemY, indexLabel, FONT_SMALL, lerpColor(COL_RED, COL_INK, 0.6f), 1.0f, false);
            drawText(LEFT_X + 44.0f, itemY, MENU_ITEMS[i], FONT_MEDIUM, COL_INK, 1.0f, false);
            drawText(LEFT_X + 418.0f, itemY, ">", FONT_MEDIUM, COL_INK, 1.0f, false);
        } else {
            drawText(LEFT_X, itemY, indexLabel, FONT_SMALL, COL_DIM);
            drawText(LEFT_X + 44.0f, itemY, MENU_ITEMS[i], FONT_MEDIUM, COL_PAPER);
        }
        itemY -= 52.0f;
    }
    drawFooterHint("W/S ou setas: navegar   Enter: escolher   M: som   F1: depuração   F2-F9: recursos gráficos");
}

void drawVolumeChannelRows(const Game& gameRef, float x, float y, float w, bool includeBackRow) {
    static constexpr const char* CHANNEL_NAMES[NUM_VOL] = { "VOLUME GERAL", "EFEITOS", "TORCIDA" };
    static constexpr RgbColor CHANNEL_COLORS[NUM_VOL] = { COL_PAPER, COL_RED, COL_BLUE };
    const int rowCount = NUM_VOL + (includeBackRow ? 1 : 0);

    for (int i = 0; i < rowCount; ++i) {
        const float rowY = y - i * 64.0f;
        const bool selected = (gameRef.optSel == i);
        if (selected) {
            drawRect(x + 4.0f, rowY - 52.0f, w, 48.0f, COL_INK);
            drawRect(x, rowY - 48.0f, w, 48.0f, lerpColor(COL_PANEL, COL_RED, 0.35f));
            drawRect(x, rowY - 48.0f, 6.0f, 48.0f, COL_RED);
        }
        if (i == NUM_VOL) {
            drawText(x + 24.0f, rowY - 32.0f, "VOLTAR", FONT_MEDIUM, selected ? COL_PAPER : COL_MUTED);
            continue;
        }

        const float vol = Audio::volume(static_cast<VolumeChannel>(i));
        drawText(x + 24.0f, rowY - 32.0f, CHANNEL_NAMES[i], FONT_MEDIUM, selected ? COL_PAPER : COL_MUTED);
        const float barX = x + 300.0f;
        const float barW = w - 430.0f;
        if (selected) drawText(barX - 26.0f, rowY - 32.0f, "<", FONT_MEDIUM, COL_GOLD);
        drawSegmentedBar(barX, rowY - 35.0f, barW, 22.0f, vol, 1.0f, CHANNEL_COLORS[i]);
        if (selected) drawText(barX + barW + 10.0f, rowY - 32.0f, ">", FONT_MEDIUM, COL_GOLD);
        drawTextRight(x + w - 16.0f, rowY - 32.0f,
                      std::to_string(static_cast<int>(std::lround(vol * 100.0f))) + "%",
                      FONT_MEDIUM, vol > 0.0f ? COL_PAPER : COL_DIM);
    }
    if (Audio::isMuted()) {
        drawTextCentered(x + w * 0.5f, y - rowCount * 64.0f - 16.0f,
                         "SOM DESLIGADO (aperte M para ligar)", FONT_SMALL, COL_GOLD);
    }
}

void drawOptionsScreen(const Game& gameRef) {
    drawRect(0.0f, 0.0f, virtualWidth, virtualHeight, COL_INK, 0.45f);
    drawOutlinedTitle(virtualWidth * 0.5f, virtualHeight - 110.0f, "OPÇÕES", 7, COL_GOLD);

    constexpr float PANEL_W = 760.0f, PANEL_H = 360.0f, PANEL_Y = 170.0f;
    const float panelX = std::floor(virtualWidth * 0.5f - PANEL_W * 0.5f);
    drawPanel(panelX, PANEL_Y, PANEL_W, PANEL_H, COL_GOLD);
    drawText(panelX + 24.0f, PANEL_Y + PANEL_H - 40.0f, "SOM", FONT_MEDIUM, COL_GOLD);
    drawVolumeChannelRows(gameRef, panelX + 24.0f, PANEL_Y + PANEL_H - 64.0f, PANEL_W - 48.0f, true);
    drawFooterHint("W/S: escolher   A/D ou setas: diminuir/aumentar   M: liga/desliga o som   ESC: voltar");
}

void drawHelpScreen() {
    drawRect(0.0f, 0.0f, virtualWidth, virtualHeight, COL_INK, 0.55f);
    drawPanel(24.0f, 48.0f, virtualWidth - 48.0f, virtualHeight - 72.0f, COL_GOLD);
    drawOutlinedTitle(virtualWidth * 0.5f, virtualHeight - 82.0f, "COMO JOGAR", 5, COL_GOLD);

    const std::string leftColumn =
        "ATAQUE CADENCIADO (o golpe depende da postura):\n"
        "  J / clique esquerdo .... soco com a mão esquerda\n"
        "  L / clique direito ..... soco com a mão direita\n"
        "  parado + soco .......... DIRETO (preciso, econômico)\n"
        "  segurando A ou D ....... GANCHO (arco lateral)\n"
        "  segurando W ............ UPPERCUT (pesado, lento)\n"
        "  segurando S ............ CORPO (drena estamina)\n"
        "\n"
        "DEFESA:\n"
        "  Espaço ......... guarda alta (protege a cabeça)\n"
        "  Espaço + S ..... guarda baixa (protege o corpo)\n"
        "  A / D .......... inclinar (esquiva lateral)\n"
        "  S .............. abaixar (esquiva diretos/ganchos)\n"
        "  Não é possível socar com a guarda fechada!\n"
        "\n"
        "COR DAS LUVAS DO ADVERSÁRIO (único indicador):\n"
        "  branco = direto   amarelo = gancho\n"
        "  vermelho = uppercut   azul = corpo\n"
        "  Observe a luva e saia da linha no tempo certo!";

    const std::string rightColumn =
        "ESTRATÉGIA E ESTAMINA:\n"
        "  ESTAMINA: recupera lentamente. Ao chegar a ZERO,\n"
        "     você NÃO pode desferir golpes nem causar dano!\n"
        "  CONTRA-ATAQUE: esquive e responda rápido = x1.45\n"
        "  APARAR: guarda no último instante atordoa o rival\n"
        "  Golpe no vazio deixa quem errou EXPOSTO (x1.20)\n"
        "\n"
        "FÚRIA E KNOCKDOWNS:\n"
        "  FÚRIA (F): evolução gradual acertando e esquivando.\n"
        "     Sofrer um KNOCKDOWN zera toda a fúria acumulada!\n"
        "  KNOCKDOWN: clique rápido ou aperte J/L para levantar.\n"
        "     O 2º e o 3º knockdowns exigem muito mais cliques!\n"
        "     4 quedas = nocaute técnico. 3 rounds de 60s.\n"
        "\n"
        "MODOS DE JOGO:\n"
        "  LUTAR: enfrente 5 rivais com IA adaptativa (Markov +\n"
        "     UCB1) que ajusta guarda alta/baixa e esquivas.\n"
        "  TREINO TÁTICO: pratique manoplas, esquivas, guarda\n"
        "     alta/baixa, aparadas e contra-ataques (TAB muda foco).";

    drawMultilineText(56.0f, virtualHeight - 138.0f, leftColumn, FONT_SMALL, 22.0f, COL_PAPER);
    drawMultilineText(virtualWidth * 0.5f + 16.0f, virtualHeight - 138.0f, rightColumn, FONT_SMALL, 22.0f, COL_PAPER);
    drawTextCentered(virtualWidth * 0.5f, 72.0f, "Enter ou ESC para voltar", FONT_MEDIUM, COL_GOLD);
}

void drawAttributeRow(float x, float y, float w, const std::string& label, float val, float maxVal, const RgbColor& color) {
    drawText(x, y, label, FONT_SMALL, COL_MUTED);
    drawTextRight(x + w, y, formatFloat("%.1f", val), FONT_SMALL, COL_PAPER);
    drawSegmentedBar(x + 150.0f, y - 3.0f, w - 206.0f, 18.0f, val, maxVal, color);
}

void drawOpponentCard(const OpponentDef& def, float x, float y, float w, float h, const std::string& header) {
    drawPanel(x, y, w, h, COL_BLUE);
    const float textX = x + 24.0f;
    const float topY = y + h - 40.0f;

    drawText(textX, topY, header, FONT_SMALL, { 0.56f, 0.71f, 1.0f });
    drawOutlinedTitle(textX, topY - 50.0f, def.name, 5, COL_PAPER, 1.0f, false);
    drawText(textX, topY - 76.0f, std::string("\"") + def.nick + "\"", FONT_SMALL, COL_GOLD);

    const bool isWide = (w >= 700.0f);
    const float statsX = isWide ? (x + w * 0.5f) : textX;
    const float statsW = isWide ? (w * 0.5f - 24.0f) : (w - 48.0f);
    const float statsY = isWide ? (topY - 6.0f) : (topY - 140.0f);

    const std::vector<std::string> descLines = wrapWordsToWidth(def.desc, isWide ? (w * 0.5f - 60.0f) : (w - 48.0f), FONT_SMALL);
    float descY = topY - 104.0f;
    for (const std::string& line : descLines) {
        drawText(textX, descY, line, FONT_SMALL, COL_MUTED);
        descY -= 20.0f;
    }

    drawAttributeRow(statsX, statsY, statsW, "Força", def.forca, 10.0f, COL_RED);
    drawAttributeRow(statsX, statsY - 30.0f, statsW, "Agilidade", def.agilidade, 10.0f, { 0.3f, 0.75f, 1.0f });
    drawAttributeRow(statsX, statsY - 60.0f, statsW, "Resistência", def.resistencia, 10.0f, COL_GREEN);
    drawText(statsX, statsY - 96.0f, formatFloat("Defesa: %.0f%%", def.p.defense * 100.0f), FONT_SMALL, COL_GREEN);
    drawText(statsX + 180.0f, statsY - 96.0f, formatFloat("Adaptação da IA: %.0f%%", def.p.learning * 100.0f), FONT_SMALL, COL_PAPER);
}

void drawSelectScreen(const Game& gameRef) {
    drawRect(0.0f, 0.0f, virtualWidth, virtualHeight, COL_INK, 0.35f);
    drawOutlinedTitle(virtualWidth * 0.5f, virtualHeight - 110.0f, "ESCOLHA O ADVERSÁRIO", 6, COL_GOLD);

    const OpponentDef& def = Game::opponentDef(gameRef.selectSel);
    drawOpponentCard(def, virtualWidth * 0.5f - 320.0f, 170.0f, 640.0f, 300.0f,
                     "ADVERSÁRIO " + std::to_string(gameRef.selectSel + 1) + "/" + std::to_string(Game::numOpponents()));
    drawTextCentered(virtualWidth * 0.5f, 100.0f, "<  A / D  >   escolher      Enter: lutar      ESC: voltar", FONT_MEDIUM, COL_PAPER);
    drawFooterHint("3 rounds de 60 segundos  |  Gerencie sua estamina e observe as cores das luvas");
}

void drawPrefightScreen(const Game& gameRef) {
    const OpponentDef& def = Game::opponentDef(gameRef.oppIndex);
    const float alpha = clampf(gameRef.stateTimer * 2.0f, 0.0f, 1.0f);

    drawRect(0.0f, virtualHeight - 140.0f, virtualWidth, 140.0f, COL_INK, 0.75f * alpha);
    drawRect(0.0f, virtualHeight - 144.0f, virtualWidth, 4.0f, COL_GOLD, alpha);
    drawRect(0.0f, 0.0f, virtualWidth, 110.0f, COL_INK, 0.75f * alpha);
    drawRect(0.0f, 110.0f, virtualWidth, 4.0f, COL_GOLD, alpha);

    drawOutlinedTitle(virtualWidth * 0.25f, virtualHeight - 92.0f, "VOCÊ", 7, COL_RED, alpha);
    drawOutlinedTitle(virtualWidth * 0.50f, virtualHeight - 96.0f, "VS", 8, COL_GOLD, alpha);
    drawOutlinedTitle(virtualWidth * 0.75f, virtualHeight - 92.0f, def.name, 7, COL_BLUE, alpha);

    const Fighter& player = gameRef.player;
    drawTextCentered(virtualWidth * 0.25f, virtualHeight - 124.0f,
                     formatFloat2("Força %.1f   Agilidade %.1f", player.forca, player.agilidade) +
                     formatFloat("   Resistência %.1f", player.resistencia),
                     FONT_SMALL, COL_MUTED, alpha);
    drawTextCentered(virtualWidth * 0.75f, virtualHeight - 124.0f, std::string("\"") + def.nick + "\"", FONT_SMALL, COL_GOLD, alpha);
    drawTextCentered(virtualWidth * 0.50f, 64.0f, "Combate Oficial   |   3 rounds de 60 segundos", FONT_MEDIUM, COL_PAPER, alpha);
    drawTextCentered(virtualWidth * 0.50f, 30.0f, "Enter para pular", FONT_SMALL, COL_MUTED, alpha);
}

void drawMirroredStatsTable(const Game& gameRef, float x, float y, float w) {
    const Fighter& player = gameRef.player;
    const Fighter& opp = gameRef.opp;

    drawRect(x, y + 2.0f, 12.0f, 12.0f, COL_RED);
    drawText(x + 20.0f, y, "VOCÊ", FONT_MEDIUM, COL_PAPER);
    drawTextCentered(x + w * 0.5f, y + 2.0f, "ESTATÍSTICAS", FONT_SMALL, COL_MUTED);
    drawRect(x + w - 12.0f, y + 2.0f, 12.0f, 12.0f, COL_BLUE);
    drawTextRight(x + w - 20.0f, y, toUpperUtf8(opp.name), FONT_MEDIUM, COL_PAPER);

    auto drawComparisonRow = [&](const std::string& label, float valA, float valB,
                                 const std::string& textA, const std::string& textB, float rowY) {
        drawTextCentered(x + w * 0.5f, rowY, label, FONT_SMALL, COL_MUTED);
        drawText(x, rowY, textA, FONT_MEDIUM, valA > valB ? COL_PAPER : COL_MUTED);
        drawTextRight(x + w, rowY, textB, FONT_MEDIUM, valB > valA ? COL_PAPER : COL_MUTED);

        const float maxVal = std::max(std::max(valA, valB), 1.0f);
        const float halfW = w * 0.5f - 2.0f;
        drawRect(x, rowY - 12.0f, halfW, 6.0f, COL_INK, 0.8f);
        drawRect(x + w - halfW, rowY - 12.0f, halfW, 6.0f, COL_INK, 0.8f);
        drawRect(x + halfW - halfW * (valA / maxVal), rowY - 12.0f, halfW * (valA / maxVal), 6.0f, COL_RED);
        drawRect(x + w - halfW, rowY - 12.0f, halfW * (valB / maxVal), 6.0f, COL_BLUE);
    };

    auto accuracyVal = [](const Fighter& f) { return f.thrown ? (100.0f * f.landed / f.thrown) : 0.0f; };
    auto accuracyStr = [](const Fighter& f) { return f.thrown ? (std::to_string(100 * f.landed / f.thrown) + "%") : std::string("-"); };

    float rowY = y - 40.0f;
    constexpr float ROW_STEP = 36.0f;
    drawComparisonRow("Golpes lançados", static_cast<float>(player.thrown), static_cast<float>(opp.thrown), std::to_string(player.thrown), std::to_string(opp.thrown), rowY); rowY -= ROW_STEP;
    drawComparisonRow("Golpes conectados", static_cast<float>(player.landed), static_cast<float>(opp.landed), std::to_string(player.landed), std::to_string(opp.landed), rowY); rowY -= ROW_STEP;
    drawComparisonRow("Precisão", accuracyVal(player), accuracyVal(opp), accuracyStr(player), accuracyStr(opp), rowY); rowY -= ROW_STEP;
    drawComparisonRow("Dano causado", player.damageDealt, opp.damageDealt, std::to_string(static_cast<int>(player.damageDealt)), std::to_string(static_cast<int>(opp.damageDealt)), rowY); rowY -= ROW_STEP;
    drawComparisonRow("Golpes bloqueados", static_cast<float>(player.blockedHits), static_cast<float>(opp.blockedHits), std::to_string(player.blockedHits), std::to_string(opp.blockedHits), rowY); rowY -= ROW_STEP;
    drawComparisonRow("Esquivas", static_cast<float>(player.dodges), static_cast<float>(opp.dodges), std::to_string(player.dodges), std::to_string(opp.dodges), rowY); rowY -= ROW_STEP;
    drawComparisonRow("Contra-ataques", static_cast<float>(player.counters), static_cast<float>(opp.counters), std::to_string(player.counters), std::to_string(opp.counters), rowY); rowY -= ROW_STEP;
    drawComparisonRow("Quedas sofridas", static_cast<float>(player.knockdowns), static_cast<float>(opp.knockdowns), std::to_string(player.knockdowns), std::to_string(opp.knockdowns), rowY);
}

void drawRoundBreakScreen(const Game& gameRef) {
    drawRect(0.0f, 0.0f, virtualWidth, virtualHeight, COL_INK, 0.40f);
    drawOutlinedTitle(virtualWidth * 0.5f, virtualHeight - 100.0f, "FIM DO ROUND " + std::to_string(gameRef.round), 6, COL_GOLD);
    drawPanel(virtualWidth * 0.5f - 290.0f, 140.0f, 580.0f, 400.0f, COL_PAPER);
    drawMirroredStatsTable(gameRef, virtualWidth * 0.5f - 260.0f, 490.0f, 520.0f);
    drawTextCentered(virtualWidth * 0.5f, 96.0f,
                     formatFloat("Próximo round em %.0f s   (Enter para começar já)", std::max(0.0f, 6.0f - gameRef.stateTimer)),
                     FONT_MEDIUM, COL_PAPER);
    drawTextCentered(virtualWidth * 0.5f, 64.0f, "No intervalo você recupera 22% da vida perdida e todo o fôlego.", FONT_SMALL, COL_MUTED);
}

void drawResultScreen(const Game& gameRef) {
    drawRect(0.0f, 0.0f, virtualWidth, virtualHeight, COL_INK, 0.40f);
    drawOutlinedTitle(virtualWidth * 0.5f, virtualHeight - 112.0f, gameRef.resultTitle, 9, gameRef.playerWon ? COL_GOLD : COL_RED);
    drawTextCentered(virtualWidth * 0.5f, virtualHeight - 150.0f, gameRef.resultMethod, FONT_LARGE, COL_PAPER);
    drawTextCentered(virtualWidth * 0.5f, virtualHeight - 180.0f, gameRef.resultExtra, FONT_MEDIUM, COL_GOLD);
    drawPanel(virtualWidth * 0.5f - 290.0f, 100.0f, 580.0f, 400.0f, COL_PAPER);
    drawMirroredStatsTable(gameRef, virtualWidth * 0.5f - 260.0f, 450.0f, 520.0f);
    if (gameRef.stateTimer > 1.0f && std::sin(hudTime * 4.0f) > -0.3f) {
        drawTextCentered(virtualWidth * 0.5f, 50.0f, "Enter para continuar", FONT_MEDIUM, COL_PAPER);
    }
}

// ---------------------------------------------------------------------------
// HUD didatico do Treino Tatico
// ---------------------------------------------------------------------------
RgbColor hudTelegraphColor(PunchType type) {
    const RgbColor base = punchTelegraphColor(type);
    return (type == RETO) ? COL_PAPER : base;
}

void drawTrainingDefenseGuide(const Game& gameRef) {
    constexpr float GUIDE_W = 356.0f, GUIDE_H = 262.0f;
    const float gx = virtualWidth - 24.0f - GUIDE_W;
    const float gtop = virtualHeight - 112.0f;
    drawPanel(gx, gtop - GUIDE_H, GUIDE_W, GUIDE_H, COL_GOLD, 0.92f);
    drawText(gx + 18.0f, gtop - 32.0f, "GUIA DE DEFESA (COR DA LUVA)", FONT_SMALL, COL_GOLD);

    struct DefenseGuideRow { PunchType punch; const char* gloveLabel; const char* defenseKeys; };
    static constexpr DefenseGuideRow GUIDE_ROWS[4] = {
        { RETO,   "BRANCO  (Direto)",   "Espaço  |  A/D  |  S" },
        { GANCHO, "AMARELO (Gancho)",   "Espaço  |  S  |  A/D" },
        { UPPER,  "VERMELHO (Upper)",   "A ou D  (NÃO use S!)" },
        { CORPO,  "AZUL    (Corpo)",    "Espaço + S (baixa)" },
    };

    for (int i = 0; i < 4; ++i) {
        const float rowY = gtop - 52.0f - i * 50.0f;
        const bool isActive = gameRef.coachSwinging && gameRef.coachPunch == GUIDE_ROWS[i].punch;
        const RgbColor swatchCol = hudTelegraphColor(GUIDE_ROWS[i].punch);
        if (isActive) {
            drawRect(gx + 10.0f, rowY - 36.0f, GUIDE_W - 20.0f, 44.0f, lerpColor(COL_PANEL, swatchCol, 0.28f));
            drawRect(gx + 10.0f, rowY - 36.0f, 6.0f, 44.0f, swatchCol);
        }
        drawRect(gx + 24.0f, rowY - 28.0f, 20.0f, 24.0f, COL_INK);
        drawRect(gx + 22.0f, rowY - 26.0f, 20.0f, 24.0f, swatchCol);
        drawText(gx + 52.0f, rowY - 10.0f, GUIDE_ROWS[i].gloveLabel, FONT_SMALL, isActive ? COL_PAPER : COL_MUTED);
        drawText(gx + 52.0f, rowY - 29.0f, GUIDE_ROWS[i].defenseKeys, FONT_SMALL, isActive ? COL_GOLD : COL_PAPER);
    }
}

void drawTrainingHeader(const Game& gameRef, const RgbColor& accent) {
    const float width = std::min(virtualWidth - 48.0f, 1232.0f);
    const float leftX = virtualWidth * 0.5f - width * 0.5f;
    drawPanel(leftX, virtualHeight - 96.0f, width, 80.0f, accent);
    drawText(leftX + 24.0f, virtualHeight - 48.0f, "TREINO TÁTICO - ATAQUE, ESQUIVA E BLOQUEIO", FONT_MEDIUM, COL_GOLD);
    drawBadge(leftX + width - 20.0f, virtualHeight - 56.0f,
              std::string("[TAB] ") + Game::trainFocusName(gameRef.trainFocus),
              FONT_SMALL, accent, COL_INK, 1.0f, true);

    const char* subtitle = (gameRef.trainFocus == TF_DEFENSE)
        ? "Modo Defesa: observe a cor da luva do treinador, execute a defesa pedida e aproveite a janela de contra-ataque!"
        : (gameRef.trainFocus == TF_ATTACK
            ? "Modo Ataque: acerte a manopla AMARELA com a postura e mão indicadas antes do tempo acabar!"
            : "Alterne combinações nas manoplas com exercícios guiados de esquiva, guarda alta/baixa, aparar e contra-ataque!");
    drawText(leftX + 24.0f, virtualHeight - 78.0f, subtitle, FONT_SMALL, COL_PAPER);
}

void drawTrainingScoreboard(const Game& gameRef, const RgbColor& accent) {
    constexpr float PX = 24.0f, PW = 290.0f, PH = 334.0f;
    const float ptop = virtualHeight - 112.0f;
    drawPanel(PX, ptop - PH, PW, PH, accent);

    const float timeLeft = std::max(0.0f, Game::TRAIN_LEN - gameRef.trainTime);
    drawText(PX + 20.0f, ptop - 34.0f, "TEMPO", FONT_SMALL, COL_MUTED);
    drawText(PX + 20.0f, ptop - 78.0f, formatFloat("%.1fs", gameRef.trainStarted ? timeLeft : Game::TRAIN_LEN), 5, COL_PAPER);
    drawTextRight(PX + PW - 20.0f, ptop - 34.0f, "PONTOS", FONT_SMALL, COL_MUTED);
    drawTextRight(PX + PW - 20.0f, ptop - 78.0f, formatFloat("%.0f", gameRef.trainScore), 5, COL_GOLD);

    const float comboW = drawBadge(PX + 20.0f, ptop - 124.0f, "x" + std::to_string(gameRef.trainCombo), FONT_MEDIUM, COL_GOLD, COL_INK);
    drawText(PX + 20.0f + comboW + 12.0f, ptop - 110.0f, "COMBO", FONT_SMALL, COL_PAPER);
    drawText(PX + 20.0f + comboW + 12.0f, ptop - 128.0f, "melhor " + std::to_string(gameRef.trainBest), FONT_SMALL, COL_MUTED);

    drawText(PX + 20.0f, ptop - 160.0f, "MANOPLAS:", FONT_SMALL, COL_MUTED);
    drawTextRight(PX + PW - 20.0f, ptop - 160.0f,
                  std::to_string(gameRef.trainHits) + "  (CA: " + std::to_string(gameRef.trainCounters) + ")",
                  FONT_SMALL, COL_PAPER);
    drawText(PX + 20.0f, ptop - 184.0f, "ESQUIVAS:", FONT_SMALL, COL_MUTED);
    drawTextRight(PX + PW - 20.0f, ptop - 184.0f, std::to_string(gameRef.trainDodges), FONT_SMALL, COL_GREEN);
    drawText(PX + 20.0f, ptop - 208.0f, "BLOQUEIOS:", FONT_SMALL, COL_MUTED);
    drawTextRight(PX + PW - 20.0f, ptop - 208.0f,
                  std::to_string(gameRef.trainBlocks) + "  (Apar.: " + std::to_string(gameRef.trainParries) + ")",
                  FONT_SMALL, { 0.45f, 0.85f, 1.0f });

    drawText(PX + 20.0f, ptop - 242.0f, "ESTAMINA", FONT_SMALL, COL_MUTED);
    const RgbColor stamCol = gameRef.player.isStaminaDepleted() ? COL_RED : RgbColor{ 0.91f, 0.89f, 0.85f };
    drawProgressBar(PX + 20.0f, ptop - 270.0f, PW - 40.0f, 18.0f, gameRef.player.stamina / gameRef.player.maxStamina, stamCol);
    drawText(PX + 20.0f, ptop - 302.0f, "TAB: mudar foco do treino", FONT_SMALL, COL_DIM);
    drawText(PX + 20.0f, ptop - 320.0f, "Defesas não gastam estamina!", FONT_SMALL, COL_GREEN);
}

void drawTrainingMittPrompt(const Game& gameRef) {
    if (gameRef.mittTarget < 0) return;

    float sx, sy;
    if (projectToVirtualScreen(Game::mittPosition(gameRef.mittTarget) + Vec3(0.0f, 0.2f, 0.0f), sx, sy)) {
        const std::string label = gameRef.mittIsCounter ? "CONTRA-ATAQUE! (J OU L)" : Game::mittLabel(gameRef.mittTarget);
        const RgbColor bg = gameRef.mittIsCounter ? COL_GREEN : COL_GOLD;
        const float badgeW = measureTextWidth(label, FONT_MEDIUM) + 2.0f * (FONT_MEDIUM * 2 + 2);
        drawBadge(sx - badgeW * 0.5f, sy, label, FONT_MEDIUM, bg, COL_INK);
    }

    const float maxDuration = gameRef.mittIsCounter ? 1.25f : std::max(0.1f, gameRef.mittWindow);
    drawProgressBar(virtualWidth * 0.5f - 130.0f, 108.0f, 260.0f, 18.0f,
                    gameRef.mittTimer / maxDuration, gameRef.mittIsCounter ? COL_GREEN : COL_GOLD);
    if (gameRef.mittIsCounter) {
        drawTextCentered(virtualWidth * 0.5f, 84.0f, "Sua defesa abriu a guarda! Golpeie a manopla agora!", FONT_SMALL, COL_GREEN);
    }
}

void drawTrainingDefenseDrillPrompt(const Game& gameRef) {
    if (!gameRef.coachSwinging || gameRef.curDrill == DRILL_NONE) return;

    const RgbColor telegraphCol = hudTelegraphColor(gameRef.coachPunch);
    const bool postureOk = gameRef.isPlayerInDrillPosture();

    const std::string drillHeader = std::string("EXERCÍCIO: ") + Game::drillTitle(gameRef.curDrill);
    const float headerW = measureTextWidth(drillHeader, FONT_SMALL) + 2.0f * (FONT_SMALL * 2 + 2);
    drawBadge(virtualWidth * 0.5f - headerW * 0.5f, 196.0f, drillHeader, FONT_SMALL, telegraphCol, COL_INK);

    const std::string commandLabel = postureOk ? "POSTURA CORRETA! MANTENHA!" : Game::drillCommand(gameRef.curDrill);
    const float commandW = measureTextWidth(commandLabel, FONT_MEDIUM) + 2.0f * (FONT_MEDIUM * 2 + 2);
    drawBadge(virtualWidth * 0.5f - commandW * 0.5f, 152.0f, commandLabel, FONT_MEDIUM, postureOk ? COL_GREEN : COL_GOLD, COL_INK);

    drawTextCentered(virtualWidth * 0.5f, 128.0f, Game::drillExplanation(gameRef.curDrill, gameRef.coachPunch), FONT_SMALL, COL_PAPER);

    constexpr float BAR_W = 360.0f, BAR_H = 20.0f, BAR_Y = 96.0f;
    const float barX = virtualWidth * 0.5f - BAR_W * 0.5f;
    drawProgressBar(barX, BAR_Y, BAR_W, BAR_H, gameRef.coachAttackProgress(), postureOk ? COL_GREEN : telegraphCol);

    if (gameRef.curDrill == DRILL_PARRY || gameRef.curDrill == DRILL_BLOCK_HIGH) {
        const float zoneX = barX + 4.0f + (BAR_W - 8.0f) * 0.68f;
        const float zoneW = (BAR_W - 8.0f) * 0.18f;
        drawRect(zoneX, BAR_Y + 2.0f, zoneW, 3.0f, COL_GOLD);
        drawRect(zoneX, BAR_Y + BAR_H - 5.0f, zoneW, 3.0f, COL_GOLD);
        drawTextCentered(zoneX + zoneW * 0.5f, BAR_Y - 16.0f, "JANELA DE APARAR", FONT_SMALL, COL_GOLD);
    }
}

void drawTrainingHud(const Game& gameRef) {
    constexpr RgbColor ACCENT = { 0.30f, 0.75f, 1.00f };
    drawTrainingHeader(gameRef, ACCENT);
    drawTrainingScoreboard(gameRef, ACCENT);
    drawTrainingDefenseGuide(gameRef);

    if (!gameRef.trainStarted) {
        const int countdown = 3 - static_cast<int>(gameRef.stateTimer);
        drawOutlinedTitle(virtualWidth * 0.5f, virtualHeight * 0.5f - 40.0f,
                          countdown > 0 ? std::to_string(countdown) : "VAI!", 16, COL_PAPER);
    }

    drawTrainingMittPrompt(gameRef);
    drawTrainingDefenseDrillPrompt(gameRef);
    drawCrosshair(gameRef);
    if (gameRef.hints) drawControlsFooter();
}

void drawTrainResultScreen(const Game& gameRef) {
    drawRect(0.0f, 0.0f, virtualWidth, virtualHeight, COL_INK, 0.45f);
    drawOutlinedTitle(virtualWidth * 0.5f, virtualHeight - 130.0f, "TREINO CONCLUÍDO", 7, COL_GREEN);

    const std::vector<std::string> lines = splitTextLines(gameRef.trainResultText);
    float maxLineWidth = 0.0f;
    for (const std::string& line : lines) {
        maxLineWidth = std::max(maxLineWidth, measureTextWidth(line, FONT_MEDIUM));
    }

    constexpr float LINE_STEP = 38.0f;
    const float panelW = std::min(virtualWidth - 64.0f, std::max(680.0f, maxLineWidth + 96.0f));
    const float panelH = 56.0f + static_cast<float>(lines.size()) * LINE_STEP;
    const float panelX = std::floor(virtualWidth * 0.5f - panelW * 0.5f);
    const float panelY = std::floor(virtualHeight * 0.5f - panelH * 0.5f - 10.0f);
    drawPanel(panelX, panelY, panelW, panelH, COL_GREEN);

    const float firstLineY = panelY + panelH - 46.0f;
    for (size_t i = 0; i < lines.size(); ++i) {
        drawTextCentered(virtualWidth * 0.5f, firstLineY - i * LINE_STEP, lines[i], FONT_MEDIUM,
                         i == 0 ? COL_GOLD : COL_PAPER);
    }
    drawTextCentered(virtualWidth * 0.5f, 76.0f, "Enter: voltar ao menu      R: treinar novamente", FONT_MEDIUM, COL_PAPER);
}

void drawPauseOverlay(const Game& gameRef) {
    drawRect(0.0f, 0.0f, virtualWidth, virtualHeight, COL_INK, 0.60f);
    drawOutlinedTitle(virtualWidth * 0.5f, virtualHeight - 170.0f, "PAUSA", 10, COL_PAPER);
    drawTextCentered(virtualWidth * 0.5f, virtualHeight - 220.0f, "ESC ou P: continuar      Q: sair (sem resultado)", FONT_MEDIUM, COL_PAPER);

    constexpr float PANEL_W = 760.0f;
    const float panelX = std::floor(virtualWidth * 0.5f - PANEL_W * 0.5f);
    drawPanel(panelX, 150.0f, PANEL_W, 280.0f, COL_GOLD);
    drawText(panelX + 24.0f, 390.0f, "SOM", FONT_MEDIUM, COL_GOLD);
    drawVolumeChannelRows(gameRef, panelX + 24.0f, 366.0f, PANEL_W - 48.0f, false);
    drawTextCentered(virtualWidth * 0.5f, 110.0f, "W/S: escolher   A/D ou setas: diminuir/aumentar   M: liga/desliga o som", FONT_SMALL, COL_MUTED);
}

} // namespace

// ============================================================================
//  Renderizacao principal do HUD 2D
// ============================================================================
void render(const Game& gameRef) {
    windowWidth = static_cast<float>(gameRef.winW);
    windowHeight = static_cast<float>(gameRef.winH);
    hudTime = gameRef.gameTime;
    virtualHeight = 720.0f;
    virtualWidth = std::floor(virtualHeight * windowWidth / std::max(1.0f, windowHeight));

    glViewport(0, 0, gameRef.winW, gameRef.winH);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0.0, virtualWidth, 0.0, virtualHeight);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    switch (gameRef.state) {
        case GS_MENU:         drawMainMenuScreen(gameRef); break;
        case GS_HELP:         drawHelpScreen();            break;
        case GS_SELECT:       drawSelectScreen(gameRef);   break;
        case GS_PREFIGHT:     drawPrefightScreen(gameRef); break;
        case GS_FIGHT:        drawFightHud(gameRef);       break;
        case GS_ROUNDBREAK:   drawRoundBreakScreen(gameRef); break;
        case GS_RESULT:       drawResultScreen(gameRef);   break;
        case GS_TRAIN:        drawTrainingHud(gameRef);    break;
        case GS_TRAIN_RESULT: drawTrainResultScreen(gameRef); break;
        case GS_OPTIONS:      drawOptionsScreen(gameRef);  break;
    }

    if (gameRef.state == GS_FIGHT || gameRef.state == GS_TRAIN) drawWorldPopups(gameRef);
    drawCenterMessages(gameRef);
    if (gameRef.paused) drawPauseOverlay(gameRef);
    if (gameRef.showDebug) drawDebugPanel(gameRef);

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}

} // namespace Hud
