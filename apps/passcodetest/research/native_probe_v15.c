#include "hb_sdk.h"
#include "hb_silver_app.h"
#include "lvgl/lvgl.h"
#include <string.h>
#include "passcode_trace.h"
#include "passcode_layout.h"
#include "passcode_reset.h"
#include "passcode_ui_queue.h"
#include "hb_shared.h"

#define TEST_LOG "/Data/Passcode-Test.txt"

static lv_obj_t *status_label;

static bool known_firmware(void)
{
    const volatile uint16_t *names = (const volatile uint16_t *)0x083f510au;
    const volatile uint16_t *factory = (const volatile uint16_t *)0x0841bc30u;
    const volatile uint16_t *history = (const volatile uint16_t *)0x0842bd30u;
    return names[0] == 0xb51c && names[1] == 0x4601 &&
           factory[0] == 0xe92d && factory[1] == 0x41f0 &&
           history[0] == 0x480b && history[1] == 0xb510;
}

static void mark(const char *text)
{
    if (hb_fs_is_dir("/Data") || hb_fs_mkdir("/Data"))
        hb_fs_write(TEST_LOG, text, strlen(text));
}

/* Keep a rolling, bounded log. Touch motion must not consume the entire
 * recording before the user has a chance to select a menu item. */
#define LOG_HEADER "Passcode trace v15\n"
static char journal[4096];
static unsigned journal_size;
static bool started;
static bool setup_request;
static bool require_request;
static bool reset_request;
static volatile int reset_result;
static int reset_reported;

static bool readable(uintptr_t address, unsigned size)
{
    /* Native objects observed in both the 0x09 and 0x0b heap ranges. */
    return address >= 0x08000000u && address <= 0x0c000000u - size;
}

static void copy_text(char *destination, unsigned capacity, uintptr_t address)
{
    unsigned n = 0;
    if (readable(address, capacity)) {
        const unsigned char *source = (const unsigned char *)address;
        while (n + 1 < capacity && source[n] >= 32 && source[n] <= 126) {
            destination[n] = (char)source[n];
            ++n;
        }
    }
    destination[n] = 0;
}

static void checkpoint(const char *phase, void *self, uintptr_t argument)
{
    char line[320], action[97] = {0};
    uint32_t kind = 0, detail = 0;
    if (!strncmp(phase, "native_dispatch", 15))
        copy_text(action, sizeof(action), argument);
    if (!strncmp(phase, "native_event", 12) &&
        readable(argument, 12) && !(argument & 3)) {
        const uint32_t *message = (const uint32_t *)argument;
        kind = message[1];
        if (kind == 0x26 || kind == 5 || kind == 0x18 || kind == 16 ||
            kind == 0x6e447542u || kind == 0x70557542u || kind == 0x6c437542u)
            return; /* continuous touch, focus, and timer traffic */
        if (kind == 0x1e && readable(message[2], 12) && !(message[2] & 3)) {
            const uint32_t *event = (const uint32_t *)(uintptr_t)message[2];
            detail = event[1];
            if (detail == 0x2f) copy_text(action, sizeof(action), event[2]);
        }
    }
    if (!strncmp(action, "HandleButton", 12) ||
        !strncmp(action, "controller.HandleButton", 23)) {
        unsigned stage = setup_request && readable((uintptr_t)self, 0xe0) ?
            *((const unsigned char *)self + 0xdc) : 0;
        lv_snprintf(action, sizeof(action), "[keypad input] stage=%u", stage);
        argument = 0; /* A method-name address can also identify the digit. */
    } /* never record entered PIN digits */
    if (setup_request && kind == 0x1e && detail == 0x6384) {
        typedef void *(*get_ui_fn)(void);
        typedef void *(*find_fn)(void *, uint32_t, int);
        void *app = ((get_ui_fn)0x0841b40du)();
        unsigned found = 0;
        for (unsigned i = 0; app && i < 4; ++i)
            if (((find_fn)0x081fb927u)(app, 0x0dad1dd5u + i * 2, 1)) ++found;
        unsigned stage = readable((uintptr_t)self, 0xe0) ?
            *((const unsigned char *)self + 0xdc) : 0;
        lv_snprintf(action, sizeof(action), "required-dot-views=%u/4 stage=%u", found, stage);
    }
    int length = lv_snprintf(line, sizeof(line),
        "%s self=%08lx arg=%08lx event=%lx/%lx action=%s\n",
        phase, (unsigned long)(uintptr_t)self, (unsigned long)argument,
        (unsigned long)kind, (unsigned long)detail, action);
    if (length <= 0) return;
    if ((unsigned)length >= sizeof(line)) length = sizeof(line) - 1;
    const unsigned prefix = sizeof(LOG_HEADER) - 1;
    if (!journal_size) {
        memcpy(journal, LOG_HEADER, prefix);
        journal_size = prefix;
    }
    while (journal_size + (unsigned)length >= sizeof(journal)) {
        unsigned end = prefix;
        while (end < journal_size && journal[end] != '\n') ++end;
        if (end == journal_size) { journal_size = prefix; break; }
        ++end;
        memmove(journal + prefix, journal + end, journal_size - end);
        journal_size -= end - prefix;
    }
    memcpy(journal + journal_size, line, length);
    journal_size += length;
    journal[journal_size] = 0;
    mark(journal);
}

static void reset_code(void)
{
    typedef void *(*get_model_fn)(void);
    checkpoint("v15.reset.system.begin", 0, 0);
    void *model = ((get_model_fn)0x08400d09u)();
    if (!readable((uintptr_t)model, 0x40) || ((uintptr_t)model & 3)) {
        reset_result = -1;
        checkpoint("v15.reset.model.unavailable", 0, 0);
        return;
    }
    /* System passcode is key 1 in native descriptor 0x0871c08c. Key 0
     * (volume lock) is deliberately untouched. Only inspect backend metadata. */
    void *backend = *(void **)((unsigned char *)model + 0x3c);
    if (!readable((uintptr_t)backend, 4) || ((uintptr_t)backend & 3)) {
        reset_result = -1;
        checkpoint("v15.reset.backend.unavailable", 0, 0);
        return;
    }
    uintptr_t table = *(uintptr_t *)backend;
    if (!readable(table, 32) || (table & 3)) {
        reset_result = -1;
        checkpoint("v15.reset.table.unavailable", 0, 0);
        return;
    }
    checkpoint("v15.reset.backend", backend, table);
    checkpoint("v15.reset.status.method", 0, ((uintptr_t *)table)[0xc/4]);
    checkpoint("v15.reset.clear.routine", 0, 0x08498373u);
    /* 39A10023 backend 0x087f29c4 has HasCode at +0xc. Its actual reset
     * is the direct routine 0x08498372: empty its credential string, reset
     * lock state, and remove its two credential files. Vtable+0x1c is a
     * persistence dispatcher, so do not invoke it as a clear operation. */
    reset_result = passcode_reset_backend(backend, 0x087f29c4u, 0x08498201u,
        (void (*)(void *))0x08498373u);
    checkpoint(reset_result > 0 ? "v15.reset.system.verified.clear" :
        "v15.reset.system.stopped", 0, (uintptr_t)(int32_t)reset_result);
}

static void show_reset_status(lv_timer_t *timer)
{
    (void)timer;
    int result = reset_result;
    if (!result || result == reset_reported) return;
    reset_reported = result;
    lv_label_set_text(status_label, result == 1 ? "Passcode cleared. Reconnect USB." :
        (result == 2 ? "No system passcode is set." : "Reset stopped. Reconnect USB for log."));
}

static void run_native(void)
{
    if (hb_shared && hb_shared->prepare_unload == passcode_ui_cancel)
        hb_shared->prepare_unload = 0;
    if (!known_firmware()) return;
    checkpoint("v15.ui.message.entered", 0, 0);
    if (reset_request) { reset_code(); return; }
    void *parent = hb_silver_history_top();
    if (!parent) {
        checkpoint("v15.parent.unavailable", 0, 0);
        return;
    }
    {
        /* Management must also load the repair after a fresh boot. */
        checkpoint("v15.layout.repair.begin", 0, 0);
        if (!passcode_layout_install()) {
            checkpoint("v15.layout.repair.failed", 0, 0);
            return;
        }
        checkpoint("v15.layout.repair.ready", 0, 0);
    }
    checkpoint("v15.factory.begin", parent, 0);
    typedef void *(*get_fn)(void);
    typedef void *(*create_fn)(void *, uint32_t, uint32_t, int, void *, void *);
    typedef void (*push_fn)(void *, void *);
    void *factory = ((get_fn)0x0841bc99u)();
    /* IDs and controller class confirmed by diagnostics v2/v3 on 39A10023. */
    uint32_t screen_id = setup_request ? 0x0dad0a46u :
        (require_request ? 0x0dad0a36u : 0x0dad0a35u);
    uint32_t layout_id = setup_request ? 0x0dad0957u :
        (require_request ? 0x0dad093fu : 0x0dad093eu);
    checkpoint(setup_request ? "v15.first.setup" :
        (require_request ? "v15.require.direct" : "v15.manage.existing"), 0, screen_id);
    void *native = ((create_fn)0x0841bc31u)(factory, screen_id, layout_id, 0, 0, 0);
    checkpoint("v15.factory.end", native, native ? *(uintptr_t *)native : 0);
    /* The factory normally constructs TSilverCntlrTransitionAddon<
     * TSettingsPasscodeLockMenuCntlr>, rather than the unwrapped base.
     * Both tables and their RTTI are verified in the captured 39A10023 image. */
    uintptr_t native_table = native ? *(uintptr_t *)native : 0;
    bool expected = setup_request ?
        (native_table == 0x087cb02cu || native_table == 0x087d99fcu) :
        (require_request ? (native_table == 0x087c59c0u || native_table == 0x087b6e30u) :
         (native_table == 0x087cd7a0u || native_table == 0x087dc6ecu));
    if (!native || !expected || !passcode_trace_install(native, checkpoint)) {
        checkpoint("v15.unexpected.controller", native, 0);
        checkpoint("v15.controller.rejected", native, native_table);
        return;
    }
    checkpoint("v15.push.begin", native, (uintptr_t)parent);
    ((push_fn)0x081c4997u)(parent, native);
    /* Do not touch LVGL widgets after starting the native transition. */
    checkpoint("v15.push.returned", native, 0);
    if (setup_request) return; /* keypad has its own native view IDs */
    /* Controller+0x5c is an optional controller event field, NOT its live
     * view. Locate the table by the ID verified in this screen's View/VCvs
     * resources and Apple's passcode-require handler (0x08296144). Use the
     * same UI-app lookup as the SDK's live-view bridge. */
    typedef void *(*find_view_fn)(void *, uint32_t, int);
    void *uiapp = ((get_fn)0x0841b40du)();
    checkpoint("v15.uiapp", uiapp, 0);
    void *view = uiapp ? ((find_view_fn)0x081fb927u)(uiapp, 0x0dad2018u, 1) : 0;
    if (view) {
        uintptr_t table = *(uintptr_t *)view;
        checkpoint("v15.passcode.table", view, table);
        /* Only copy a verified firmware-owned table. Resident-generated
         * tables may be smaller and must not be copied as native tables. */
        bool firmware_table = !(table & 3u) && table >= 0x08680000u &&
            table <= 0x08900000u - 0x800u;
        bool armed = firmware_table && passcode_trace_watch_view(view);
        checkpoint(armed ? "v15.draw.armed" : "v15.draw.unavailable", view, table);
    } else {
        checkpoint("v15.table.not.found", native, 0);
    }
}

/* LVGL callbacks run inside the resident's draw_hook. Native navigation must
 * instead run from a Silver view-bound timer MESSAGE on the UI task. */
static void open_settings(lv_event_t *event)
{
    if (started || !known_firmware()) return;
    setup_request = (uintptr_t)lv_event_get_user_data(event) == 1;
    require_request = (uintptr_t)lv_event_get_user_data(event) == 2;
    reset_request = (uintptr_t)lv_event_get_user_data(event) == 3;
    if (hb_shared && hb_shared->prepare_unload &&
        hb_shared->prepare_unload != passcode_ui_cancel) {
        lv_label_set_text(status_label, "Another operation is finishing.");
        return;
    }
    journal_size = 0;
    checkpoint("v15.draw.request", 0, 0);
    void *view = hb_silver_probe_live_views();
    static const passcode_ui_timer_ops ops = {
        (void (*)(void *, void *, void *, void *))0x0841bdd1u,
        (void (*)(void *, int64_t))0x0841cd7bu,
        (void (*)(void *))0x0842484du,
        (void (*)(void *))0x0841c42du,
        (void (*)(void *))0x0841cd69u
    };
    if (!passcode_ui_queue(view, run_native, &ops)) {
        checkpoint("v15.queue.unavailable", view, 0);
        lv_label_set_text(status_label, "Could not queue native launch.");
        return;
    }
    started = true;
    if (hb_shared) hb_shared->prepare_unload = passcode_ui_cancel;
    lv_label_set_text(status_label, "Opening from UI message...");
    checkpoint("v15.draw.request.queued", view, 0);
}

static lv_obj_t *label(lv_obj_t *parent, int y, const char *text)
{
    lv_obj_t *item = lv_label_create(parent);
    lv_obj_set_width(item, 212);
    lv_label_set_long_mode(item, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(item, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(item, text);
    lv_obj_align(item, LV_ALIGN_TOP_MID, 0, y);
    return item;
}

HB_APP_ENTRY(payload_entry)
{
    started = false;
    reset_result = 0;
    reset_reported = 0;
    lv_obj_t *screen = lv_screen_active();
    lv_obj_t *title = label(screen, 42, "Passcode Test");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    label(screen, 103, "Reset clears the experimental system code. It does not erase media.");
    status_label = label(screen, 176, known_firmware() ? "Confirmation v15 ready" : "Unsupported firmware");

    lv_timer_create(show_reset_status, 100, NULL);
    const char *titles[] = {"Set passcode", "Manage passcode", "Reset passcode"};
    for (unsigned i = 0; i < 3; ++i) {
        lv_obj_t *button = lv_button_create(screen);
        lv_obj_set_size(button, 212, 48);
        lv_obj_align(button, LV_ALIGN_BOTTOM_MID, 0, -168 + (int)i * 58);
        lv_obj_add_event_cb(button, open_settings, LV_EVENT_CLICKED,
                           (void *)(uintptr_t)(i == 0 ? 1 : (i == 2 ? 3 : 0)));
        lv_obj_t *text = lv_label_create(button);
        lv_label_set_text(text, titles[i]);
        lv_obj_center(text);
        if (!known_firmware()) lv_obj_add_state(button, LV_STATE_DISABLED);
    }
}
