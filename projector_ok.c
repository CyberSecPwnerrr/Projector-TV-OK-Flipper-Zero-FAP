#include "app.h"
#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <input/input.h>
#include <notification/notification_messages.h>
#include <storage/storage.h>
#include <infrared.h>
#include <infrared_transmit.h>
#include <stdio.h>
#include <string.h>

#define SETTINGS_PATH APP_DATA_PATH("settings.bin")
#define SAVE_PATH EXT_PATH("infrared/Projector_OK_Saved.ir")
#define FLAG_WAKE (1u << 0)
#define FLAG_EXIT (1u << 1)

static const uint32_t delays[] = {40, 80, 150, 250, 400, 600, 1000, 1500, 2500};
#define DELAY_COUNT COUNT_OF(delays)

typedef struct {
    Record rec;
    uint32_t timings[TIMINGS_MAX];
} Signal;

typedef struct {
    View view;
    FuriMutex* mutex;
    FuriMessageQueue* queue;
    ViewPort* port;
    FuriThread* worker;
    Storage* storage;
    File* db;
    NotificationApp* notify;
    Signal* tx;
    Signal* shown;
    uint32_t next;
    bool resend;
    bool otg_was_on;
} App;

static bool db_load(App* app, uint32_t index, Signal* s) {
    uint32_t offset = 0;
    if(!storage_file_seek(app->db, 8 + index * 4, true)) return false;
    if(storage_file_read(app->db, &offset, 4) != 4) return false;
    if(!storage_file_seek(app->db, offset, true)) return false;
    Record* r = &s->rec;
    if(storage_file_read(app->db, r->brand, 20) != 20) return false;
    if(storage_file_read(app->db, r->proto, 12) != 12) return false;
    if(storage_file_read(app->db, &r->a, 4) != 4) return false;
    if(storage_file_read(app->db, &r->b, 4) != 4) return false;
    if(storage_file_read(app->db, &r->count, 2) != 2) return false;
    r->brand[19] = 0;
    r->proto[11] = 0;
    if(r->count > TIMINGS_MAX) return false;
    size_t size = r->count * 4;
    return storage_file_read(app->db, s->timings, size) == size;
}

static void db_open(App* app) {
    char path[64];
    char magic[4];
    uint32_t total = 0;
    storage_file_close(app->db);
    snprintf(
        path, sizeof(path), APP_ASSETS_PATH("db/c%u_b%u.bin"), app->view.set.cat, app->view.set.btn);
    if(storage_file_open(app->db, path, FSAM_READ, FSOM_OPEN_EXISTING)) {
        if(storage_file_read(app->db, magic, 4) != 4 || memcmp(magic, "PDB1", 4) ||
           storage_file_read(app->db, &total, 4) != 4)
            total = 0;
    }
    app->view.total = total;
    app->view.index = 0;
}

static bool show(App* app, uint32_t index) {
    if(!db_load(app, index, app->shown)) {
        app->view.note = "Database read error";
        return false;
    }
    app->view.index = index;
    app->view.rec = app->shown->rec;
    app->view.note = NULL;
    return true;
}

static void jump_brand(App* app, int dir) {
    char brand[20];
    strlcpy(brand, app->view.rec.brand, sizeof(brand));
    uint32_t i = app->view.index;
    while((dir > 0 && i + 1 < app->view.total) || (dir < 0 && i > 0)) {
        i += dir;
        if(!show(app, i) || strcmp(brand, app->view.rec.brand)) break;
    }
    app->next = app->view.index;
}

static void save_current(App* app) {
    const Record* r = &app->shown->rec;
    File* f = storage_file_alloc(app->storage);
    FuriString* s = furi_string_alloc();
    storage_simply_mkdir(app->storage, EXT_PATH("infrared"));
    bool ok = storage_file_open(f, SAVE_PATH, FSAM_WRITE, FSOM_OPEN_APPEND);
    if(ok) {
        if(!storage_file_size(f))
            furi_string_set(s, "Filetype: IR signals file\nVersion: 1\n");
        furi_string_cat_printf(
            s, "#\nname: %s_%lu\n", r->brand, (unsigned long)app->view.index + 1);
        if(r->proto[0]) {
            furi_string_cat_printf(s, "type: parsed\nprotocol: %s\n", r->proto);
            const uint32_t words[] = {r->a, r->b};
            const char* keys[] = {"address", "command"};
            for(size_t w = 0; w < 2; w++) {
                furi_string_cat_printf(s, "%s:", keys[w]);
                for(size_t i = 0; i < 4; i++)
                    furi_string_cat_printf(s, " %02X", (unsigned)((words[w] >> (8 * i)) & 0xFF));
                furi_string_cat_str(s, "\n");
            }
        } else {
            furi_string_cat_printf(
                s,
                "type: raw\nfrequency: %lu\nduty_cycle: %lu.%03lu000\ndata:",
                (unsigned long)r->a,
                (unsigned long)(r->b / 1000),
                (unsigned long)(r->b % 1000));
            for(size_t i = 0; i < r->count; i++)
                furi_string_cat_printf(s, " %lu", (unsigned long)app->shown->timings[i]);
            furi_string_cat_str(s, "\n");
        }
        size_t len = furi_string_size(s);
        ok = storage_file_write(f, furi_string_get_cstr(s), len) == len;
    }
    app->view.note = ok ? "Saved to Infrared app" : "Save failed";
    furi_string_free(s);
    storage_file_free(f);
}

static void transmit(const Signal* s, uint8_t repeat) {
    for(uint8_t i = 0; i < repeat; i++) {
        if(s->rec.proto[0]) {
            InfraredMessage msg = {
                .protocol = infrared_get_protocol_by_name(s->rec.proto),
                .address = s->rec.a,
                .command = s->rec.b,
                .repeat = false,
            };
            if(!infrared_is_protocol_valid(msg.protocol)) return;
            infrared_send(&msg, 1);
        } else {
            if(!s->rec.count || s->rec.a < 10000 || s->rec.a > 56000 || !s->rec.b ||
               s->rec.b > 1000)
                return;
            infrared_send_raw_ext(s->timings, s->rec.count, true, s->rec.a, s->rec.b / 1000.0f);
        }
        if(i + 1 < repeat) furi_delay_ms(50);
    }
}

static int32_t worker(void* ctx) {
    App* app = ctx;
    while(true) {
        if(furi_thread_flags_get() & FLAG_EXIT) break;
        furi_mutex_acquire(app->mutex, FuriWaitForever);
        bool resend = app->resend;
        bool running = app->view.screen == ScreenRun;
        app->resend = false;
        uint32_t index = resend ? app->view.index : app->next;
        uint32_t delay = delays[app->view.set.speed];
        uint8_t repeat = app->view.set.repeat;
        bool ready = (running || resend) && db_load(app, index, app->tx);
        if(ready) {
            app->view.index = index;
            app->view.rec = app->tx->rec;
            app->shown->rec = app->tx->rec;
            memcpy(app->shown->timings, app->tx->timings, app->tx->rec.count * 4);
        } else if(running || resend) {
            app->view.screen = ScreenPause;
            app->view.note = "Database read error";
        }
        furi_mutex_release(app->mutex);
        view_port_update(app->port);

        if(!ready) {
            uint32_t f = furi_thread_flags_wait(
                FLAG_WAKE | FLAG_EXIT, FuriFlagWaitAny, FuriWaitForever);
            if(!(f & FuriFlagError) && (f & FLAG_EXIT)) break;
            continue;
        }

        notification_message(app->notify, &sequence_blink_magenta_10);
        transmit(app->tx, repeat);
        if(resend) continue;

        furi_mutex_acquire(app->mutex, FuriWaitForever);
        if(app->next == index) {
            if(index + 1 < app->view.total) {
                app->next = index + 1;
            } else if(app->view.set.loop) {
                app->next = 0;
            } else if(app->view.screen == ScreenRun) {
                app->view.screen = ScreenDone;
                notification_message(app->notify, &sequence_success);
            }
        }
        furi_mutex_release(app->mutex);
        view_port_update(app->port);

        uint32_t f = furi_thread_flags_wait(FLAG_EXIT, FuriFlagWaitAny, delay);
        if(!(f & FuriFlagError) && (f & FLAG_EXIT)) break;
    }
    return 0;
}

static void apply_output(App* app) {
    uint8_t mode = app->view.set.output;
    FuriHalInfraredTxPin pin = FuriHalInfraredTxPinInternal;
    if(mode != 1) {
        if(!furi_hal_power_is_otg_enabled()) {
            furi_hal_power_enable_otg();
            furi_delay_ms(20);
        }
        pin = mode == 2 ? FuriHalInfraredTxPinExtPA7 : furi_hal_infrared_detect_tx_output();
    }
    if(pin == FuriHalInfraredTxPinInternal && !app->otg_was_on) furi_hal_power_disable_otg();
    furi_hal_infrared_set_tx_output(pin);
}

static void change(App* app, int dir) {
    Settings* s = &app->view.set;
    switch(app->view.row) {
    case MenuTarget:
        s->cat = (s->cat + CAT_COUNT + dir) % CAT_COUNT;
        db_open(app);
        break;
    case MenuButton:
        s->btn = (s->btn + BTN_COUNT + dir) % BTN_COUNT;
        db_open(app);
        break;
    case MenuSpeed:
        s->speed = (s->speed + DELAY_COUNT + dir) % DELAY_COUNT;
        break;
    case MenuRepeat:
        s->repeat = (s->repeat + 2 + dir) % 3 + 1;
        break;
    case MenuLoop:
        s->loop = !s->loop;
        break;
    case MenuOutput:
        s->output = (s->output + 3 + dir) % 3;
        break;
    default:
        break;
    }
}

static void start(App* app) {
    if(!app->view.total) return;
    apply_output(app);
    app->next = 0;
    if(show(app, 0)) app->view.screen = ScreenRun;
}

static bool handle(App* app, const InputEvent* e) {
    View* v = &app->view;
    bool press = e->type == InputTypeShort;
    bool move = press || e->type == InputTypeRepeat;
    int dir = (e->key == InputKeyUp || e->key == InputKeyLeft) ? -1 : 1;
    bool side = e->key == InputKeyLeft || e->key == InputKeyRight;

    if(e->key == InputKeyBack) {
        if(e->type == InputTypeLong) return false;
        if(!press) return true;
        if(v->screen == ScreenMenu) return false;
        v->screen = v->screen == ScreenRun ? ScreenPause : ScreenMenu;
        if(v->screen == ScreenMenu) v->index = 0;
    } else if(v->screen == ScreenMenu) {
        if(e->key == InputKeyOk) {
            if(!press) return true;
            if(v->row == MenuStart)
                start(app);
            else if(v->row == MenuAbout)
                v->screen = ScreenAbout;
            else
                change(app, 1);
        } else if(move && side) {
            change(app, dir);
        } else if(move) {
            v->row = (v->row + MENU_COUNT + dir) % MENU_COUNT;
            if(v->row < v->top) v->top = v->row;
            if(v->row > v->top + 3) v->top = v->row - 3;
        }
    } else if(v->screen == ScreenRun) {
        if(e->key == InputKeyOk && press) v->screen = ScreenPause;
        if(side && move) {
            if(dir < 0 && v->set.speed > 0) v->set.speed--;
            if(dir > 0 && v->set.speed + 1u < DELAY_COUNT) v->set.speed++;
        }
    } else if(v->screen == ScreenPause) {
        if(e->key == InputKeyOk) {
            if(press) {
                v->note = NULL;
                v->screen = ScreenRun;
            } else if(e->type == InputTypeLong) {
                save_current(app);
            }
        } else if(side && e->type == InputTypeLong) {
            jump_brand(app, dir);
        } else if(side && press) {
            if((dir < 0 && v->index > 0) || (dir > 0 && v->index + 1 < v->total))
                show(app, v->index + dir);
            app->next = v->index;
        } else if(e->key == InputKeyUp && press) {
            app->resend = true;
        } else if(e->key == InputKeyDown && press) {
            save_current(app);
        }
    } else if(v->screen == ScreenDone && e->key == InputKeyOk && press) {
        start(app);
    }
    return true;
}

static void draw_cb(Canvas* canvas, void* ctx) {
    App* app = ctx;
    furi_mutex_acquire(app->mutex, FuriWaitForever);
    ui_draw(canvas, &app->view);
    furi_mutex_release(app->mutex);
}

static void input_cb(InputEvent* event, void* ctx) {
    furi_message_queue_put(ctx, event, FuriWaitForever);
}

static void settings_io(App* app, bool write) {
    File* f = storage_file_alloc(app->storage);
    Settings s = app->view.set;
    if(storage_file_open(
           f,
           SETTINGS_PATH,
           write ? FSAM_WRITE : FSAM_READ,
           write ? FSOM_CREATE_ALWAYS : FSOM_OPEN_EXISTING)) {
        if(write) {
            storage_file_write(f, &s, sizeof(s));
        } else if(
            storage_file_read(f, &s, sizeof(s)) == sizeof(s) && s.cat < CAT_COUNT &&
            s.btn < BTN_COUNT && s.speed < DELAY_COUNT && s.repeat >= 1 && s.repeat <= 3 &&
            s.loop <= 1 && s.output <= 2) {
            app->view.set = s;
        }
    }
    storage_file_free(f);
}

int32_t projector_ok_app(void* p) {
    UNUSED(p);
    App* app = malloc(sizeof(App));
    memset(app, 0, sizeof(App));
    app->view.set.speed = 3;
    app->view.set.repeat = 1;
    app->tx = malloc(sizeof(Signal));
    app->shown = malloc(sizeof(Signal));
    app->mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    app->queue = furi_message_queue_alloc(8, sizeof(InputEvent));
    app->storage = furi_record_open(RECORD_STORAGE);
    app->notify = furi_record_open(RECORD_NOTIFICATION);
    app->db = storage_file_alloc(app->storage);
    app->otg_was_on = furi_hal_power_is_otg_enabled();
    settings_io(app, false);
    db_open(app);

    app->port = view_port_alloc();
    view_port_draw_callback_set(app->port, draw_cb, app);
    view_port_input_callback_set(app->port, input_cb, app->queue);
    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, app->port, GuiLayerFullscreen);
    app->worker = furi_thread_alloc_ex("ProjectorTx", 2048, worker, app);
    furi_thread_start(app->worker);

    InputEvent event;
    bool alive = true;
    while(alive) {
        if(furi_message_queue_get(app->queue, &event, FuriWaitForever) != FuriStatusOk) continue;
        furi_mutex_acquire(app->mutex, FuriWaitForever);
        Screen before = app->view.screen;
        alive = handle(app, &event);
        bool wake = app->resend || (before != ScreenRun && app->view.screen == ScreenRun);
        furi_mutex_release(app->mutex);
        if(wake) furi_thread_flags_set(furi_thread_get_id(app->worker), FLAG_WAKE);
        view_port_update(app->port);
    }

    furi_thread_flags_set(furi_thread_get_id(app->worker), FLAG_EXIT);
    furi_thread_join(app->worker);
    furi_thread_free(app->worker);
    settings_io(app, true);
    furi_hal_infrared_set_tx_output(FuriHalInfraredTxPinInternal);
    if(!app->otg_was_on) furi_hal_power_disable_otg();

    gui_remove_view_port(gui, app->port);
    view_port_free(app->port);
    storage_file_free(app->db);
    furi_record_close(RECORD_GUI);
    furi_record_close(RECORD_STORAGE);
    furi_record_close(RECORD_NOTIFICATION);
    furi_message_queue_free(app->queue);
    furi_mutex_free(app->mutex);
    free(app->shown);
    free(app->tx);
    free(app);
    return 0;
}
