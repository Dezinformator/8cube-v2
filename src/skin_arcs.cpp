#include "display_shared.h"
#include "weather.h"
#include "config.h"
#include "mpu.h"
#include "weather_icons.h"
#include <Arduino.h>
#include <math.h>
#include <time.h>
#include <WiFi.h>

static void drawNoTime() {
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

static void clock_draw_arcs() {
    struct tm timeinfo;

    if (!getLocalTime(&timeinfo)) {
        drawNoTime();
        return;
    }

    float sec_progress  = timeinfo.tm_sec / 60.0f;
    float min_progress  = (timeinfo.tm_min + sec_progress / 60.0f) / 60.0f;
    float hour_progress = (timeinfo.tm_hour % 12 + min_progress / 12.0f) / 12.0f;

    // Сброс дуг при новом круге
    if (sec_progress < last_sec_progress) {
        drawArcSegment(GC9A01A_BLACK, 0.0f, 1.0f, 110, 4);
        last_sec_progress = 0.0f;
    }
    if (min_progress < last_min_progress) {
        drawArcSegment(GC9A01A_BLACK, 0.0f, 1.0f, 100, 6);
        last_min_progress = 0.0f;
    }
    if (hour_progress < last_hour_progress) {
        drawArcSegment(GC9A01A_BLACK, 0.0f, 1.0f, 88, 8);
        last_hour_progress = 0.0f;
    }

    // Дорисовка новых сегментов дуг
    if (sec_progress > last_sec_progress) {
        drawArcSegment(GC9A01A_CYAN,    last_sec_progress,  sec_progress,  110, 4);
        last_sec_progress = sec_progress;
    }
    if (min_progress > last_min_progress) {
        drawArcSegment(GC9A01A_GREEN,   last_min_progress,  min_progress,  100, 6);
        last_min_progress = min_progress;
    }
    if (hour_progress > last_hour_progress) {
        drawArcSegment(GC9A01A_MAGENTA, last_hour_progress, hour_progress, 88,  8);
        last_hour_progress = hour_progress;
    }

    char buf[10];

    // Часы (MAGENTA)
    if (timeinfo.tm_hour != last_hour) {
        tft.fillRect(55, 80, 55, 40, GC9A01A_BLACK);
        strftime(buf, sizeof(buf), "%H", &timeinfo);
        tft.setTextColor(GC9A01A_MAGENTA);
        tft.setTextSize(5);
        tft.setCursor(55, 80);
        tft.print(buf);
        last_hour = timeinfo.tm_hour;
    }

    // Двоеточие (CYAN) — мигает каждую секунду
    tft.fillRect(110, 80, 20, 40, GC9A01A_BLACK);
    tft.setTextColor(GC9A01A_CYAN);
    tft.setTextSize(5);
    tft.setCursor(110, 80);
    tft.print((timeinfo.tm_sec % 2 == 0) ? ":" : " ");
    last_sec = timeinfo.tm_sec;

    // Минуты (GREEN)
    if (timeinfo.tm_min != last_min) {
        tft.fillRect(130, 80, 55, 40, GC9A01A_BLACK);
        strftime(buf, sizeof(buf), "%M", &timeinfo);
        tft.setTextColor(GC9A01A_GREEN);
        tft.setTextSize(5);
        tft.setCursor(130, 80);
        tft.print(buf);
        last_min = timeinfo.tm_min;
    }

    // Дата (WHITE)
    if (timeinfo.tm_mday != last_date_day ||
        timeinfo.tm_mon  != last_date_month ||
        timeinfo.tm_year != last_date_year) {

        tft.fillRect(50, 150, 140, 20, GC9A01A_BLACK);
        strftime(buf, sizeof(buf), "%d.%m.%y", &timeinfo);
        tft.setTextColor(GC9A01A_WHITE);
        tft.setTextSize(2);

        int textWidth = strlen(buf) * 6 * 2;
        int xPos = 120 - (textWidth / 2);
        if (xPos < 10) xPos = 10;

        tft.setCursor(xPos, 155);
        tft.print(buf);

        last_date_day   = timeinfo.tm_mday;
        last_date_month = timeinfo.tm_mon;
        last_date_year  = timeinfo.tm_year;
    }
}

// ============================================================
// СКИН 2: PLANETS — планеты на орбитах
//
// Три точки летят по круговым орбитам:
//   Секунды — маленькая яркая точка, внешняя орбита r=108
//   Минуты  — средняя точка,         средняя орбита  r=88
//   Часы    — большая точка,          внутренняя орбита r=66
//
// За каждой планетой тянется хвост (след из затухающих точек).
// В центре — цифры ЧЧ:ММ и дата, как в скине ARCS.
// ============================================================

// Рисует планету с хвостом на орбите.
// angle — текущий угол в радианах (0 = верх, по часовой)
// r_orbit — радиус орбиты
// planet_r — радиус точки-планеты
// color — цвет планеты
// tail_steps — количество точек хвоста
