/*
 * Friendly Mode - a safe little menu to hand your Flipper to a friend.
 *
 * Press Right on the home screen and Tuni says hello. Then press Left, Up, Right on
 * Tuni's page to open the secret Friendly menu. (It is also in Apps > Tools.)
 *
 *   - Tell me a joke:       a random joke, press OK for another
 *   - Good USB: Joke        types a random joke into Notepad on a Windows PC
 *   - Good USB: TuesdayAI   opens the TuesdayAI website on a Windows PC
 *
 * Back on Tuni's page just goes home. Back on the Friendly menu leaves AND locks the
 * Flipper, so a friend pressing Back lands on the lock screen, not in the rest of the
 * Flipper (press Back three times to unlock, as normal).
 *
 * The Good USB items write a normal Bad USB (DuckyScript) file and open it in the Bad USB
 * app, then come back here when that app is closed.
 *
 * Part of Photon firmware by PhotoTyler.
 */

#include <furi.h>
#include <furi_hal_random.h>
#include <gui/gui.h>
#include <gui/view.h>
#include <gui/view_dispatcher.h>
#include <gui/modules/submenu.h>
#include <gui/modules/widget.h>
#include <storage/storage.h>
#include <loader/loader.h>
#include <desktop/desktop.h>
#include "friendly_mode_icons.h"

#define TAG "FriendlyMode"

#define GOOD_USB_DIR      EXT_PATH("badusb/Good USB")
#define GOOD_USB_JOKE     GOOD_USB_DIR "/Joke in Notepad.txt"
#define GOOD_USB_TUESDAY  GOOD_USB_DIR "/Open TuesdayAI.txt"
#define BAD_USB_APP_NAME  "Bad KB"
#define FRIENDLY_APP_PATH EXT_PATH("apps/Tools/friendly_mode.fap")
#define FRIENDLY_ARG_MENU "menu" // start straight on the menu (coming back from Good USB)
#define SECRET_STEP_MS    2000 // time allowed between the Left, Up, Right presses

// Clean jokes only. No double quotes, @ or # in them: those keys differ between UK and US
// keyboards, so they could come out wrong when typed into Notepad.
static const char* const jokes[] = {
    "Why did the scarecrow win an award? Because he was outstanding in his field.",
    "What do you call a fake noodle? An impasta.",
    "Why don't eggs tell jokes? They'd crack each other up.",
    "What do you call a bear with no teeth? A gummy bear.",
    "Why can't a bicycle stand up on its own? It's two tired.",
    "What do you call a fish wearing a bowtie? Sofishticated.",
    "Why did the computer go to the doctor? It had a virus.",
    "What do you call a sleeping dinosaur? A dino-snore.",
    "Why did the maths book look sad? It had too many problems.",
    "What's orange and sounds like a parrot? A carrot.",
    "Why do bees have sticky hair? They use honeycombs.",
    "What do you call a cow with no legs? Ground beef.",
    "Why did the golfer bring two pairs of trousers? In case he got a hole in one.",
    "How does a penguin build its house? Igloos it together.",
    "What did the ocean say to the beach? Nothing, it just waved.",
    "Why are ghosts bad liars? You can see right through them.",
    "What do you call a dog magician? A labracadabrador.",
    "Why did the cookie go to hospital? It felt crummy.",
    "What did one wall say to the other? I'll meet you at the corner.",
    "Why was the broom late? It over-swept.",
    "What do you call a pig that knows karate? A pork chop.",
    "Why did the dolphin cross the beach? To get to the other tide.",
    "What has ears but cannot hear? A cornfield.",
    "Why don't skeletons fight each other? They don't have the guts.",
    "What do you call cheese that isn't yours? Nacho cheese.",
    "How do you organise a space party? You planet.",
    "Why did the robot go on holiday? To recharge its batteries.",
    "What's a computer's favourite snack? Microchips.",
    "Why was the Flipper so calm? It had good vibrations.",
    "What did the left eye say to the right eye? Between you and me, something smells.",
    "Why did the tomato blush? It saw the salad dressing.",
    "What do you call a lazy kangaroo? A pouch potato.",
    "How do you make a tissue dance? Put a little boogie in it.",
    "Why are frogs so happy? They eat whatever bugs them.",
    "What kind of tree fits in your hand? A palm tree.",
    "Why did the photon not need a suitcase? It was travelling light.",
    "Why did the light bulb fail school? It wasn't very bright.",
    "What do you call an alligator in a vest? An investigator.",
    "Why did the banana go to the doctor? It wasn't peeling well.",
    "What do clouds wear under their clothes? Thunderwear.",
};

typedef enum {
    FriendlyViewTuni,
    FriendlyViewMenu,
    FriendlyViewJoke,
} FriendlyView;

typedef enum {
    FriendlyItemJoke,
    FriendlyItemGoodUsbJoke,
    FriendlyItemGoodUsbTuesday,
} FriendlyItem;

typedef struct {
    Gui* gui;
    ViewDispatcher* view_dispatcher;
    Submenu* menu;
    Widget* joke;
    View* tuni;
    FuriTimer* tuni_timer;
    FriendlyView current;
    size_t last_joke;
    bool lock_on_exit;
    uint8_t secret_step;
    uint32_t secret_tick;
} FriendlyApp;

typedef struct {
    uint32_t frame; // counts up every 100 ms
    int8_t look_x; // where Tuni's eyes look: -1, 0 or 1
    int8_t look_y;
    uint32_t look_until;
} TuniModel;

static size_t friendly_random_joke(FriendlyApp* app) {
    const size_t count = COUNT_OF(jokes);
    size_t pick = furi_hal_random_get() % count;
    if(pick == app->last_joke) pick = (pick + 1) % count; // never the same one twice in a row
    app->last_joke = pick;
    return pick;
}

static void friendly_switch(FriendlyApp* app, FriendlyView view) {
    app->current = view;
    view_dispatcher_switch_to_view(app->view_dispatcher, view);
}

/* ---------- joke screen ---------- */

static void friendly_joke_button(GuiButtonType button, InputType type, void* context);

static void friendly_show_joke(FriendlyApp* app) {
    widget_reset(app->joke);
    widget_add_string_element(
        app->joke, 64, 2, AlignCenter, AlignTop, FontPrimary, "Here's a joke!");
    widget_add_text_box_element(
        app->joke, 2, 14, 124, 36, AlignCenter, AlignCenter, jokes[friendly_random_joke(app)], false);
    widget_add_button_element(app->joke, GuiButtonTypeCenter, "Another", friendly_joke_button, app);
    friendly_switch(app, FriendlyViewJoke);
}

static void friendly_joke_button(GuiButtonType button, InputType type, void* context) {
    FriendlyApp* app = context;
    if(button == GuiButtonTypeCenter && type == InputTypeShort) {
        friendly_show_joke(app);
    }
}

/* ---------- Good USB ---------- */

static bool friendly_write_file(const char* path, const char* text) {
    Storage* storage = furi_record_open(RECORD_STORAGE);
    storage_simply_mkdir(storage, EXT_PATH("badusb"));
    storage_simply_mkdir(storage, GOOD_USB_DIR);
    File* file = storage_file_alloc(storage);
    bool ok = storage_file_open(file, path, FSAM_WRITE, FSOM_CREATE_ALWAYS);
    if(ok) {
        const size_t len = strlen(text);
        ok = storage_file_write(file, text, len) == len;
    }
    storage_file_close(file);
    storage_file_free(file);
    furi_record_close(RECORD_STORAGE);
    return ok;
}

// Opens the script in the Bad USB app, and comes back to Friendly Mode when it is closed
static void friendly_run_good_usb(FriendlyApp* app, const char* path) {
    Loader* loader = furi_record_open(RECORD_LOADER);
    loader_clear_launch_queue(loader); // the queue is small (4) and overfilling it crashes
    loader_enqueue_launch(loader, BAD_USB_APP_NAME, path, LoaderDeferredLaunchFlagGui);
    loader_enqueue_launch(loader, FRIENDLY_APP_PATH, FRIENDLY_ARG_MENU, LoaderDeferredLaunchFlagGui);
    furi_record_close(RECORD_LOADER);
    view_dispatcher_stop(app->view_dispatcher);
}

static void friendly_good_usb_joke(FriendlyApp* app) {
    FuriString* script = furi_string_alloc_printf(
        "REM Good USB: types a joke into Notepad (Windows)\n"
        "REM Made by Friendly Mode in Photon\n"
        "DELAY 1000\n"
        "GUI r\n"
        "DELAY 600\n"
        "STRING notepad\n"
        "ENTER\n"
        "DELAY 1500\n"
        "STRING %s\n"
        "ENTER\n",
        jokes[friendly_random_joke(app)]);
    bool ok = friendly_write_file(GOOD_USB_JOKE, furi_string_get_cstr(script));
    furi_string_free(script);
    if(ok) friendly_run_good_usb(app, GOOD_USB_JOKE);
}

static void friendly_good_usb_tuesday(FriendlyApp* app) {
    const char* script = "REM Good USB: opens the TuesdayAI website (Windows)\n"
                         "REM Made by Friendly Mode in Photon\n"
                         "DELAY 1000\n"
                         "GUI r\n"
                         "DELAY 600\n"
                         "STRING https://tuesdayai.co.uk\n"
                         "DELAY 200\n"
                         "ENTER\n";
    if(friendly_write_file(GOOD_USB_TUESDAY, script)) {
        friendly_run_good_usb(app, GOOD_USB_TUESDAY);
    }
}

/* ---------- menu ---------- */

static void friendly_menu_callback(void* context, uint32_t index) {
    FriendlyApp* app = context;
    switch(index) {
    case FriendlyItemJoke:
        friendly_show_joke(app);
        break;
    case FriendlyItemGoodUsbJoke:
        friendly_good_usb_joke(app);
        break;
    case FriendlyItemGoodUsbTuesday:
        friendly_good_usb_tuesday(app);
        break;
    default:
        break;
    }
}

/* ---------- Tuni's page (opened with Right on the home screen) ---------- */

static void friendly_tuni_draw(Canvas* canvas, void* model_ptr) {
    TuniModel* model = model_ptr;
    canvas_clear(canvas);
    canvas_set_color(canvas, ColorBlack);

    canvas_draw_icon(canvas, 2, 1, &I_Tuni_44x62);

    // Eyes: big rounded squares that blink every few seconds and look where you press
    const bool blink = (model->frame % 40) >= 38;
    for(uint8_t i = 0; i < 2; i++) {
        const int32_t x = (i == 0 ? 13 : 27) + model->look_x;
        const int32_t y = 13 + model->look_y;
        if(blink) {
            canvas_draw_line(canvas, x, y + 4, x + 7, y + 4);
        } else {
            canvas_draw_rbox(canvas, x, y, 8, 9, 2);
            canvas_set_color(canvas, ColorWhite);
            canvas_draw_dot(canvas, x + 2, y + 2);
            canvas_draw_dot(canvas, x + 3, y + 2);
            canvas_draw_dot(canvas, x + 2, y + 3);
            canvas_set_color(canvas, ColorBlack);
        }
    }

    // Antenna light flashes now and then
    if((model->frame % 20) >= 17) {
        canvas_set_color(canvas, ColorWhite);
        canvas_draw_dot(canvas, 27, 3);
        canvas_set_color(canvas, ColorBlack);
    }

    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str_aligned(canvas, 88, 2, AlignCenter, AlignTop, "Hi, I'm Tuni!");
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str_aligned(canvas, 88, 14, AlignCenter, AlignTop, "Tuesday AI's robot");

    canvas_draw_rbox(canvas, 51, 26, 76, 36, 3);
    canvas_set_color(canvas, ColorWhite);
    canvas_draw_str_aligned(canvas, 88, 29, AlignCenter, AlignTop, "Come visit me at");
    canvas_draw_str_aligned(canvas, 88, 40, AlignCenter, AlignTop, "world.tuesdayai");
    canvas_draw_str_aligned(canvas, 88, 50, AlignCenter, AlignTop, ".co.uk");
}

static void friendly_tuni_tick(void* context) {
    FriendlyApp* app = context;
    with_view_model(
        app->tuni,
        TuniModel * model,
        {
            model->frame++;
            if(model->look_until && model->frame >= model->look_until) {
                model->look_x = 0;
                model->look_y = 0;
                model->look_until = 0;
            }
        },
        true);
}

static bool friendly_tuni_input(InputEvent* event, void* context) {
    FriendlyApp* app = context;
    if(event->type != InputTypeShort && event->type != InputTypePress) return false;

    if(event->type == InputTypePress) {
        // Tuni looks towards the arrow you press
        int8_t dx = 0, dy = 0;
        if(event->key == InputKeyLeft) dx = -1;
        if(event->key == InputKeyRight) dx = 1;
        if(event->key == InputKeyUp) dy = -1;
        if(event->key == InputKeyDown) dy = 1;
        if(dx || dy) {
            with_view_model(
                app->tuni,
                TuniModel * model,
                {
                    model->look_x = dx;
                    model->look_y = dy;
                    model->look_until = model->frame + 15;
                },
                true);
        }
        return false;
    }

    if(event->key == InputKeyBack) return false; // goes to the navigation callback: leave

    // The secret: Left, Up, Right, fairly quickly
    static const InputKey secret[] = {InputKeyLeft, InputKeyUp, InputKeyRight};
    const uint32_t now = furi_get_tick();
    if(app->secret_step && now - app->secret_tick > furi_ms_to_ticks(SECRET_STEP_MS)) {
        app->secret_step = 0;
    }
    if(event->key == secret[app->secret_step]) {
        app->secret_step++;
        app->secret_tick = now;
        if(app->secret_step == COUNT_OF(secret)) {
            app->secret_step = 0;
            friendly_switch(app, FriendlyViewMenu);
        }
    } else {
        app->secret_step = (event->key == secret[0]) ? 1 : 0;
        app->secret_tick = now;
    }
    return true;
}

/* ---------- navigation ---------- */

static bool friendly_navigation(void* context) {
    FriendlyApp* app = context;
    if(app->current == FriendlyViewJoke) {
        friendly_switch(app, FriendlyViewMenu);
    } else if(app->current == FriendlyViewMenu) {
        // Leaving the friendly menu locks the Flipper, so a friend ends up on the lock screen
        app->lock_on_exit = true;
        view_dispatcher_stop(app->view_dispatcher);
    } else {
        view_dispatcher_stop(app->view_dispatcher); // Tuni's page: just go home
    }
    return true;
}

int32_t friendly_mode_app(void* p) {
    const char* arg = p;
    const bool start_on_menu = arg && strcmp(arg, FRIENDLY_ARG_MENU) == 0;
    FriendlyApp* app = malloc(sizeof(FriendlyApp));
    app->last_joke = SIZE_MAX;
    app->lock_on_exit = false;
    app->secret_step = 0;
    app->secret_tick = 0;

    app->gui = furi_record_open(RECORD_GUI);
    app->view_dispatcher = view_dispatcher_alloc();
    view_dispatcher_set_event_callback_context(app->view_dispatcher, app);
    view_dispatcher_set_navigation_event_callback(app->view_dispatcher, friendly_navigation);
    view_dispatcher_attach_to_gui(app->view_dispatcher, app->gui, ViewDispatcherTypeFullscreen);

    app->menu = submenu_alloc();
    submenu_set_header(app->menu, "Friendly Mode :)");
    submenu_add_item(app->menu, "Tell me a joke", FriendlyItemJoke, friendly_menu_callback, app);
    submenu_add_item(
        app->menu, "Good USB: Joke", FriendlyItemGoodUsbJoke, friendly_menu_callback, app);
    submenu_add_item(
        app->menu, "Good USB: TuesdayAI", FriendlyItemGoodUsbTuesday, friendly_menu_callback, app);
    view_dispatcher_add_view(app->view_dispatcher, FriendlyViewMenu, submenu_get_view(app->menu));

    app->joke = widget_alloc();
    view_dispatcher_add_view(app->view_dispatcher, FriendlyViewJoke, widget_get_view(app->joke));

    app->tuni = view_alloc();
    view_allocate_model(app->tuni, ViewModelTypeLocking, sizeof(TuniModel));
    view_set_context(app->tuni, app);
    view_set_draw_callback(app->tuni, friendly_tuni_draw);
    view_set_input_callback(app->tuni, friendly_tuni_input);
    view_dispatcher_add_view(app->view_dispatcher, FriendlyViewTuni, app->tuni);
    app->tuni_timer = furi_timer_alloc(friendly_tuni_tick, FuriTimerTypePeriodic, app);
    furi_timer_start(app->tuni_timer, furi_ms_to_ticks(100));

    friendly_switch(app, start_on_menu ? FriendlyViewMenu : FriendlyViewTuni);
    view_dispatcher_run(app->view_dispatcher);

    furi_timer_stop(app->tuni_timer);
    furi_timer_free(app->tuni_timer);

    view_dispatcher_remove_view(app->view_dispatcher, FriendlyViewMenu);
    view_dispatcher_remove_view(app->view_dispatcher, FriendlyViewJoke);
    view_dispatcher_remove_view(app->view_dispatcher, FriendlyViewTuni);
    submenu_free(app->menu);
    widget_free(app->joke);
    view_free(app->tuni);
    view_dispatcher_free(app->view_dispatcher);
    furi_record_close(RECORD_GUI);

    if(app->lock_on_exit) {
        // The desktop locks as soon as this app has closed
        Desktop* desktop = furi_record_open(RECORD_DESKTOP);
        desktop_api_lock(desktop);
        furi_record_close(RECORD_DESKTOP);
    }

    free(app);
    return 0;
}
