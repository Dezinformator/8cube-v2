#include "display_shared.h"
#include "weather.h"
#include "config.h"
#include "mpu.h"
#include "weather_icons.h"
#include <Arduino.h>
#include <math.h>
#include <time.h>
#include <WiFi.h>

// ============================================================
// ЭКРАН ВЫБОРА СКИНА
// Вызывается один раз при старте, после логотипа.
// Управление: наклон влево/вправо — листать, короткое нажатие — выбрать.
// Возвращает выбранный ClockSkin.
// ============================================================

// Рисует превью одного скина на экране выбора
static void drawSkinPreview(ClockSkin skin, bool selected) {
    tft.fillScreen(GC9A01A_BLACK);

    const int cx = 120, cy = 105;

    if (skin == SKIN_ARCS) {
        // Превью ARCS: три незамкнутые дуги + цифры
        // Рисуем статичную картинку — 75% каждой дуги для наглядности
        uint16_t colors[3]   = { GC9A01A_CYAN, GC9A01A_GREEN, GC9A01A_MAGENTA };
        int      radii[3]    = { 80, 68, 55 };
        int      thickness[3]= { 4, 6, 8 };

        for (int i = 0; i < 3; i++) {
            float end = 0.75f - i * 0.15f;  // у каждой дуги разный прогресс
            for (float a = -90.0f; a < -90.0f + end * 360.0f; a += 1.5f) {
                float rad = a * PI / 180.0f;
                int r_o = radii[i] + thickness[i] / 2;
                int r_i = radii[i] - thickness[i] / 2;
                int x1 = cx + r_o * cos(rad), y1 = cy + r_o * sin(rad);
                int x2 = cx + r_i * cos(rad), y2 = cy + r_i * sin(rad);
                tft.drawLine(x1, y1, x2, y2, colors[i]);
            }
        }
        // Цифры-заглушка по центру
        tft.setTextColor(GC9A01A_MAGENTA);
        tft.setTextSize(3);
        tft.setCursor(cx - 33, cy - 16);
        tft.print("12");
        tft.setTextColor(GC9A01A_CYAN);
        tft.print(":");
        tft.setTextColor(GC9A01A_GREEN);
        tft.print("00");

    } else {
        // Превью PLANETS: три орбиты с точками
        uint16_t orbitColor = 0x2104;
        tft.drawCircle(cx, cy, 80, orbitColor);
        tft.drawCircle(cx, cy, 62, orbitColor);
        tft.drawCircle(cx, cy, 44, orbitColor);

        // Планеты в красивых позициях
        tft.fillCircle(cx + 80,  cy,      3, GC9A01A_CYAN);
        tft.fillCircle(cx - 44,  cy - 44, 4, GC9A01A_GREEN);
        tft.fillCircle(cx + 31,  cy - 31, 5, GC9A01A_MAGENTA);

        // Хвостики
        for (int t = 1; t <= 5; t++) {
            float a = t * 0.1f;
            int tx = cx + (int)(80 * cos(-a));
            int ty = cy + (int)(80 * sin(-a));
            uint16_t tc = blendColor565(GC9A01A_BLACK, GC9A01A_CYAN, 0.4f - t * 0.06f);
            tft.fillCircle(tx, ty, 2, tc);
        }

        // Цифры в центре
        tft.setTextColor(GC9A01A_MAGENTA);
        tft.setTextSize(3);
        tft.setCursor(cx - 33, cy - 16);
        tft.print("12");
        tft.setTextColor(GC9A01A_CYAN);
        tft.print(":");
        tft.setTextColor(GC9A01A_GREEN);
        tft.print("00");
    }

    // ── Название скина ─────────────────────────────────────────
    const char* names[SKIN_COUNT] = { "ARCS", "PLANETS" };
    uint16_t nameColor = selected ? GC9A01A_WHITE : 0x7BEF;

    tft.setTextSize(2);
    tft.setTextColor(nameColor);
    const char* name = names[(int)skin];
    int nw = strlen(name) * 12;
    tft.setCursor(120 - nw / 2, 172);
    tft.print(name);

    // ── Стрелки навигации ──────────────────────────────────────
    tft.setTextColor(0x4208);  // тёмно-серый
    tft.setTextSize(2);
    tft.setCursor(24, 172);
    tft.print("<");
    tft.setCursor(204, 172);
    tft.print(">");

    // ── Подсказка снизу ────────────────────────────────────────
    tft.setTextSize(1);
    tft.setTextColor(0x4208);
    const char* hint = "tilt to browse  tap to select";
    tft.setCursor(120 - (strlen(hint) * 6 / 2), 200);
    tft.print(hint);

    // ── Рамка вокруг превью если выбран ───────────────────────
    if (selected) {
        tft.drawCircle(cx, cy, 91, GC9A01A_CYAN);
        tft.drawCircle(cx, cy, 92, blendColor565(GC9A01A_BLACK, GC9A01A_CYAN, 0.4f));
    }
}

ClockSkin display_select_skin(ClockSkin current) {
    ClockSkin selected = current;
    drawSkinPreview(selected, true);

    unsigned long lastTiltCheck = 0;
    bool          lastTiltLeft  = false;
    bool          lastTiltRight = false;

    // Кнопка: ждём отпускания если уже зажата
    while (digitalRead(TOUCH_PIN) == HIGH) delay(10);
    unsigned long btnPressStart = 0;
    bool          btnWasHigh    = false;

    Serial.println("=== SELECT SKIN ===");

    while (true) {

        // ── Наклон: листаем скины ──────────────────────────────
        if (mpu_ok && millis() - lastTiltCheck > 200) {
            float gx, gy, gz;
            mpu_read_accel(gx, gy, gz);

            bool tiltRight = (gy >  TILT_THRESHOLD);
            bool tiltLeft  = (gy < -TILT_THRESHOLD);

            // Срабатываем только на новый наклон (не держание)
            if (tiltRight && !lastTiltRight) {
                selected = (ClockSkin)(((int)selected + 1) % SKIN_COUNT);
                drawSkinPreview(selected, true);
                Serial.printf("Skin → %d\n", (int)selected);
            } else if (tiltLeft && !lastTiltLeft) {
                selected = (ClockSkin)(((int)selected - 1 + SKIN_COUNT) % SKIN_COUNT);
                drawSkinPreview(selected, true);
                Serial.printf("Skin ← %d\n", (int)selected);
            }

            lastTiltRight = tiltRight;
            lastTiltLeft  = tiltLeft;
            lastTiltCheck = millis();
        }

        // ── Кнопка: короткое нажатие = подтвердить ────────────
        int btn = digitalRead(TOUCH_PIN);

        if (btn == HIGH && !btnWasHigh) {
            btnPressStart = millis();
            btnWasHigh    = true;
        }

        if (btn == LOW && btnWasHigh) {
            unsigned long dur = millis() - btnPressStart;
            if (dur > 30 && dur < LONG_PRESS_MS) {
                // Короткое нажатие — выбрать
                Serial.printf("Skin SELECTED: %d\n", (int)selected);
                break;
            }
            btnWasHigh = false;
        }

        delay(20);
    }

    return selected;
}


//
// МАКЕТ (круглый экран 240x240):
//   Иконка 64x64   → центр X=120, верх Y=28  (x=88, y=28)
//   Температура     → слева,  y=118
//   Влажность       → справа, y=118
//   Описание погоды → внизу,  y=170
//
// Для изменения позиций — меняй константы ICON_X, ICON_Y и т.д.
// ============================================================
