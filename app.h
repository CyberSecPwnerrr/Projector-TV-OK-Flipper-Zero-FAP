#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <gui/canvas.h>

#define CAT_COUNT 6
#define BTN_COUNT 12
#define MENU_COUNT 8
#define TIMINGS_MAX 1024

typedef enum {
    ScreenMenu,
    ScreenRun,
    ScreenPause,
    ScreenDone,
    ScreenAbout,
} Screen;

typedef enum {
    MenuTarget,
    MenuButton,
    MenuOutput,
    MenuSpeed,
    MenuRepeat,
    MenuLoop,
    MenuStart,
    MenuAbout,
} MenuItem;

typedef struct {
    uint8_t cat;
    uint8_t btn;
    uint8_t speed;
    uint8_t repeat;
    uint8_t loop;
    uint8_t output;
} Settings;

typedef struct {
    char brand[20];
    char proto[12];
    uint32_t a;
    uint32_t b;
    uint16_t count;
} Record;

typedef struct {
    Screen screen;
    Settings set;
    uint8_t row;
    uint8_t top;
    uint32_t index;
    uint32_t total;
    Record rec;
    const char* note;
} View;

void ui_draw(Canvas* canvas, const View* view);
