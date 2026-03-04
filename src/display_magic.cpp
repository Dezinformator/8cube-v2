#include "display_shared.h"
#include "weather.h"
#include "config.h"
#include "mpu.h"
#include "weather_icons.h"
#include <Arduino.h>
#include <math.h>
#include <time.h>
#include <WiFi.h>

static void drawBig8(int cx, int cy, uint16_t color) {
    // Белый квадрат (как логотип)
    int sq = 80;
    tft.fillRect(cx - sq/2, cy - sq/2, sq, sq, color);
    // Цифра "8" чёрным внутри
    tft.setTextColor(GC9A01A_BLACK);
    tft.setTextSize(8);
    tft.setCursor(cx - 24, cy - 36);
    tft.print("8");
    // Надпись "th" маленьким
    tft.setTextSize(2);
    tft.setCursor(cx + 14, cy - 32);  // сдвинуто ближе к "8": было +26, стало +14
    tft.print("th");
}

// Рисует пирамидку (треугольник) с цветом — основа для ответа
// cx — центр по X, y_top — верхняя точка, height — высота
static void drawPyramid(int cx, int y_top, int height, uint16_t color) {
    int half_base = height * 3 / 4;
    // Заливка треугольника через горизонтальные линии
    for (int row = 0; row < height; row++) {
        float progress = (float)row / height;
        int half_w = (int)(half_base * progress);
        tft.drawFastHLine(cx - half_w, y_top + row, half_w * 2, color);
    }
}

// Рисует кольцо-ореол вокруг точки (эффект сияния)
static void drawGlow(int cx, int cy, int radius, uint16_t color) {
    // Рисуем несколько концентрических окружностей с убывающей яркостью
    for (int i = 0; i < 4; i++) {
        uint16_t c = blendColor565(GC9A01A_BLACK, color, 0.25f * (4 - i) / 4.0f);
        tft.drawCircle(cx, cy, radius + i, c);
    }
}

// Выводит текст по горизонтальному центру экрана
// yPos — координата Y; size — размер шрифта; color — цвет
static void drawCenteredText(const char* text, int yPos, int size, uint16_t color) {
    int textWidth = strlen(text) * 6 * size;
    int xPos = 120 - textWidth / 2;
    if (xPos < 5) xPos = 5;
    tft.setTextColor(color);
    tft.setTextSize(size);
    tft.setCursor(xPos, yPos);
    tft.print(text);
}

// ============================================================
// ЭКРАН ОЖИДАНИЯ 8th CUBE
// Показывает логотип "8" и "SHAKE ME!" с пульсацией
// ============================================================

void display_draw_magic_ball() {
    tft.fillScreen(GC9A01A_BLACK);

    // ── Большая "8" в белом квадрате (центр экрана чуть выше) ──
    drawBig8(120, 100, GC9A01A_WHITE);

    // ── Надпись "SHAKE ME!" снизу ──────────────────────────────
    // Рисуем с эффектом "свечения" — чуть более широкая тёмная тень
    uint16_t glowColor = 0x02EF;  // тёмно-синий
    drawCenteredText("SHAKE ME!", 165, 2, glowColor);
    drawCenteredText("SHAKE ME!", 166, 2, glowColor);
    drawCenteredText("SHAKE ME!", 165, 2, GC9A01A_CYAN);

}

// ============================================================
// АНИМАЦИЯ ПРЕДСКАЗАНИЯ — fade in / пауза / fade out
//
// Этапы:
//   1. Волна расходится от центра (реакция на тряску)
//   2. Fade in — текст появляется из темноты (чёрный → cyan)
//   3. Пауза 3 секунды — текст горит ярко
//   4. Fade out — текст уходит в темноту (cyan → чёрный)
//   5. Возврат на экран ожидания
// ============================================================

void display_show_prediction() {
    // ── Выбираем случайный ответ ───────────────────────────────
    int idx = random(answersCount);
    const char* prediction = answers[idx];

    // ── Размер текста по длине слова ───────────────────────────
    int textSize;
    int textLen = strlen(prediction);
    if      (textLen <= 3)  textSize = 5;  // "Yes", "No"
    else if (textLen <= 5)  textSize = 4;  // "Maybe", "Never"
    else if (textLen <= 8)  textSize = 3;  // "Likely", "Unlikely"
    else                    textSize = 2;  // "Ask later", "Not now"

    // Высота одного символа в пикселях при данном размере
    int charH = 8 * textSize;
    int charW = 6 * textSize;

    // Центрируем текст по горизонтали и вертикали
    int textWidth  = textLen * charW;
    int textX = 120 - textWidth / 2;
    int textY = 120 - charH / 2;   // вертикальный центр экрана
    if (textX < 4) textX = 4;

    // ── Финальный цвет текста из палитры устройства ────────────
    // Cyan — основной акцентный цвет палитры ГАЛАКТИКА
    uint16_t colorFinal = GC9A01A_CYAN;

    // ═══════════════════════════════════════════════════════════
    // ЭТАП 1: Волны от центра (реакция на тряску)
    // ═══════════════════════════════════════════════════════════
    tft.fillScreen(GC9A01A_BLACK);

    for (int wave = 0; wave < 3; wave++) {
        for (int r = 10; r <= 115; r += 3) {
            float alpha = 1.0f - (float)r / 115.0f;
            uint16_t waveColor = blendColor565(GC9A01A_BLACK, colorFinal, alpha * 0.6f);
            tft.drawCircle(120, 120, r, waveColor);
            if (r > 13) {
                tft.drawCircle(120, 120, r - 3, GC9A01A_BLACK);
            }
            delay(4);
        }
        for (int r = 10; r <= 115; r += 3) {
            tft.drawCircle(120, 120, r, GC9A01A_BLACK);
        }
        delay(60);
    }

    // Экран чистый после волн
    tft.fillScreen(GC9A01A_BLACK);

    // ═══════════════════════════════════════════════════════════
    // ЭТАП 2: Fade in — текст появляется из темноты
    // Цвет идёт от чёрного через тёмный синий к яркому cyan
    // Текст стоит на месте, меняется только цвет
    // ═══════════════════════════════════════════════════════════

    const int FADE_IN_STEPS = 28;  // количество кадров появления

    for (int step = 0; step <= FADE_IN_STEPS; step++) {
        float t = (float)step / FADE_IN_STEPS;

        // Easing: медленный старт, быстрый финиш (ease-in)
        float ease = t * t;

        // Цвет: чёрный → тёмный cyan (первые 40%) → яркий cyan (последние 60%)
        uint16_t cur_color;
        if (t < 0.4f) {
            // Из полной темноты в тёмный синий — почти незаметно
            cur_color = blendColor565(GC9A01A_BLACK, 0x034B, t / 0.4f);
        } else {
            // Из тёмного синего в яркий cyan — основная часть появления
            cur_color = blendColor565(0x034B, colorFinal, (t - 0.4f) / 0.6f);
        }

        // Стираем предыдущий кадр (перерисовываем тем же прямоугольником)
        if (step > 0) {
            tft.fillRect(textX - 2, textY - 2, textWidth + 4, charH + 4, GC9A01A_BLACK);
        }

        // Рисуем текст с текущим цветом
        tft.setTextColor(cur_color);
        tft.setTextSize(textSize);
        tft.setCursor(textX, textY);
        tft.print(prediction);

        delay(28);
    }

    // ── Финальный кадр — убеждаемся что цвет точно правильный ──
    tft.fillRect(textX - 2, textY - 2, textWidth + 4, charH + 4, GC9A01A_BLACK);
    tft.setTextColor(colorFinal);
    tft.setTextSize(textSize);
    tft.setCursor(textX, textY);
    tft.print(prediction);

    // ═══════════════════════════════════════════════════════════
    // ЭТАП 3: Пауза — текст горит
    // ═══════════════════════════════════════════════════════════
    delay(3000);

    // ═══════════════════════════════════════════════════════════
    // ЭТАП 4: Fade out — текст уходит в темноту
    // Зеркально fade in: cyan → тёмный синий → чёрный
    // ═══════════════════════════════════════════════════════════

    const int FADE_OUT_STEPS = 24;

    for (int step = 0; step <= FADE_OUT_STEPS; step++) {
        float t = (float)step / FADE_OUT_STEPS;

        // Easing: быстрый старт, медленный финиш (ease-out)
        float ease = 1.0f - (1.0f - t) * (1.0f - t);

        uint16_t cur_color;
        if (ease < 0.6f) {
            cur_color = blendColor565(colorFinal, 0x034B, ease / 0.6f);
        } else {
            cur_color = blendColor565(0x034B, GC9A01A_BLACK, (ease - 0.6f) / 0.4f);
        }

        tft.fillRect(textX - 2, textY - 2, textWidth + 4, charH + 4, GC9A01A_BLACK);
        tft.setTextColor(cur_color);
        tft.setTextSize(textSize);
        tft.setCursor(textX, textY);
        tft.print(prediction);

        delay(30);
    }

    // ═══════════════════════════════════════════════════════════
    // ЭТАП 5: Возврат на экран ожидания
    // ═══════════════════════════════════════════════════════════
    delay(200);
    display_clear();
}

// ============================================================
// ФУНКЦИЯ display_draw_arc_ring (используется в других местах)
// ============================================================

void display_draw_arc_ring(uint16_t color, float progress, int radius, int thickness) {
    drawArcSegment(color, 0.0f, progress, radius, thickness);
}