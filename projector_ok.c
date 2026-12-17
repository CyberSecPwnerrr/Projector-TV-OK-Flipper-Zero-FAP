/*
 * Projector/TV OK - sends the OK/Enter/Select button of every projector and/or
 * TV remote in Flipper-IRDB, one after another, most common brands first
 * (TV-B-Gone style, but for confirming a dialog instead of switching off).
 *
 * Controls (T-Embed: wheel = Up/Down, click = OK, side key = Back):
 *   Start screen  Up / Down picks Beamer, TV or Beamer + TV; OK starts
 *   OK short      start / pause / resume (after the end: start again)
 *   OK long       paused: send the shown code once more
 *   Up / Down     paused: previous / next code; running: faster / slower
 *   Left / Right  same as Up / Down (boards with a D-pad)
 *
 * Pausing keeps the code that was sent last on screen, so the code that made
 * the projector react can be found and repeated with a long OK.
 *   Back short    running: pause; paused / done: start screen; start screen: exit
 *   Back long     exit
 */
#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <gui/view_port.h>
#include <gui/elements.h>
#include <input/input.h>
#include <notification/notification_messages.h>
#include "../../lib/infrared/encoder_decoder/infrared.h"
#include "../../lib/infrared/worker/infrared_transmit.h"
#include <stdio.h>

#include "signals.h"

#define TAG "ProjectorOK"

#define FLAG_WAKE (1u << 0)
#define FLAG_EXIT (1u << 1)

static const uint32_t delays_ms[] = {40, 80, 120, 150, 250, 400, 600, 1000, 1500, 2500};
#define DELAY_COUNT     (sizeof(delays_ms) / sizeof(delays_ms[0]))
#define DELAY_DEFAULT   4 /* 250 ms; slow devices may need 400-600 ms */

typedef enum {
    StateIdle,
    StateRunning,
    StatePaused,
    StateDone,
} RunState;

typedef struct {
    FuriMutex* mutex;
    FuriMessageQueue* input_queue;
    ViewPort* view_port;
    Gui* gui;
    NotificationApp* notifications;
    FuriThread* worker;

    /* guarded by mutex */
    RunState state;
    uint32_t cur; /* code on screen: the one sent last, or picked while paused */
    uint32_t next; /* code the worker sends next while running */
    uint32_t delay_idx;
    uint32_t mode; /* index into po_categories, PO_CATEGORY_COUNT = all */
    uint32_t start; /* range of the chosen mode in po_signals */
    uint32_t end;
    bool resend; /* paused: worker sends po_signals[index] once */
    const char* error;
} App;

static void po_send(const PoSignal* s) {
    if(s->raw) {
        infrared_send_raw_ext(s->timings, s->timings_cnt, true, s->frequency, s->duty_cycle);
    } else {
        InfraredMessage msg = {
            .protocol = s->protocol,
            .address = s->address,
            .command = s->command,
            .repeat = false,
        };
        infrared_send(&msg, 1);
    }
}

static int32_t po_worker(void* ctx) {
    App* app = ctx;

    for(;;) {
        furi_mutex_acquire(app->mutex, FuriWaitForever);
        bool resend = app->resend;
        app->resend = false;
        bool running = app->state == StateRunning;
        uint32_t index = resend ? app->cur : app->next;
        uint32_t delay = delays_ms[app->delay_idx];
        uint32_t end = app->end;
        if(running && !resend) app->cur = index;
        furi_mutex_release(app->mutex);

        if(!running && !resend) {
            uint32_t f = furi_thread_flags_wait(FLAG_WAKE | FLAG_EXIT, FuriFlagWaitAny, FuriWaitForever);
            if(!(f & FuriFlagError) && (f & FLAG_EXIT)) break;
            continue;
        }
        view_port_update(app->view_port);

        notification_message(app->notifications, &sequence_blink_magenta_10);
        po_send(&po_signals[index]);
        /* Only stock Flipper API is used (no ESP32-port extras such as
         * furi_hal_infrared_get_last_tx_error): older port releases lack them
         * and the app would crash on start. */
        const char* err = NULL;

        furi_mutex_acquire(app->mutex, FuriWaitForever);
        app->error = err;
        if(err) {
            app->state = StatePaused;
        } else if(!resend && app->next == index) {
            if(index + 1 >= end) {
                if(app->state == StateRunning) app->state = StateDone;
            } else {
                app->next = index + 1;
            }
        }
        furi_mutex_release(app->mutex);
        view_port_update(app->view_port);

        if(resend || err) continue;

        /* Pause between two codes; cut short only by exit. */
        uint32_t f = furi_thread_flags_wait(FLAG_EXIT, FuriFlagWaitAny, delay);
        if(!(f & FuriFlagError) && (f & FLAG_EXIT)) break;
    }
    return 0;
}

static const char* po_mode_name(uint32_t mode) {
    return mode < PO_CATEGORY_COUNT ? po_categories[mode].name : "Beamer + TV";
}

static void po_draw(Canvas* canvas, void* ctx) {
    App* app = ctx;
    furi_mutex_acquire(app->mutex, FuriWaitForever);
    RunState state = app->state;
    uint32_t index = app->cur;
    uint32_t start = app->start;
    uint32_t total = app->end - app->start;
    uint32_t mode = app->mode;
    uint32_t delay = delays_ms[app->delay_idx];
    const char* error = app->error;
    furi_mutex_release(app->mutex);

    char buf[48];

    canvas_clear(canvas);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 2, 10, "Projector/TV OK");

    canvas_set_font(canvas, FontSecondary);
    const char* st = state == StateRunning ? "SENDING" :
                     state == StatePaused  ? "PAUSED" :
                     state == StateDone    ? "DONE" :
                                             "";
    canvas_draw_str_aligned(canvas, 126, 10, AlignRight, AlignBottom, st);

    if(state == StateIdle) {
        /* Start screen: pick what to send */
        for(uint32_t m = 0; m <= PO_CATEGORY_COUNT; m++) {
            uint32_t n = m < PO_CATEGORY_COUNT ?
                             po_categories[m].end - po_categories[m].start :
                             (uint32_t)PO_SIGNAL_COUNT;
            int y = 23 + m * 11;
            snprintf(buf, sizeof(buf), "%s (%lu)", po_mode_name(m), (unsigned long)n);
            if(m == mode) {
                canvas_draw_box(canvas, 0, y - 9, 128, 11);
                canvas_set_color(canvas, ColorWhite);
            }
            canvas_draw_str(canvas, 6, y, buf);
            canvas_set_color(canvas, ColorBlack);
        }
        if(error) canvas_draw_str(canvas, 2, 62, error);
        else elements_button_center(canvas, "Start");
        return;
    }

    const PoSignal* s = &po_signals[index];
    if(error) {
        canvas_draw_str_aligned(canvas, 64, 30, AlignCenter, AlignCenter, error);
        canvas_draw_str_aligned(canvas, 64, 40, AlignCenter, AlignCenter, "Check Infrared settings");
    } else {
        canvas_draw_str_aligned(canvas, 126, 22, AlignRight, AlignBottom, po_mode_name(mode));
        canvas_set_font(canvas, FontPrimary);
        canvas_draw_str(canvas, 2, 23, po_brands[s->brand]);
        canvas_set_font(canvas, FontSecondary);
        if(s->raw) {
            snprintf(buf, sizeof(buf), "RAW %lu kHz", (unsigned long)(s->frequency / 1000));
        } else {
            snprintf(
                buf,
                sizeof(buf),
                "%s A:%lX C:%lX",
                infrared_get_protocol_name(s->protocol),
                (unsigned long)s->address,
                (unsigned long)s->command);
        }
        canvas_draw_str(canvas, 2, 34, buf);
    }

    /* Progress */
    uint32_t shown = index - start + 1;
    snprintf(buf, sizeof(buf), "%lu/%lu  %lums", (unsigned long)shown, (unsigned long)total, (unsigned long)delay);
    canvas_draw_str(canvas, 2, 45, buf);
    canvas_draw_frame(canvas, 2, 47, 124, 5);
    canvas_draw_box(canvas, 3, 48, (122 * shown) / total, 3);

    switch(state) {
    case StateRunning:
        elements_button_center(canvas, "Pause");
        break;
    case StatePaused:
        elements_button_center(canvas, "Go");
        elements_button_left(canvas, "Prev");
        elements_button_right(canvas, "Next");
        break;
    default:
        elements_button_center(canvas, "Again");
        break;
    }
}

static void po_input(InputEvent* event, void* ctx) {
    App* app = ctx;
    furi_message_queue_put(app->input_queue, event, FuriWaitForever);
}

static void po_wake(App* app) {
    furi_thread_flags_set(furi_thread_get_id(app->worker), FLAG_WAKE);
}

static void po_speed(App* app, int dir) {
    if(dir < 0 && app->delay_idx > 0) app->delay_idx--;
    if(dir > 0 && app->delay_idx + 1 < DELAY_COUNT) app->delay_idx++;
}

static void po_step(App* app, int dir) {
    if(dir < 0 && app->cur > app->start) app->cur--;
    if(dir > 0 && app->cur + 1 < app->end) app->cur++;
    app->next = app->cur; /* resume starts with the picked code */
    app->state = StatePaused;
}

int32_t projector_ok_app(void* p) {
    UNUSED(p);
    App* app = malloc(sizeof(App));
    memset(app, 0, sizeof(App));
    app->mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    app->input_queue = furi_message_queue_alloc(8, sizeof(InputEvent));
    app->state = StateIdle;
    app->delay_idx = DELAY_DEFAULT;
    app->mode = 0;

    app->view_port = view_port_alloc();
    view_port_draw_callback_set(app->view_port, po_draw, app);
    view_port_input_callback_set(app->view_port, po_input, app);
    app->gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(app->gui, app->view_port, GuiLayerFullscreen);
    app->notifications = furi_record_open(RECORD_NOTIFICATION);

    app->worker = furi_thread_alloc_ex("ProjectorOkTx", 4096, po_worker, app);
    furi_thread_start(app->worker);

    InputEvent ev;
    bool exit = false;
    while(!exit) {
        if(furi_message_queue_get(app->input_queue, &ev, FuriWaitForever) != FuriStatusOk) continue;

        furi_mutex_acquire(app->mutex, FuriWaitForever);
        bool wake = false;
        RunState st = app->state;

        if(ev.key == InputKeyBack) {
            if(ev.type == InputTypeLong) {
                exit = true;
            } else if(ev.type == InputTypeShort) {
                if(st == StateRunning) {
                    app->state = StatePaused;
                } else if(st == StateIdle) {
                    exit = true;
                } else {
                    app->state = StateIdle;
                    app->error = NULL;
                }
            }
        } else if(ev.key == InputKeyOk) {
            if(ev.type == InputTypeShort) {
                app->error = NULL;
                if(st == StateRunning) {
                    app->state = StatePaused;
                } else if(st == StatePaused) {
                    app->state = StateRunning;
                    wake = true;
                } else { /* Idle / Done: from the top */
                    if(app->mode < PO_CATEGORY_COUNT) {
                        app->start = po_categories[app->mode].start;
                        app->end = po_categories[app->mode].end;
                    } else {
                        app->start = 0;
                        app->end = PO_SIGNAL_COUNT;
                    }
                    app->cur = app->next = app->start;
                    app->state = StateRunning;
                    wake = true;
                }
            } else if(ev.type == InputTypeLong && st != StateRunning && st != StateIdle) {
                app->error = NULL;
                app->resend = true;
                wake = true;
            }
        } else if(ev.type == InputTypeShort || ev.type == InputTypeRepeat) {
            int dir = (ev.key == InputKeyUp || ev.key == InputKeyLeft) ? -1 : 1;
            if(st == StateRunning) {
                po_speed(app, dir);
            } else if(st == StateIdle) {
                app->mode = (app->mode + PO_CATEGORY_COUNT + 1 + dir) % (PO_CATEGORY_COUNT + 1);
            } else {
                po_step(app, dir);
            }
        }
        furi_mutex_release(app->mutex);

        if(wake) po_wake(app);
        view_port_update(app->view_port);
    }

    furi_mutex_acquire(app->mutex, FuriWaitForever);
    app->state = StateIdle;
    furi_mutex_release(app->mutex);
    furi_thread_flags_set(furi_thread_get_id(app->worker), FLAG_EXIT);
    furi_thread_join(app->worker);
    furi_thread_free(app->worker);

    gui_remove_view_port(app->gui, app->view_port);
    view_port_free(app->view_port);
    furi_record_close(RECORD_GUI);
    furi_record_close(RECORD_NOTIFICATION);
    furi_message_queue_free(app->input_queue);
    furi_mutex_free(app->mutex);
    free(app);
    return 0;
}
