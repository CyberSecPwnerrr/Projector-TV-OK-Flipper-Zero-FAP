#include "app.h"
#include <gui/elements.h>
#include <stdio.h>

static const char* const cat_names[CAT_COUNT] =
    {"Projectors", "TVs", "Soundbars", "Streaming", "Cable Box", "DVD/Bluray"};
static const char* const btn_names[BTN_COUNT] =
    {"OK", "Power", "Mute", "Vol +", "Vol -", "Source", "Menu", "Back", "Up", "Down", "Left", "Right"};
static const char* const speed_names[] =
    {"40ms", "80ms", "150ms", "250ms", "400ms", "600ms", "1s", "1.5s", "2.5s"};
static const char* const out_names[] = {"Auto", "Internal", "Ext A7 (p2)"};
static const char* const labels[MENU_COUNT] =
    {"Target", "Button", "IR", "Delay", "Repeat", "Loop", "Start", "Credits"};

static void draw_menu(Canvas* c, const View* v) {
    char buf[32];
    canvas_set_font(c, FontPrimary);
    canvas_draw_str(c, 2, 10, "Projector/TV Remote");
    canvas_draw_line(c, 0, 12, 127, 12);
    canvas_set_font(c, FontSecondary);
    for(uint8_t i = 0; i < 4; i++) {
        uint8_t item = v->top + i;
        uint8_t y = 23 + i * 11;
        if(item == v->row) {
            canvas_draw_rbox(c, 0, y - 9, 124, 11, 2);
            canvas_set_color(c, ColorWhite);
        }
        canvas_draw_str(c, 4, y, labels[item]);
        const char* val = NULL;
        if(item == MenuTarget) val = cat_names[v->set.cat];
        if(item == MenuButton) val = btn_names[v->set.btn];
        if(item == MenuSpeed) val = speed_names[v->set.speed];
        if(item == MenuLoop) val = v->set.loop ? "On" : "Off";
        if(item == MenuOutput) val = out_names[v->set.output];
        if(item == MenuRepeat) {
            snprintf(buf, sizeof(buf), "x%u", v->set.repeat);
            val = buf;
        }
        if(item == MenuStart) {
            snprintf(buf, sizeof(buf), "%lu codes", (unsigned long)v->total);
            val = buf;
        }
        if(val) {
            char out[36];
            snprintf(out, sizeof(out), item < MenuStart ? "< %s >" : "%s", val);
            canvas_draw_str_aligned(c, 120, y, AlignRight, AlignBottom, out);
        }
        canvas_set_color(c, ColorBlack);
    }
    elements_scrollbar_pos(c, 128, 14, 50, v->row, MENU_COUNT);
}

void ui_draw(Canvas* c, const View* v) {
    char buf[48];
    canvas_clear(c);
    canvas_set_color(c, ColorBlack);
    if(v->screen == ScreenMenu) {
        draw_menu(c, v);
        return;
    }
    if(v->screen == ScreenAbout) {
        canvas_set_font(c, FontPrimary);
        canvas_draw_str(c, 2, 10, "Credits");
        canvas_set_font(c, FontSecondary);
        canvas_draw_str(c, 2, 23, "Cybersecpwnerrr");
        canvas_draw_str(c, 8, 32, "Flipper Zero Fap");
        canvas_draw_str(c, 2, 45, "HDMI1online");
        canvas_draw_str(c, 8, 54, "ESP32 Port T Embed");
        canvas_draw_str(c, 2, 63, "Codes: Flipper-IRDB");
        return;
    }
    canvas_set_font(c, FontSecondary);
    snprintf(buf, sizeof(buf), "%s: %s", cat_names[v->set.cat], btn_names[v->set.btn]);
    canvas_draw_str(c, 2, 9, buf);
    canvas_draw_str_aligned(
        c,
        126,
        9,
        AlignRight,
        AlignBottom,
        v->screen == ScreenRun ? "SEND" : v->screen == ScreenPause ? "PAUSE" : "DONE");
    canvas_set_font(c, FontPrimary);
    canvas_draw_str(c, 2, 21, v->rec.brand);
    canvas_set_font(c, FontSecondary);
    if(v->note) {
        canvas_draw_str(c, 2, 31, v->note);
    } else if(!v->rec.proto[0]) {
        snprintf(buf, sizeof(buf), "RAW %lu kHz", (unsigned long)(v->rec.a / 1000));
        canvas_draw_str(c, 2, 31, buf);
    } else {
        snprintf(
            buf,
            sizeof(buf),
            "%s A:%lX C:%lX",
            v->rec.proto,
            (unsigned long)v->rec.a,
            (unsigned long)v->rec.b);
        canvas_draw_str(c, 2, 31, buf);
    }
    snprintf(
        buf,
        sizeof(buf),
        "%lu/%lu  %s",
        (unsigned long)(v->index + 1),
        (unsigned long)v->total,
        speed_names[v->set.speed]);
    canvas_draw_str(c, 2, 42, buf);
    canvas_draw_frame(c, 2, 44, 124, 5);
    if(v->total) canvas_draw_box(c, 3, 45, 122 * (v->index + 1) / v->total, 3);
    if(v->screen == ScreenRun) {
        elements_button_center(c, "Pause");
    } else if(v->screen == ScreenPause) {
        elements_button_left(c, "Prev");
        elements_button_center(c, "Go");
        elements_button_right(c, "Next");
    } else {
        elements_button_center(c, "Again");
    }
}
