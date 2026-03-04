#include "display_shared.h"
#include "weather.h"
#include "config.h"
#include "mpu.h"
#include "weather_icons.h"
#include <Arduino.h>
#include <math.h>
#include <time.h>
#include <WiFi.h>


void display_draw_weather() {
    tft.fillScreen(GC9A01A_BLACK);

    // ── Позиции элементов ──────────────────────────────────
    const int ICON_X    = 88;   // Левый край иконки (120 - 64/2)
    const int ICON_Y    = 40;   // Верхний край иконки
    const int ICON_SIZE = 64;   // Размер иконки

    const int TEMP_X    = 40;   // Начало блока температуры
    const int HUM_X     = 130;  // Начало блока влажности
    const int DATA_Y    = 110;  // Y для цифр температуры/влажности
    const int LABEL_Y   = 100;  // Y для подписей "TEMP" / "HUM"
    const int DESC_Y    = 158;  // Y для текста описания погоды
    const int CITY_Y    = 176;  // Y для названия города

    // ── Выбор иконки по коду weather_id ───────────────────
    const uint16_t* icon = icon_sunny;  // по умолчанию

    switch (weather_id) {
        case WX_SUNNY:      icon = icon_sunny;       break;
        case WX_FEW_CLOUDS: icon = icon_few_clouds;  break;
        case WX_SCATTERED:  icon = icon_scattered;   break;
        case WX_BROKEN:     icon = icon_broken;      break;
        case WX_OVERCAST:   icon = icon_overcast;    break;
        case WX_RAIN:       icon = icon_rain;        break;
        case WX_SNOW:       icon = icon_snow;        break;
        case WX_THUNDER:    icon = icon_thunder;     break;
        default:              icon = icon_overcast;    break;
    }

    // ── Рисуем иконку ──────────────────────────────────────
    drawIcon(ICON_X, ICON_Y, icon, ICON_SIZE, ICON_SIZE);

    // ── Разделительная линия ───────────────────────────────
    tft.drawFastHLine(20, 97, 200, 0x2945);  // тёмно-серая линия

    // ── Подписи (маленькие, серые) ─────────────────────────
    tft.setTextSize(1);
    tft.setTextColor(0x7BEF);  // серый

    tft.setCursor(TEMP_X + 6, LABEL_Y);
    tft.print("TEMP");

    tft.setCursor(HUM_X + 8, LABEL_Y);
    tft.print("HUM");

    // ── Температура ────────────────────────────────────────
    char tempBuf[10];
    // Форматируем температуру: целое число + "°C"
    int tempInt = (int)round(temperature);
    sprintf(tempBuf, "%d", tempInt);

    tft.setTextSize(3);
    tft.setTextColor(GC9A01A_MAGENTA);
    tft.setCursor(TEMP_X, DATA_Y);
    tft.print(tempBuf);
    tft.setTextSize(2);
    tft.print("\xF7""C");  // символ градуса через hex (°C)

    // ── Влажность ──────────────────────────────────────────
    tft.setTextSize(3);
    tft.setTextColor(GC9A01A_CYAN);
    tft.setCursor(HUM_X, DATA_Y);
    tft.print(humidity);
    tft.setTextSize(2);
    tft.print("%");

    // ── Описание погоды (строка от API, например "clear sky") ──
    // Обрезаем до 18 символов, чтобы влезло на экран
    String shortDesc = description;
    shortDesc.toUpperCase();
    if (shortDesc.length() > 16) shortDesc = shortDesc.substring(0, 16);

    tft.setTextSize(1);
    tft.setTextColor(GC9A01A_WHITE);
    // Центрируем текст: 1 символ = 6 px при size=1
    int descWidth = shortDesc.length() * 6;
    int descX = 120 - descWidth / 2;
    tft.setCursor(descX, DESC_Y);
    tft.print(shortDesc);

    // ── Название города ────────────────────────────────────
    tft.setTextSize(1);
    tft.setTextColor(0x7BEF);  // серый
    String cityStr = String(WEATHER_CITY);
    cityStr.toUpperCase();
    int cityWidth = cityStr.length() * 6;
    int cityX = 120 - cityWidth / 2;
    tft.setCursor(cityX, CITY_Y);
    tft.print(cityStr);
}

// ============================================================
// ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ ДЛЯ АНИМАЦИИ 8th CUBE
// ============================================================

// Смешивает два цвета RGB565 в пропорции t (0.0 = цвет a, 1.0 = цвет b)
static uint16_t blendColor565(uint16_t a, uint16_t b, float t) {
    // Распаковываем компоненты RGB565
    uint8_t r_a = (a >> 11) & 0x1F;
    uint8_t g_a = (a >> 5)  & 0x3F;
    uint8_t b_a =  a        & 0x1F;

    uint8_t r_b = (b >> 11) & 0x1F;
    uint8_t g_b = (b >> 5)  & 0x3F;
    uint8_t b_b =  b        & 0x1F;

    uint8_t r = r_a + (uint8_t)((r_b - (int)r_a) * t);
    uint8_t g = g_a + (uint8_t)((g_b - (int)g_a) * t);
    uint8_t bv = b_a + (uint8_t)((b_b - (int)b_a) * t);

    return (r << 11) | (g << 5) | bv;
}

// Рисует большую цифру "8" в стиле логотипа куба
// cx, cy — центр; size — размер шрифта
