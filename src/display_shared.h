// display_shared.h — внутренние объекты общие между модулями дисплея
// Включать только в display_*.cpp и skin_*.cpp файлы
#pragma once
#include "display.h"
#include "config.h"
#include <Adafruit_GC9A01A.h>
#include <math.h>
#include <time.h>

// Глобальный объект дисплея — определён в display_core.cpp
extern Adafruit_GC9A01A tft;

// Активный скин — определён в display_core.cpp
extern ClockSkin activeSkin;

// NTP статус и кэш времени — определены в display_core.cpp
extern char  ntp_status[32];
extern bool  time_synced;
extern int   last_min;
extern int   last_hour;
extern int   last_sec;
extern int   last_date_day;
extern int   last_date_month;
extern int   last_date_year;

// Прогресс дуг (скин Arcs) — определены в display_core.cpp
extern float last_sec_progress;
extern float last_min_progress;
extern float last_hour_progress;

// Кэш планет (скин Planets) — определены в skin_planets.cpp
extern float last_planet_sec_angle;
extern float last_planet_min_angle;
extern float last_planet_hour_angle;
extern bool  planets_stars_drawn;
extern bool  planets_orbits_drawn;
extern bool  planets_calibrated;
extern unsigned long planets_sec_off;
extern unsigned long planets_min_off;
extern unsigned long planets_hour_off;
extern unsigned long planets_last_min_draw;
extern unsigned long planets_last_hour_draw;

// Функции из display_core.cpp используемые в других модулях
void drawArcSegment(uint16_t color, float prev_progress, float curr_progress,
                    int radius, int thickness);
uint16_t blendColor565(uint16_t a, uint16_t b, float t);
void drawIcon(int x, int y, const uint16_t* icon, int w, int h);
void drawNoTime();

// Forward declarations скинов
void clock_draw_arcs();    // определена в skin_arcs.cpp
