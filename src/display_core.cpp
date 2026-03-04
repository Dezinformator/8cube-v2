#include "display_shared.h"
#include "weather.h"
#include "config.h"
#include "mpu.h"
#include "weather_icons.h"
#include <Arduino.h>
#include <math.h>
#include <time.h>
#include <WiFi.h>


// Глобальный объект дисплея
Adafruit_GC9A01A tft(TFT_CS, TFT_DC, TFT_RST);

// Forward declaration — функция определена ниже, но используется раньше


// ============================================================
// КЭШ ДЛЯ ОПТИМИЗАЦИИ ПЕРЕРИСОВКИ
// ============================================================

int last_min = -1;
int last_hour = -1;
int last_sec = -1;

// Статус NTP для отображения пока время не синхронизировано
char ntp_status[32] = "Connecting...";
bool time_synced = false;

void display_set_time_status(const char* status) {
    strncpy(ntp_status, status, sizeof(ntp_status) - 1);
    ntp_status[sizeof(ntp_status) - 1] = '\0';
}

int last_date_day = -1;
int last_date_month = -1;
int last_date_year = -1;

float last_sec_progress = 0.0f;
float last_min_progress = 0.0f;
float last_hour_progress = 0.0f;



// ============================================================
// ВСПОМОГАТЕЛЬНАЯ ФУНКЦИЯ: рисуем иконку из PROGMEM
// x, y — верхний левый угол иконки
// icon — массив uint16_t в PROGMEM (64x64 пикселей)
// w, h — размер иконки (64, 64)
// ============================================================

// Смешивает два цвета RGB565 в пропорции t (0.0 = цвет a, 1.0 = цвет b)
uint16_t blendColor565(uint16_t a, uint16_t b, float t) {
    uint8_t r_a = (a >> 11) & 0x1F;
    uint8_t g_a = (a >> 5)  & 0x3F;
    uint8_t b_a =  a        & 0x1F;

    uint8_t r_b = (b >> 11) & 0x1F;
    uint8_t g_b = (b >> 5)  & 0x3F;
    uint8_t b_b =  b        & 0x1F;

    uint8_t r  = r_a + (uint8_t)((r_b - (int)r_a) * t);
    uint8_t g  = g_a + (uint8_t)((g_b - (int)g_a) * t);
    uint8_t bv = b_a + (uint8_t)((b_b - (int)b_a) * t);

    return (r << 11) | (g << 5) | bv;
}

void drawIcon(int x, int y, const uint16_t* icon, int w, int h) {
    // Читаем данные из Flash построчно и рисуем через drawRGBBitmap
    // Но сначала копируем строку в буфер (RAM), так как drawRGBBitmap
    // требует указатель в RAM на некоторых версиях библиотеки
    uint16_t lineBuf[64];  // буфер одной строки (64 пикселя × 2 байта = 128 байт)

    for (int row = 0; row < h; row++) {
        // Копируем одну строку из Flash в RAM
        for (int col = 0; col < w; col++) {
            lineBuf[col] = pgm_read_word(&icon[row * w + col]);
        }
        // Рисуем строку пикселей
        // Пиксели с цветом 0x0000 (чёрный) — "прозрачные" (фон у нас тоже чёрный)
        tft.drawRGBBitmap(x, y + row, lineBuf, w, 1);
    }
}

// ============================================================
// ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ ДЛЯ ЭКРАНА ЧАСОВ
// ============================================================

void drawArcSegment(uint16_t color, float prev_progress, float curr_progress, int radius, int thickness) {
    if (curr_progress <= prev_progress) return;

    const int centerX = 120;
    const int centerY = 120;

    float startAngleDeg = -90.0f + (prev_progress * 360.0f);
    float endAngleDeg   = -90.0f + (curr_progress * 360.0f);
    float stepDeg = 1.0f;

    int draw_thickness = (color == GC9A01A_BLACK) ? thickness + 4 : thickness;

    int r_outer = radius + draw_thickness / 2;
    int r_inner = radius - draw_thickness / 2;
    if (r_inner < 0) r_inner = 0;

    for (float angle = startAngleDeg; angle < endAngleDeg; angle += stepDeg) {
        float rad1 = angle * PI / 180.0f;
        float rad2 = (angle + stepDeg) * PI / 180.0f;

        int x1_outer = centerX + r_outer * cos(rad1);
        int y1_outer = centerY + r_outer * sin(rad1);
        int x2_outer = centerX + r_outer * cos(rad2);
        int y2_outer = centerY + r_outer * sin(rad2);

        int x1_inner = centerX + r_inner * cos(rad1);
        int y1_inner = centerY + r_inner * sin(rad1);
        int x2_inner = centerX + r_inner * cos(rad2);
        int y2_inner = centerY + r_inner * sin(rad2);

        tft.fillTriangle(x1_inner, y1_inner, x1_outer, y1_outer, x2_outer, y2_outer, color);
        tft.fillTriangle(x1_inner, y1_inner, x2_outer, y2_outer, x2_inner, y2_inner, color);
    }
}

// ============================================================
// ИНИЦИАЛИЗАЦИЯ ДИСПЛЕЯ
// ============================================================

void display_init() {
    tft.begin(4000000);
    tft.setRotation(0);
    tft.fillScreen(GC9A01A_BLACK);
    tft.setTextColor(GC9A01A_WHITE, GC9A01A_BLACK);

    last_min = -1;
    last_hour = -1;
    last_sec = -1;
    last_date_day = -1;
    last_date_month = -1;
    last_date_year = -1;
    last_sec_progress = 0.0f;
    last_min_progress = 0.0f;
    last_hour_progress = 0.0f;
}

// ============================================================
// ЛОГОТИП
// ============================================================

void display_show_logo() {
    tft.fillScreen(GC9A01A_BLACK);
    tft.fillRect(60, 30, 120, 120, GC9A01A_WHITE);

    tft.setTextColor(GC9A01A_BLACK);
    tft.setTextSize(12);
    tft.setCursor(70, 40);
    tft.print("8");

    tft.setTextColor(GC9A01A_BLACK);
    tft.setTextSize(3);
    tft.setCursor(140, 40);
    tft.print("th");

    tft.setTextColor(GC9A01A_WHITE);
    tft.setTextSize(3);
    tft.setCursor(90, 170);
    tft.print("CUBE");
}

// ── Экран режима точки доступа ────────────────────────────────
// Показывается после тройного длинного нажатия.
// Инструкция: подключись к сети и открой 192.168.4.1
void display_show_ap_screen() {
    tft.fillScreen(GC9A01A_BLACK);

    // Заголовок
    tft.setTextColor(GC9A01A_CYAN);
    tft.setTextSize(2);
    tft.setCursor(52, 30);
    tft.print("AP MODE");

    // Разделитель
    tft.drawFastHLine(30, 55, 180, 0x2945);

    // WiFi иконка — простые дуги
    const int cx = 120, cy = 90;
    tft.drawCircle(cx, cy, 28, GC9A01A_CYAN);
    tft.drawCircle(cx, cy, 18, GC9A01A_CYAN);
    tft.drawCircle(cx, cy, 8,  GC9A01A_CYAN);
    tft.fillCircle(cx, cy, 3,  GC9A01A_WHITE);

    // SSID
    tft.setTextColor(GC9A01A_WHITE);
    tft.setTextSize(2);
    tft.setCursor(34, 120);
    tft.print("8th-CUBE");

    // Подсказка — открытая сеть
    tft.setTextColor(0x7BEF);
    tft.setTextSize(1);
    tft.setCursor(52, 145);
    tft.print("open network");

    // Разделитель
    tft.drawFastHLine(30, 158, 180, 0x2945);

    // IP адрес
    tft.setTextColor(GC9A01A_CYAN);
    tft.setTextSize(1);
    tft.setCursor(50, 168);
    tft.print("open in browser:");

    tft.setTextColor(GC9A01A_WHITE);
    tft.setTextSize(2);
    tft.setCursor(28, 183);
    tft.print("192.168.4.1");
}

// ============================================================
// ОЧИСТКА ЭКРАНА
// ============================================================

void display_clear() {
    tft.fillScreen(GC9A01A_BLACK);

    last_min = -1;
    last_hour = -1;
    last_sec = -1;
    last_date_day = -1;
    last_date_month = -1;
    last_date_year = -1;
    last_sec_progress = 0.0f;
    last_min_progress = 0.0f;
    last_hour_progress = 0.0f;

    // Сброс кэша планет — при смене скина или пробуждении
    // орбиты перерисуются заново
    last_planet_sec_angle  = -999.0f;
    last_planet_min_angle  = -999.0f;
    last_planet_hour_angle = -999.0f;

    // Сброс флагов скина PLANETS — звёзды и орбиты перерисуются,
    // калибровка времени пересчитается при следующем входе
    planets_stars_drawn  = false;
    planets_orbits_drawn = false;
    planets_calibrated   = false;
    // Принудительно перерисовать все планеты в первом же кадре после clear
    planets_last_min_draw  = 0xFFFFFFFF - 20000UL;
    planets_last_hour_draw = 0xFFFFFFFF - 70000UL;
}

// ============================================================
// АКТИВНЫЙ СКИН — устанавливается из main.cpp
// ============================================================

ClockSkin activeSkin = SKIN_ARCS;

void display_set_skin(ClockSkin skin) {
    activeSkin = skin;
}

ClockSkin display_get_skin() {
    return activeSkin;
}

// ============================================================
// СКИН 1: ARCS — дуги прогресса (палитра ГАЛАКТИКА)
// Дуги: Секундная cyan r=110 t=4, Минутная green r=100 t=6,
//        Часовая magenta r=88 t=8
// ============================================================

// Экран ожидания NTP — показывает --:-- и статус подключения
void drawNoTime() {
    // Рисуем только при изменении статуса (не каждый кадр)
    static char last_status[32] = "";
    if (strcmp(last_status, ntp_status) == 0) return;
    strncpy(last_status, ntp_status, sizeof(last_status) - 1);

    tft.fillScreen(GC9A01A_BLACK);

    // --:-- по центру серым
    tft.setTextColor(0x4208);   // тёмно-серый
    tft.setTextSize(5);
    tft.setCursor(55, 95);
    tft.print("--:--");

    // Статус NTP снизу
    tft.setTextColor(GC9A01A_CYAN);
    tft.setTextSize(1);
    int sw = strlen(ntp_status) * 6;
    tft.setCursor(120 - sw / 2, 155);
    tft.print(ntp_status);
}

