/*
 * Anim Hub - choose which desktop animations play, how often, and preview them.
 *
 * First page: what you want to do (turn on / off, how often, preview).
 * Then the folders: Photon, Tuni, Momentum, Squanch, Flipper, WatchDogs (and any other
 * asset pack). Then the animations in that folder.
 *
 * The Flipper picks its desktop animation at random from a list file (manifest.txt),
 * weighted by each animation's "Weight". Off (weight 0) means it never plays; a higher
 * weight means it plays more often. The built-in list is /ext/dolphin/manifest.txt; each
 * asset pack has its own in /ext/asset_packs/<pack>/Anims (used when that pack is chosen
 * in the Momentum/Photon settings).
 *
 * Your choices are also kept in /ext/apps_data/anim_hub, because a firmware update puts
 * the built-in list back to its defaults. Opening the app again puts your choices back.
 *
 * Part of Photon firmware by PhotoTyler.
 */

#include <furi.h>
#include <gui/gui.h>
#include <gui/view.h>
#include <gui/view_dispatcher.h>
#include <gui/modules/submenu.h>
#include <gui/modules/variable_item_list.h>
#include <gui/modules/widget.h>
#include <gui/modules/popup.h>
#include <storage/storage.h>
#include <flipper_format/flipper_format.h>
#include <toolbox/stream/file_stream.h>

#define TAG "AnimHub"

#define DOLPHIN_DIR       EXT_PATH("dolphin")
#define ASSET_PACKS_DIR   EXT_PATH("asset_packs")
#define DATA_DIR          EXT_PATH("apps_data/anim_hub")
#define MANIFEST_NAME     "manifest.txt"
#define MANIFEST_FILETYPE "Flipper Animation Manifest"

// The list view numbers its rows with a uint8_t, so stay well below 255
#define MAX_ANIMS      200
#define MAX_SOURCES    12
#define MAX_FOLDERS    16
#define WEIGHT_MAX     20
#define WEIGHT_DEFAULT 3
#define NAME_LEN_MAX   64
#define MAX_FRAMES     256
#define FRAME_FILE_MAX 1100 // a 128x64 frame is 1024 bytes, plus a small header

typedef enum {
    ViewMain,
    ViewFolders,
    ViewList,
    ViewNames,
    ViewPreview,
    ViewInfo,
    ViewPopup,
} AnimHubView;

typedef enum {
    EventPopupDone = 100,
    EventPreviewTick,
} AnimHubEvent;

typedef enum {
    ModeOnOff,
    ModeWeight,
    ModePreview,
} AnimHubMode;

typedef enum {
    MainOnOff,
    MainWeight,
    MainPreview,
    MainAllOn,
    MainReset,
    MainHelp,
} MainItem;

// Groups inside the built-in list. Asset packs are a folder each (CatPack).
typedef enum {
    CatPhoton,
    CatTuni,
    CatSquanch,
    CatFlipper,
    CatPack,
} Category;

typedef struct {
    char* name;
    uint32_t min_butthurt;
    uint32_t max_butthurt;
    uint32_t min_level;
    uint32_t max_level;
    uint32_t weight;
    uint32_t on_weight; // the weight it gets back when turned on again
    uint8_t category;
} AnimEntry;

typedef struct {
    FuriString* dir; // folder holding manifest.txt
    FuriString* key; // used in the names of this app's own files
} AnimSource;

typedef struct {
    const char* label; // points at a constant, or at pack_name
    char pack_name[24];
    uint8_t source;
    uint8_t category;
} AnimFolder;

typedef struct {
    uint8_t* frame; // the frame as stored on the SD card (may be compressed)
    uint8_t width;
    uint8_t height;
    bool ready;
    bool failed;
} PreviewModel;

typedef struct {
    Gui* gui;
    Storage* storage;
    ViewDispatcher* view_dispatcher;
    Submenu* main_menu;
    Submenu* folders_menu;
    VariableItemList* list;
    Submenu* names_menu;
    View* preview;
    Widget* info;
    Popup* popup;

    AnimSource sources[MAX_SOURCES];
    size_t source_count;
    AnimFolder folders[MAX_FOLDERS];
    size_t folder_count;

    AnimHubMode mode;
    size_t folder_index;

    // The list loaded right now (one source at a time)
    int32_t loaded_source; // -1 when none
    AnimEntry* anims; // MAX_ANIMS of them
    size_t anim_count;
    bool dirty;
    uint8_t row_to_anim[MAX_ANIMS]; // list row -> index in anims
    size_t row_count;

    // Preview
    uint32_t* frames_order;
    size_t passive_frames;
    size_t active_frames;
    size_t active_cycles;
    size_t frame_pos; // position in frames_order
    bool playing_active;
    bool back_played; // Back was pressed once: the rest of the animation is playing
    size_t cycles_left;
    FuriString* preview_dir;
    FuriTimer* preview_timer;

    AnimHubView current_view;
    AnimHubView popup_return_view;
    AnimHubView preview_return_view;
    bool quit_after_popup;
    FuriString* text;
    FuriString* path;
} AnimHub;

/* ---------- small helpers ---------- */

static void anim_hub_switch_to(AnimHub* app, AnimHubView view) {
    app->current_view = view;
    view_dispatcher_switch_to_view(app->view_dispatcher, view);
}

static void anim_hub_popup_done_callback(void* context) {
    AnimHub* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, EventPopupDone);
}

static void anim_hub_show_popup(
    AnimHub* app,
    const char* header,
    const char* text,
    AnimHubView return_view,
    uint32_t timeout_ms) {
    popup_reset(app->popup);
    popup_set_header(app->popup, header, 64, 6, AlignCenter, AlignTop);
    popup_set_text(app->popup, text, 64, 38, AlignCenter, AlignCenter);
    popup_set_context(app->popup, app);
    popup_set_callback(app->popup, anim_hub_popup_done_callback);
    popup_set_timeout(app->popup, timeout_ms);
    popup_enable_timeout(app->popup);
    app->popup_return_view = return_view;
    anim_hub_switch_to(app, ViewPopup);
}

static bool anim_hub_starts_with(const char* s, const char* prefix) {
    return strncmp(s, prefix, strlen(prefix)) == 0;
}

static uint8_t anim_hub_category_of(const char* name) {
    if(anim_hub_starts_with(name, "tuni/")) return CatTuni;
    if(strstr(name, "Photon_") || strcmp(name, "walter") == 0 || strcmp(name, "deadw") == 0) {
        return CatPhoton;
    }
    if(strstr(name, "Kuronons_")) return CatSquanch;
    return CatFlipper;
}

// "L1_Photon_Prism_128x64" -> "Prism", "tuni/Tuni_Secret_128x64" -> "Tuni Secret"
static void anim_hub_pretty_name(const char* name, FuriString* out) {
    const char* slash = strrchr(name, '/');
    furi_string_set(out, slash ? slash + 1 : name);
    if(furi_string_size(out) > 3 && furi_string_get_char(out, 0) == 'L' &&
       furi_string_get_char(out, 1) >= '0' && furi_string_get_char(out, 1) <= '9' &&
       furi_string_get_char(out, 2) == '_') {
        furi_string_right(out, 3);
    }
    if(furi_string_start_with_str(out, "Photon_")) furi_string_right(out, 7);
    if(furi_string_start_with_str(out, "Kuronons_CFW_")) furi_string_right(out, 13);
    if(furi_string_start_with_str(out, "Kuronons_")) furi_string_right(out, 9);
    // Drop a trailing size such as "_128x64"
    size_t underscore = furi_string_search_rchar(out, '_');
    if(underscore != FURI_STRING_FAILURE && underscore > 0) {
        const char* tail = furi_string_get_cstr(out) + underscore + 1;
        bool is_size = *tail != '\0';
        bool seen_x = false;
        for(const char* c = tail; *c; c++) {
            if(*c == 'x' && !seen_x && c != tail) {
                seen_x = true;
            } else if(*c < '0' || *c > '9') {
                is_size = false;
                break;
            }
        }
        if(is_size && seen_x) furi_string_left(out, underscore);
    }
    furi_string_replace_all(out, "_", " ");
    // "walter" -> "Walter"
    char first = furi_string_get_char(out, 0);
    if(first >= 'a' && first <= 'z') furi_string_set_char(out, 0, first - 'a' + 'A');
}

static uint32_t anim_hub_total_weight(AnimHub* app) {
    uint32_t total = 0;
    for(size_t i = 0; i < app->anim_count; i++) total += app->anims[i].weight;
    return total;
}

static void anim_hub_weight_text(AnimHub* app, uint32_t weight, uint32_t total) {
    if(weight == 0) {
        furi_string_set(app->text, "Off");
    } else {
        furi_string_printf(
            app->text, "%lu  %lu%%", weight, total ? (weight * 100 + total / 2) / total : 0);
    }
}

/* ---------- reading and writing files ---------- */

static const char* anim_hub_manifest_path(AnimHub* app, size_t source) {
    furi_string_printf(
        app->path, "%s/" MANIFEST_NAME, furi_string_get_cstr(app->sources[source].dir));
    return furi_string_get_cstr(app->path);
}

static void anim_hub_data_path(AnimHub* app, size_t source, const char* kind, FuriString* out) {
    furi_string_printf(
        out, DATA_DIR "/%s_%s.txt", kind, furi_string_get_cstr(app->sources[source].key));
}

static void anim_hub_free_entries(AnimEntry* entries, size_t* count) {
    for(size_t i = 0; i < *count; i++) {
        free(entries[i].name);
        entries[i].name = NULL;
    }
    *count = 0;
}

// Reads a manifest file into entries. Returns false if the file is missing or not a manifest.
static bool anim_hub_read_manifest(
    Storage* storage,
    const char* path,
    AnimEntry* entries,
    size_t* count,
    size_t max,
    bool is_pack) {
    FlipperFormat* ff = flipper_format_file_alloc(storage);
    FuriString* str = furi_string_alloc();
    uint32_t version = 0;
    bool ok = false;
    *count = 0;

    do {
        if(!flipper_format_file_open_existing(ff, path)) break;
        if(!flipper_format_read_header(ff, str, &version)) break;
        if(furi_string_cmp_str(str, MANIFEST_FILETYPE) != 0) break;
        ok = true;

        while(*count < max) {
            AnimEntry entry = {0};
            if(!flipper_format_read_string(ff, "Name", str)) break;
            if(!flipper_format_read_uint32(ff, "Min butthurt", &entry.min_butthurt, 1)) break;
            if(!flipper_format_read_uint32(ff, "Max butthurt", &entry.max_butthurt, 1)) break;
            if(!flipper_format_read_uint32(ff, "Min level", &entry.min_level, 1)) break;
            if(!flipper_format_read_uint32(ff, "Max level", &entry.max_level, 1)) break;
            if(!flipper_format_read_uint32(ff, "Weight", &entry.weight, 1)) break;
            entry.name = strdup(furi_string_get_cstr(str));
            entry.on_weight = entry.weight ? entry.weight : WEIGHT_DEFAULT;
            if(entry.weight > WEIGHT_MAX) entry.weight = WEIGHT_MAX;
            entry.category = is_pack ? CatPack : anim_hub_category_of(entry.name);
            entries[(*count)++] = entry;
        }
    } while(false);

    furi_string_free(str);
    flipper_format_free(ff);
    return ok;
}

static bool anim_hub_write_text_file(Storage* storage, const char* path, FuriString* content) {
    File* file = storage_file_alloc(storage);
    bool ok = false;
    if(storage_file_open(file, path, FSAM_WRITE, FSOM_CREATE_ALWAYS)) {
        size_t size = furi_string_size(content);
        ok = storage_file_write(file, furi_string_get_cstr(content), size) == size;
        storage_file_close(file);
    }
    storage_file_free(file);
    return ok;
}

// Writes the manifest safely: to a new file first, then swaps it in
static bool anim_hub_write_manifest(AnimHub* app) {
    if(app->loaded_source < 0) return false;
    FuriString* path = furi_string_alloc_set_str(anim_hub_manifest_path(app, app->loaded_source));
    FuriString* new_path = furi_string_alloc_printf("%s.new", furi_string_get_cstr(path));
    FuriString* content = furi_string_alloc_set_str("Filetype: " MANIFEST_FILETYPE "\nVersion: 1\n");

    for(size_t i = 0; i < app->anim_count; i++) {
        const AnimEntry* e = &app->anims[i];
        furi_string_cat_printf(content, "\nName: %s\n", e->name);
        furi_string_cat_printf(content, "Min butthurt: %lu\n", e->min_butthurt);
        furi_string_cat_printf(content, "Max butthurt: %lu\n", e->max_butthurt);
        furi_string_cat_printf(content, "Min level: %lu\n", e->min_level);
        furi_string_cat_printf(content, "Max level: %lu\n", e->max_level);
        furi_string_cat_printf(content, "Weight: %lu\n", e->weight);
    }

    bool ok = anim_hub_write_text_file(app->storage, furi_string_get_cstr(new_path), content);
    if(ok) {
        storage_common_remove(app->storage, furi_string_get_cstr(path));
        ok = storage_common_rename(
                 app->storage, furi_string_get_cstr(new_path), furi_string_get_cstr(path)) ==
             FSE_OK;
    }
    if(!ok) FURI_LOG_E(TAG, "Could not write %s", furi_string_get_cstr(path));

    furi_string_free(content);
    furi_string_free(new_path);
    furi_string_free(path);
    return ok;
}

// The user's own choices, one "weight name" per line
static void anim_hub_write_choices(AnimHub* app) {
    FuriString* path = furi_string_alloc();
    FuriString* content = furi_string_alloc();
    anim_hub_data_path(app, app->loaded_source, "choices", path);
    for(size_t i = 0; i < app->anim_count; i++) {
        furi_string_cat_printf(content, "%lu %s\n", app->anims[i].weight, app->anims[i].name);
    }
    anim_hub_write_text_file(app->storage, furi_string_get_cstr(path), content);
    furi_string_free(content);
    furi_string_free(path);
}

// Puts saved choices back onto the loaded list. Returns how many animations changed.
static size_t anim_hub_apply_choices(AnimHub* app) {
    FuriString* path = furi_string_alloc();
    FuriString* line = furi_string_alloc();
    Stream* stream = file_stream_alloc(app->storage);
    size_t changed = 0;
    anim_hub_data_path(app, app->loaded_source, "choices", path);

    if(file_stream_open(stream, furi_string_get_cstr(path), FSAM_READ, FSOM_OPEN_EXISTING)) {
        while(stream_read_line(stream, line)) {
            furi_string_trim(line);
            size_t space = furi_string_search_char(line, ' ');
            if(space == FURI_STRING_FAILURE) continue;
            uint32_t weight = strtoul(furi_string_get_cstr(line), NULL, 10);
            if(weight > WEIGHT_MAX) weight = WEIGHT_MAX;
            const char* name = furi_string_get_cstr(line) + space + 1;
            for(size_t i = 0; i < app->anim_count; i++) {
                AnimEntry* e = &app->anims[i];
                if(strcmp(e->name, name) == 0) {
                    if(e->weight != weight) {
                        e->weight = weight;
                        if(weight) e->on_weight = weight;
                        changed++;
                    }
                    break;
                }
            }
        }
    }
    file_stream_close(stream);
    stream_free(stream);

    furi_string_free(line);
    furi_string_free(path);
    return changed;
}

// Keeps a copy of the list as it came, so "Reset all" can go back to it
static void anim_hub_backup_defaults(AnimHub* app) {
    FuriString* backup = furi_string_alloc();
    anim_hub_data_path(app, app->loaded_source, "defaults", backup);
    if(!storage_file_exists(app->storage, furi_string_get_cstr(backup))) {
        storage_common_copy(
            app->storage,
            anim_hub_manifest_path(app, app->loaded_source),
            furi_string_get_cstr(backup));
    }
    furi_string_free(backup);
}

/* ---------- loading and saving one list ---------- */

// Saves the loaded list if it changed. Returns false if it could not be saved.
static bool anim_hub_save(AnimHub* app) {
    if(!app->dirty || app->loaded_source < 0) return true;
    if(anim_hub_total_weight(app) == 0) return false;
    storage_simply_mkdir(app->storage, DATA_DIR);
    anim_hub_backup_defaults(app);
    bool ok = anim_hub_write_manifest(app);
    if(ok) {
        anim_hub_write_choices(app);
        app->dirty = false;
    }
    return ok;
}

// Loads a source's list (if it is not loaded already). Returns false if it can't be read.
static bool anim_hub_load_source(AnimHub* app, size_t source) {
    if(app->loaded_source == (int32_t)source) return true;
    anim_hub_save(app);
    anim_hub_free_entries(app->anims, &app->anim_count);
    app->loaded_source = -1;
    app->dirty = false;

    // Recover from a save that was cut off between writing and swapping the file
    FuriString* new_path =
        furi_string_alloc_printf("%s.new", anim_hub_manifest_path(app, source));
    if(!storage_file_exists(app->storage, furi_string_get_cstr(app->path)) &&
       storage_file_exists(app->storage, furi_string_get_cstr(new_path))) {
        storage_common_rename(
            app->storage, furi_string_get_cstr(new_path), furi_string_get_cstr(app->path));
    }
    furi_string_free(new_path);

    bool ok = anim_hub_read_manifest(
        app->storage,
        anim_hub_manifest_path(app, source),
        app->anims,
        &app->anim_count,
        MAX_ANIMS,
        source != 0 || furi_string_cmp_str(app->sources[0].key, "dolphin") != 0);
    if(!ok || app->anim_count == 0) {
        anim_hub_free_entries(app->anims, &app->anim_count);
        return false;
    }
    app->loaded_source = source;

    // A firmware update puts the built-in list back to default: put the user's choices back
    if(anim_hub_apply_choices(app) && anim_hub_total_weight(app) > 0) {
        anim_hub_write_manifest(app);
    }
    return true;
}

/* ---------- the list of animations in a folder ---------- */

static void anim_hub_update_row_text(AnimHub* app, size_t row, uint32_t total) {
    // Look the row up every time: the list keeps its rows in an array that moves in memory
    // as it grows, so a saved pointer to a row goes stale (that was the crash in big folders)
    VariableItem* item = variable_item_list_get(app->list, row);
    if(!item) return;
    const AnimEntry* e = &app->anims[app->row_to_anim[row]];
    if(app->mode == ModeOnOff) {
        variable_item_set_current_value_text(item, e->weight ? "On" : "Off");
    } else {
        anim_hub_weight_text(app, e->weight, total);
        variable_item_set_current_value_text(item, furi_string_get_cstr(app->text));
    }
}

static void anim_hub_update_all_rows(AnimHub* app) {
    uint32_t total = anim_hub_total_weight(app);
    for(size_t row = 0; row < app->row_count; row++) anim_hub_update_row_text(app, row, total);
}

static void anim_hub_value_changed(VariableItem* item) {
    AnimHub* app = variable_item_get_context(item);
    uint8_t row = variable_item_list_get_selected_item_index(app->list);
    if(row >= app->row_count) return;
    AnimEntry* e = &app->anims[app->row_to_anim[row]];
    uint8_t value = variable_item_get_current_value_index(item);
    if(app->mode == ModeOnOff) {
        e->weight = value ? e->on_weight : 0;
    } else {
        e->weight = value;
        if(value) e->on_weight = value;
    }
    app->dirty = true;
    anim_hub_update_all_rows(app);
}

static void anim_hub_open_preview(AnimHub* app, size_t anim, AnimHubView return_view);

static void anim_hub_list_enter(void* context, uint32_t row) {
    AnimHub* app = context;
    if(row >= app->row_count) return;
    anim_hub_open_preview(app, app->row_to_anim[row], ViewList);
}

static void anim_hub_names_callback(void* context, uint32_t row) {
    AnimHub* app = context;
    if(row >= app->row_count) return;
    anim_hub_open_preview(app, app->row_to_anim[row], ViewNames);
}

static void anim_hub_open_folder(AnimHub* app, size_t folder_index) {
    const AnimFolder* folder = &app->folders[folder_index];
    app->folder_index = folder_index;
    if(!anim_hub_load_source(app, folder->source)) {
        anim_hub_show_popup(app, "Can't open", "Couldn't read this\nanimation list.", ViewFolders, 2000);
        return;
    }

    app->row_count = 0;
    for(size_t i = 0; i < app->anim_count && app->row_count < MAX_ANIMS; i++) {
        if(folder->category == CatPack || app->anims[i].category == folder->category) {
            app->row_to_anim[app->row_count++] = i;
        }
    }
    if(app->row_count == 0) {
        anim_hub_show_popup(app, "Empty", "No animations\nin this folder.", ViewFolders, 1500);
        return;
    }

    FuriString* label = furi_string_alloc();
    if(app->mode == ModePreview) {
        submenu_reset(app->names_menu);
        submenu_set_header(app->names_menu, folder->label);
        for(size_t row = 0; row < app->row_count; row++) {
            anim_hub_pretty_name(app->anims[app->row_to_anim[row]].name, label);
            submenu_add_item(
                app->names_menu, furi_string_get_cstr(label), row, anim_hub_names_callback, app);
        }
        anim_hub_switch_to(app, ViewNames);
    } else {
        variable_item_list_reset(app->list);
        for(size_t row = 0; row < app->row_count; row++) {
            AnimEntry* e = &app->anims[app->row_to_anim[row]];
            anim_hub_pretty_name(e->name, label);
            VariableItem* item = variable_item_list_add(
                app->list,
                furi_string_get_cstr(label),
                app->mode == ModeOnOff ? 2 : WEIGHT_MAX + 1,
                anim_hub_value_changed,
                app);
            variable_item_set_current_value_index(
                item, app->mode == ModeOnOff ? (e->weight ? 1 : 0) : e->weight);
        }
        variable_item_list_set_enter_callback(app->list, anim_hub_list_enter, app);
        variable_item_list_set_selected_item(app->list, 0);
        anim_hub_update_all_rows(app);
        anim_hub_switch_to(app, ViewList);
    }
    furi_string_free(label);
}

// Back from the list: save, then back to the folders
static void anim_hub_leave_list(AnimHub* app) {
    if(!app->dirty) {
        anim_hub_switch_to(app, ViewFolders);
        return;
    }
    if(anim_hub_total_weight(app) == 0) {
        anim_hub_show_popup(app, "Keep one on", "At least one\nmust stay on.", ViewList, 1500);
        return;
    }
    if(anim_hub_save(app)) {
        anim_hub_show_popup(app, "Saved!", "Shows from the next\nanimation.", ViewFolders, 900);
    } else {
        anim_hub_show_popup(app, "Not saved", "Couldn't write to\nthe SD card.", ViewFolders, 2000);
    }
}

/* ---------- preview ---------- */

static void anim_hub_preview_draw(Canvas* canvas, void* model_ptr) {
    PreviewModel* model = model_ptr;
    canvas_clear(canvas);
    if(model->failed) {
        canvas_set_font(canvas, FontPrimary);
        canvas_draw_str_aligned(canvas, 64, 24, AlignCenter, AlignCenter, "Can't play this");
        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str_aligned(canvas, 64, 38, AlignCenter, AlignCenter, "A frame is missing");
        return;
    }
    if(!model->ready) return;
    // Same place as on the desktop: at the bottom of the screen
    canvas_draw_bitmap(
        canvas, 0, 64 - model->height, model->width, model->height, model->frame);
}

// Reads one frame file into the preview. Runs on the app's own thread.
static void anim_hub_preview_load_frame(AnimHub* app) {
    if(!app->frames_order) return;
    uint32_t number = app->frames_order[app->frame_pos];
    furi_string_printf(
        app->path, "%s/frame_%lu.bm", furi_string_get_cstr(app->preview_dir), number);

    File* file = storage_file_alloc(app->storage);
    bool ok = storage_file_open(file, furi_string_get_cstr(app->path), FSAM_READ, FSOM_OPEN_EXISTING);
    with_view_model(
        app->preview,
        PreviewModel * model,
        {
            if(ok) {
                size_t size = storage_file_size(file);
                ok = size > 1 && size <= FRAME_FILE_MAX &&
                     storage_file_read(file, model->frame, size) == size;
            }
            if(ok) {
                model->ready = true;
            } else {
                model->failed = true;
            }
        },
        true);
    storage_file_close(file);
    storage_file_free(file);
    if(!ok) {
        free(app->frames_order);
        app->frames_order = NULL;
    }
}

static void anim_hub_preview_next(AnimHub* app) {
    if(!app->frames_order) return;
    if(app->playing_active) {
        size_t end = app->passive_frames + app->active_frames;
        if(++app->frame_pos >= end) {
            if(app->cycles_left > 1) {
                app->cycles_left--;
                app->frame_pos = app->passive_frames;
            } else {
                app->playing_active = false;
                app->frame_pos = 0;
            }
        }
    } else {
        if(++app->frame_pos >= app->passive_frames) app->frame_pos = 0;
    }
    anim_hub_preview_load_frame(app);
}

// Runs on the timer thread: just asks the app's own thread to show the next frame
static void anim_hub_preview_timer(void* context) {
    AnimHub* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, EventPreviewTick);
}

// Plays the part that normally plays when you press a button on the desktop
static bool anim_hub_preview_play_rest(AnimHub* app) {
    if(!app->frames_order || !app->active_frames || app->playing_active) return false;
    app->playing_active = true;
    app->cycles_left = MAX(app->active_cycles, (size_t)1);
    app->frame_pos = app->passive_frames;
    anim_hub_preview_load_frame(app);
    return true;
}

static bool anim_hub_preview_input(InputEvent* event, void* context) {
    AnimHub* app = context;
    if(event->key == InputKeyOk && event->type == InputTypeShort) {
        anim_hub_preview_play_rest(app);
        return true;
    }
    return false;
}

static void anim_hub_open_preview(AnimHub* app, size_t anim, AnimHubView return_view) {
    free(app->frames_order);
    app->frames_order = NULL;
    app->preview_return_view = return_view;
    furi_string_printf(
        app->preview_dir,
        "%s/%s",
        furi_string_get_cstr(app->sources[app->loaded_source].dir),
        app->anims[anim].name);

    FlipperFormat* ff = flipper_format_file_alloc(app->storage);
    uint32_t width = 0, height = 0, passive = 0, active = 0, cycles = 0, rate = 0, count = 0;
    bool ok = false;
    do {
        furi_string_printf(app->path, "%s/meta.txt", furi_string_get_cstr(app->preview_dir));
        if(!flipper_format_file_open_existing(ff, furi_string_get_cstr(app->path))) break;
        if(!flipper_format_read_header(ff, app->text, &count)) break;
        if(!flipper_format_read_uint32(ff, "Width", &width, 1)) break;
        if(!flipper_format_read_uint32(ff, "Height", &height, 1)) break;
        if(!flipper_format_read_uint32(ff, "Passive frames", &passive, 1)) break;
        if(!flipper_format_read_uint32(ff, "Active frames", &active, 1)) break;
        if(!flipper_format_get_value_count(ff, "Frames order", &count)) break;
        if(count == 0 || count > MAX_FRAMES || count < passive + active || passive == 0) break;
        if(width == 0 || width > 128 || height == 0 || height > 64) break;
        app->frames_order = malloc(sizeof(uint32_t) * count);
        if(!flipper_format_read_uint32(ff, "Frames order", app->frames_order, count)) break;
        if(!flipper_format_read_uint32(ff, "Active cycles", &cycles, 1)) break;
        if(!flipper_format_read_uint32(ff, "Frame rate", &rate, 1)) break;
        ok = true;
    } while(false);
    flipper_format_free(ff);

    if(!ok) {
        free(app->frames_order);
        app->frames_order = NULL;
        anim_hub_show_popup(app, "Can't preview", "This animation's\nfiles are missing.", return_view, 1800);
        return;
    }

    app->passive_frames = passive;
    app->active_frames = active;
    app->active_cycles = cycles;
    app->frame_pos = 0;
    app->playing_active = false;
    app->back_played = false;
    with_view_model(
        app->preview,
        PreviewModel * model,
        {
            model->width = width;
            model->height = height;
            model->ready = false;
            model->failed = false;
        },
        false);

    if(rate == 0 || rate > 30) rate = 5;
    furi_timer_start(app->preview_timer, furi_ms_to_ticks(1000 / rate));
    anim_hub_preview_load_frame(app);
    anim_hub_switch_to(app, ViewPreview);
}

/* ---------- folders ---------- */

static void anim_hub_add_source(AnimHub* app, const char* dir, const char* key) {
    if(app->source_count >= MAX_SOURCES) return;
    AnimSource* s = &app->sources[app->source_count++];
    s->dir = furi_string_alloc_set_str(dir);
    s->key = furi_string_alloc_set_str(key);
}

static void anim_hub_add_folder(AnimHub* app, const char* label, uint8_t source, uint8_t category) {
    if(app->folder_count >= MAX_FOLDERS) return;
    AnimFolder* f = &app->folders[app->folder_count++];
    f->label = label;
    f->source = source;
    f->category = category;
}

static void anim_hub_add_pack_folder(AnimHub* app, size_t source, const char* pack) {
    if(app->folder_count >= MAX_FOLDERS) return;
    AnimFolder* f = &app->folders[app->folder_count];
    strlcpy(f->pack_name, pack, sizeof(f->pack_name));
    anim_hub_add_folder(app, f->pack_name, source, CatPack);
}

// Finds the built-in list and every asset pack with animations, and makes the folders:
// Photon, Tuni, Momentum, Squanch, Flipper, WatchDogs, then any other packs
static void anim_hub_find_folders(AnimHub* app) {
    bool have_builtin = storage_file_exists(app->storage, DOLPHIN_DIR "/" MANIFEST_NAME) ||
                        storage_file_exists(app->storage, DOLPHIN_DIR "/" MANIFEST_NAME ".new");
    if(have_builtin) anim_hub_add_source(app, DOLPHIN_DIR, "dolphin");

    File* dir = storage_file_alloc(app->storage);
    char name[NAME_LEN_MAX];
    if(storage_dir_open(dir, ASSET_PACKS_DIR)) {
        FileInfo info;
        while(app->source_count < MAX_SOURCES &&
              storage_dir_read(dir, &info, name, sizeof(name))) {
            if(!file_info_is_dir(&info) || name[0] == '.') continue;
            furi_string_printf(app->path, ASSET_PACKS_DIR "/%s/Anims/" MANIFEST_NAME, name);
            if(!storage_file_exists(app->storage, furi_string_get_cstr(app->path))) continue;
            furi_string_printf(app->text, ASSET_PACKS_DIR "/%s/Anims", name);
            FuriString* key = furi_string_alloc_printf("pack_%s", name);
            anim_hub_add_source(app, furi_string_get_cstr(app->text), furi_string_get_cstr(key));
            furi_string_free(key);
        }
    }
    storage_dir_close(dir);
    storage_file_free(dir);

    // Which pack is "Momentum"?
    size_t first_pack = have_builtin ? 1 : 0;
    int32_t momentum = -1;
    for(size_t s = first_pack; s < app->source_count; s++) {
        if(strcasecmp(furi_string_get_cstr(app->sources[s].key), "pack_Momentum") == 0) {
            momentum = s;
        }
    }

    // Built-in groups only show if they have something in them
    bool has_cat[CatPack] = {false};
    if(have_builtin) {
        // Light read: just the names, to know which groups exist
        FlipperFormat* ff = flipper_format_file_alloc(app->storage);
        if(flipper_format_file_open_existing(ff, DOLPHIN_DIR "/" MANIFEST_NAME)) {
            while(flipper_format_read_string(ff, "Name", app->text)) {
                has_cat[anim_hub_category_of(furi_string_get_cstr(app->text))] = true;
            }
        }
        flipper_format_free(ff);
    }

    if(have_builtin && has_cat[CatPhoton]) anim_hub_add_folder(app, "Photon", 0, CatPhoton);
    if(have_builtin && has_cat[CatTuni]) anim_hub_add_folder(app, "Tuni", 0, CatTuni);
    if(momentum >= 0) anim_hub_add_folder(app, "Momentum", momentum, CatPack);
    if(have_builtin && has_cat[CatSquanch]) anim_hub_add_folder(app, "Squanch", 0, CatSquanch);
    if(have_builtin && has_cat[CatFlipper]) anim_hub_add_folder(app, "Flipper", 0, CatFlipper);
    for(size_t s = first_pack; s < app->source_count; s++) {
        if((int32_t)s == momentum) continue;
        anim_hub_add_pack_folder(app, s, furi_string_get_cstr(app->sources[s].key) + 5);
    }
}

static void anim_hub_folders_callback(void* context, uint32_t index) {
    AnimHub* app = context;
    if(index < app->folder_count) anim_hub_open_folder(app, index);
}

static void anim_hub_show_folders(AnimHub* app) {
    static const char* const headers[] = {
        [ModeOnOff] = "Turn on / off",
        [ModeWeight] = "How often",
        [ModePreview] = "Preview",
    };
    submenu_reset(app->folders_menu);
    submenu_set_header(app->folders_menu, headers[app->mode]);
    for(size_t i = 0; i < app->folder_count; i++) {
        submenu_add_item(
            app->folders_menu, app->folders[i].label, i, anim_hub_folders_callback, app);
    }
    anim_hub_switch_to(app, ViewFolders);
}

/* ---------- whole-list actions ---------- */

static void anim_hub_turn_all_on(AnimHub* app) {
    size_t changed = 0;
    for(size_t s = 0; s < app->source_count; s++) {
        if(!anim_hub_load_source(app, s)) continue;
        for(size_t i = 0; i < app->anim_count; i++) {
            if(app->anims[i].weight == 0) {
                app->anims[i].weight = app->anims[i].on_weight;
                app->dirty = true;
                changed++;
            }
        }
        anim_hub_save(app);
    }
    anim_hub_show_popup(
        app, "All on", changed ? "Every animation\nis now on." : "They were all\non already.", ViewMain, 1500);
}

static void anim_hub_reset_all(AnimHub* app) {
    size_t reset = 0;
    FuriString* backup = furi_string_alloc();
    FuriString* choices = furi_string_alloc();
    for(size_t s = 0; s < app->source_count; s++) {
        anim_hub_data_path(app, s, "defaults", backup);
        anim_hub_data_path(app, s, "choices", choices);
        if(!storage_file_exists(app->storage, furi_string_get_cstr(backup))) continue;
        if(app->loaded_source == (int32_t)s) {
            anim_hub_free_entries(app->anims, &app->anim_count);
            app->loaded_source = -1;
            app->dirty = false;
        }
        // Put the original list back and forget the saved choices
        const char* manifest = anim_hub_manifest_path(app, s);
        storage_common_remove(app->storage, manifest);
        if(storage_common_copy(app->storage, furi_string_get_cstr(backup), manifest) == FSE_OK) {
            storage_common_remove(app->storage, furi_string_get_cstr(choices));
            reset++;
        }
    }
    furi_string_free(choices);
    furi_string_free(backup);
    anim_hub_show_popup(
        app,
        reset ? "Reset done" : "Nothing to reset",
        reset ? "Back to the original\nsettings." : "You haven't changed\nanything yet.",
        ViewMain,
        1800);
}

static void anim_hub_show_help(AnimHub* app) {
    widget_reset(app->info);
    widget_add_text_scroll_element(
        app->info,
        0,
        0,
        128,
        64,
        "\e#Anim Hub\n"
        "Pick which desktop\n"
        "animations play.\n"
        "\n"
        "\e#Turn on / off\n"
        "Left/Right on one.\n"
        "Off never plays.\n"
        "\n"
        "\e#How often\n"
        "1 to 20. Higher\n"
        "plays more often.\n"
        "The % is its share.\n"
        "\n"
        "\e#Preview\n"
        "Watch it play.\n"
        "Back once plays\n"
        "the rest of it (what\n"
        "you see when you\n"
        "press a button).\n"
        "Back again leaves.\n"
        "OK in the other\n"
        "lists previews too.\n"
        "\n"
        "Back saves.\n"
        "Packs (Momentum,\n"
        "WatchDogs) only play\n"
        "when that pack is\n"
        "picked in settings.\n"
        "\n"
        "After an update,\n"
        "open Anim Hub once\n"
        "to get your choices\n"
        "back.\n"
        "\n"
        "Photon by PhotoTyler");
    anim_hub_switch_to(app, ViewInfo);
}

static void anim_hub_main_callback(void* context, uint32_t index) {
    AnimHub* app = context;
    switch(index) {
    case MainOnOff:
        app->mode = ModeOnOff;
        anim_hub_show_folders(app);
        break;
    case MainWeight:
        app->mode = ModeWeight;
        anim_hub_show_folders(app);
        break;
    case MainPreview:
        app->mode = ModePreview;
        anim_hub_show_folders(app);
        break;
    case MainAllOn:
        anim_hub_turn_all_on(app);
        break;
    case MainReset:
        anim_hub_reset_all(app);
        break;
    case MainHelp:
        anim_hub_show_help(app);
        break;
    default:
        break;
    }
}

/* ---------- navigation ---------- */

static void anim_hub_stop_preview(AnimHub* app) {
    furi_timer_stop(app->preview_timer);
    free(app->frames_order);
    app->frames_order = NULL;
}

static bool anim_hub_custom_event_callback(void* context, uint32_t event) {
    AnimHub* app = context;
    if(event == EventPopupDone) {
        if(app->quit_after_popup) {
            view_dispatcher_stop(app->view_dispatcher);
        } else {
            anim_hub_switch_to(app, app->popup_return_view);
        }
        return true;
    }
    if(event == EventPreviewTick) {
        if(app->current_view == ViewPreview) anim_hub_preview_next(app);
        return true;
    }
    return false;
}

// Back button. Returning false closes the app.
static bool anim_hub_back_callback(void* context) {
    AnimHub* app = context;
    switch(app->current_view) {
    case ViewMain:
        return false;
    case ViewFolders:
    case ViewInfo:
        anim_hub_switch_to(app, ViewMain);
        return true;
    case ViewList:
        anim_hub_leave_list(app);
        return true;
    case ViewNames:
        anim_hub_switch_to(app, ViewFolders);
        return true;
    case ViewPreview:
        // First Back plays the rest of the animation (like on the desktop), second Back leaves
        if(!app->back_played) {
            app->back_played = true;
            if(anim_hub_preview_play_rest(app)) return true;
        }
        anim_hub_stop_preview(app);
        anim_hub_switch_to(app, app->preview_return_view);
        return true;
    case ViewPopup:
        if(app->quit_after_popup) return false;
        anim_hub_switch_to(app, app->popup_return_view);
        return true;
    }
    return false;
}

/* ---------- start and stop ---------- */

static AnimHub* anim_hub_alloc(void) {
    AnimHub* app = malloc(sizeof(AnimHub));
    memset(app, 0, sizeof(AnimHub));
    app->loaded_source = -1;
    app->anims = malloc(sizeof(AnimEntry) * MAX_ANIMS);
    app->text = furi_string_alloc();
    app->path = furi_string_alloc();
    app->preview_dir = furi_string_alloc();
    app->gui = furi_record_open(RECORD_GUI);
    app->storage = furi_record_open(RECORD_STORAGE);

    app->view_dispatcher = view_dispatcher_alloc();
    view_dispatcher_set_event_callback_context(app->view_dispatcher, app);
    view_dispatcher_set_custom_event_callback(app->view_dispatcher, anim_hub_custom_event_callback);
    view_dispatcher_set_navigation_event_callback(app->view_dispatcher, anim_hub_back_callback);
    view_dispatcher_attach_to_gui(app->view_dispatcher, app->gui, ViewDispatcherTypeFullscreen);

    app->main_menu = submenu_alloc();
    submenu_set_header(app->main_menu, "Anim Hub");
    submenu_add_item(app->main_menu, "Turn on / off", MainOnOff, anim_hub_main_callback, app);
    submenu_add_item(app->main_menu, "How often", MainWeight, anim_hub_main_callback, app);
    submenu_add_item(app->main_menu, "Preview", MainPreview, anim_hub_main_callback, app);
    submenu_add_item(app->main_menu, "Turn all on", MainAllOn, anim_hub_main_callback, app);
    submenu_add_item(app->main_menu, "Reset all", MainReset, anim_hub_main_callback, app);
    submenu_add_item(app->main_menu, "Help", MainHelp, anim_hub_main_callback, app);
    view_dispatcher_add_view(app->view_dispatcher, ViewMain, submenu_get_view(app->main_menu));

    app->folders_menu = submenu_alloc();
    view_dispatcher_add_view(
        app->view_dispatcher, ViewFolders, submenu_get_view(app->folders_menu));
    app->list = variable_item_list_alloc();
    view_dispatcher_add_view(app->view_dispatcher, ViewList, variable_item_list_get_view(app->list));
    app->names_menu = submenu_alloc();
    view_dispatcher_add_view(app->view_dispatcher, ViewNames, submenu_get_view(app->names_menu));

    app->preview = view_alloc();
    view_allocate_model(app->preview, ViewModelTypeLocking, sizeof(PreviewModel));
    with_view_model(
        app->preview, PreviewModel * model, { model->frame = malloc(FRAME_FILE_MAX); }, false);
    view_set_context(app->preview, app);
    view_set_draw_callback(app->preview, anim_hub_preview_draw);
    view_set_input_callback(app->preview, anim_hub_preview_input);
    view_dispatcher_add_view(app->view_dispatcher, ViewPreview, app->preview);

    app->preview_timer = furi_timer_alloc(anim_hub_preview_timer, FuriTimerTypePeriodic, app);

    app->info = widget_alloc();
    view_dispatcher_add_view(app->view_dispatcher, ViewInfo, widget_get_view(app->info));
    app->popup = popup_alloc();
    view_dispatcher_add_view(app->view_dispatcher, ViewPopup, popup_get_view(app->popup));
    return app;
}

static void anim_hub_free(AnimHub* app) {
    furi_timer_stop(app->preview_timer);
    furi_timer_free(app->preview_timer);
    view_dispatcher_remove_view(app->view_dispatcher, ViewMain);
    view_dispatcher_remove_view(app->view_dispatcher, ViewFolders);
    view_dispatcher_remove_view(app->view_dispatcher, ViewList);
    view_dispatcher_remove_view(app->view_dispatcher, ViewNames);
    view_dispatcher_remove_view(app->view_dispatcher, ViewPreview);
    view_dispatcher_remove_view(app->view_dispatcher, ViewInfo);
    view_dispatcher_remove_view(app->view_dispatcher, ViewPopup);
    submenu_free(app->main_menu);
    submenu_free(app->folders_menu);
    variable_item_list_free(app->list);
    submenu_free(app->names_menu);
    with_view_model(app->preview, PreviewModel * model, { free(model->frame); }, false);
    view_free(app->preview);
    widget_free(app->info);
    popup_free(app->popup);
    view_dispatcher_free(app->view_dispatcher);

    free(app->frames_order);
    anim_hub_free_entries(app->anims, &app->anim_count);
    free(app->anims);
    for(size_t i = 0; i < app->source_count; i++) {
        furi_string_free(app->sources[i].dir);
        furi_string_free(app->sources[i].key);
    }
    furi_string_free(app->preview_dir);
    furi_string_free(app->path);
    furi_string_free(app->text);
    furi_record_close(RECORD_STORAGE);
    furi_record_close(RECORD_GUI);
    free(app);
}

int32_t anim_hub_app(void* p) {
    UNUSED(p);
    AnimHub* app = anim_hub_alloc();

    anim_hub_find_folders(app);
    if(app->folder_count == 0) {
        anim_hub_show_popup(app, "No animations", "Is the SD card in?", ViewPopup, 2500);
        app->quit_after_popup = true;
    } else {
        // Put choices back after a firmware update, before anything else
        if(app->source_count && anim_hub_load_source(app, 0)) {
            // loaded: anything restored has already been written back
        }
        anim_hub_switch_to(app, ViewMain);
    }

    view_dispatcher_run(app->view_dispatcher);

    // Closing the app: save anything left unsaved
    anim_hub_save(app);

    anim_hub_free(app);
    return 0;
}
