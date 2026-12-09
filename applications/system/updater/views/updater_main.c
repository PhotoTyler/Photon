#include <gui/gui_i.h>
#include <gui/view.h>
#include <gui/elements.h>
#include <gui/canvas.h>
#include <assets_icons.h>
#include <furi.h>
#include <input/input.h>

#include "../updater_i.h"
#include "updater_main.h"

struct UpdaterMainView {
    View* view;
    ViewDispatcher* view_dispatcher;
    FuriPubSubSubscription* subscription;
    void* context;
};

static const uint8_t PROGRESS_RENDER_STEP = 1; /* percent, to limit rendering rate */

typedef struct {
    FuriString* status;
    uint8_t progress, rendered_progress;
    bool failed;
} UpdaterProgressModel;

void updater_main_model_set_state(
    UpdaterMainView* main_view,
    const char* message,
    uint8_t progress,
    bool failed) {
    bool update = false;
    with_view_model(
        main_view->view,
        UpdaterProgressModel * model,
        {
            model->failed = failed;
            model->progress = progress;
            if(furi_string_cmp_str(model->status, message)) {
                furi_string_set(model->status, message);
                model->rendered_progress = progress;
                update = true;
            } else if(
                (model->rendered_progress > progress) ||
                ((progress - model->rendered_progress) > PROGRESS_RENDER_STEP)) {
                model->rendered_progress = progress;
                update = true;
            }
        },
        update);
}

View* updater_main_get_view(UpdaterMainView* main_view) {
    furi_assert(main_view);
    return main_view->view;
}

bool updater_main_input(InputEvent* event, void* context) {
    furi_assert(event);
    furi_assert(context);

    UpdaterMainView* main_view = context;
    if(!main_view->view_dispatcher) {
        return true;
    }

    if((event->type == InputTypeShort) && (event->key == InputKeyOk)) {
        view_dispatcher_send_custom_event(
            main_view->view_dispatcher, UpdaterCustomEventRetryUpdate);
    } else if((event->type == InputTypeLong) && (event->key == InputKeyBack)) {
        view_dispatcher_send_custom_event(
            main_view->view_dispatcher, UpdaterCustomEventCancelUpdate);
    }

    return true;
}

// Photon's update screen. Everything here is drawn inside the 128x64 screen, and the only
// pictures are the 32x40 Photon page and the 62x15 Photon logo (sizes checked at build time)
static void updater_main_draw_status_wrapped(Canvas* canvas, const char* status) {
    // Up to two lines, centred in the area right of the picture (x 38..126)
    const int32_t center_x = 82;
    const size_t max_width = 88;
    canvas_set_font(canvas, FontSecondary);
    if(canvas_string_width(canvas, status) <= max_width) {
        canvas_draw_str_aligned(canvas, center_x, 19, AlignCenter, AlignTop, status);
        return;
    }
    FuriString* first = furi_string_alloc();
    size_t split = 0;
    for(size_t i = 0; status[i]; i++) {
        if(status[i] != ' ') continue;
        furi_string_set_strn(first, status, i);
        if(canvas_string_width(canvas, furi_string_get_cstr(first)) <= max_width) split = i;
    }
    if(split) {
        furi_string_set_strn(first, status, split);
        canvas_draw_str_aligned(
            canvas, center_x, 19, AlignCenter, AlignTop, furi_string_get_cstr(first));
        canvas_draw_str_aligned(canvas, center_x, 29, AlignCenter, AlignTop, &status[split + 1]);
    } else {
        canvas_draw_str_aligned(canvas, center_x, 19, AlignCenter, AlignTop, status);
    }
    furi_string_free(first);
}

static void updater_main_draw_callback(Canvas* canvas, void* _model) {
    UpdaterProgressModel* model = _model;

    canvas_draw_icon(canvas, 2, 5, &I_Updating_32x40);

    if(model->failed) {
        canvas_set_font(canvas, FontPrimary);
        canvas_draw_str_aligned(canvas, 38, 3, AlignLeft, AlignTop, "Update failed");
        canvas_draw_line(canvas, 38, 14, 125, 14);
        updater_main_draw_status_wrapped(canvas, furi_string_get_cstr(model->status));

        canvas_draw_line(canvas, 0, 50, 127, 50);
        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str_aligned(
            canvas, 64, 53, AlignCenter, AlignTop, "OK: try again   Hold Back: stop");
    } else {
        canvas_draw_icon(canvas, 50, 3, &I_Updating_Logo_62x15);
        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str_aligned(canvas, 81, 21, AlignCenter, AlignTop, "Installing Photon");

        char percent[8];
        snprintf(percent, sizeof(percent), "%u%%", MIN(model->progress, 100));
        elements_progress_bar_with_text(
            canvas, 38, 31, 88, (float)MIN(model->progress, 100) / 100, percent);

        canvas_set_color(canvas, ColorBlack);
        canvas_draw_line(canvas, 0, 48, 127, 48);
        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str_aligned(
            canvas, 64, 52, AlignCenter, AlignTop, furi_string_get_cstr(model->status));
    }
}

UpdaterMainView* updater_main_alloc(void) {
    UpdaterMainView* main_view = malloc(sizeof(UpdaterMainView));

    main_view->view = view_alloc();
    view_allocate_model(main_view->view, ViewModelTypeLocking, sizeof(UpdaterProgressModel));

    with_view_model(
        main_view->view,
        UpdaterProgressModel * model,
        { model->status = furi_string_alloc_set("Waiting for SD card"); },
        true);

    view_set_context(main_view->view, main_view);
    view_set_input_callback(main_view->view, updater_main_input);
    view_set_draw_callback(main_view->view, updater_main_draw_callback);

    return main_view;
}

void updater_main_free(UpdaterMainView* main_view) {
    furi_assert(main_view);
    with_view_model(
        main_view->view, UpdaterProgressModel * model, { furi_string_free(model->status); }, false);
    view_free(main_view->view);
    free(main_view);
}

void updater_main_set_storage_pubsub(UpdaterMainView* main_view, FuriPubSubSubscription* sub) {
    main_view->subscription = sub;
}

FuriPubSubSubscription* updater_main_get_storage_pubsub(UpdaterMainView* main_view) {
    return main_view->subscription;
}

void updater_main_set_view_dispatcher(UpdaterMainView* main_view, ViewDispatcher* view_dispatcher) {
    main_view->view_dispatcher = view_dispatcher;
}
