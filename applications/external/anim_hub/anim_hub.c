/*
 * Anim Hub - choose which desktop animations play, and how often.
 *
 * The Flipper picks its desktop animation at random from a list file (manifest.txt),
 * weighted by each animation's "Weight". This app edits that list:
 *   - Off (weight 0) means the animation never plays
 *   - a higher weight means it plays more often
 *
 * Works on the built-in animations (/ext/dolphin) and on any asset pack with its own
 * animations (/ext/asset_packs/<pack>/Anims).
 *
 * Your choices are also kept in /ext/apps_data/anim_hub, because a firmware update puts
 * the built-in list back to its defaults. Opening the app again puts your choices back.
 *
 * Part of Photon firmware by PhotoTyler.
 */

#include <furi.h>
#include <gui/gui.h>
#include <gui/view_dispatcher.h>
#include <gui/modules/submenu.h>
#include <gui/modules/variable_item_list.h>
#include <gui/modules/widget.h>
#include <gui/modules/popup.h>
#include <storage/storage.h>
#include <flipper_format/flipper_format.h>
#include <toolbox/stream/file_stream.h>
#include <dolphin/dolphin.h>

#define TAG "AnimHub"

#define DOLPHIN_DIR       EXT_PATH("dolphin")
#define ASSET_PACKS_DIR   EXT_PATH("asset_packs")
#define DATA_DIR          EXT_PATH("apps_data/anim_hub")
#define MANIFEST_NAME     "manifest.txt"
#define MANIFEST_FILETYPE "Flipper Animation Manifest"

// The list view numbers its rows with a uint8_t, so stay well below 255
#define MAX_ANIMS      200
#define MAX_SETS       24
#define WEIGHT_MAX     20
#define WEIGHT_DEFAULT 3
#define NAME_LEN_MAX   64

typedef enum {
    AnimHubViewSets,
    AnimHubViewMenu,
    AnimHubViewList,
    AnimHubViewInfo,
    AnimHubViewPopup,
} AnimHubView;

typedef enum {
    AnimHubEventPopupDone = 100,
} AnimHubEvent;

typedef enum {
    MenuIndexEdit,
    MenuIndexAllOn,
    MenuIndexReset,
    MenuIndexSwitchSet,
    MenuIndexHelp,
} MenuIndex;

typedef struct {
    char* name;
    uint32_t min_butthurt;
    uint32_t max_butthurt;
    uint32_t min_level;
    uint32_t max_level;
    uint32_t weight;
    uint32_t weight_max; // the list offers 0 (Off) up to this
    VariableItem* item; // its row on the list screen, set when the list is built
} AnimEntry;

typedef struct {
    FuriString* label; // shown on screen
    FuriString* dir; // folder holding manifest.txt
    FuriString* key; // used in the names of this app's own files
} AnimSet;

typedef struct {
    Gui* gui;
    Storage* storage;
    ViewDispatcher* view_dispatcher;
    Submenu* sets_menu;
    Submenu* menu;
    VariableItemList* list;
    Widget* info;
    Popup* popup;

    AnimSet sets[MAX_SETS];
    size_t set_count;
    size_t set_index;

    AnimEntry anims[MAX_ANIMS];
    size_t anim_count;
    bool dirty;
    uint8_t level; // the Flipper's current level, for "can it play now?"

    AnimHubView current_view;
    AnimHubView popup_return_view;
    AnimHubView info_return_view; // help comes from the menu, details from the list
    bool quit_after_popup;
    FuriString* text;
} AnimHub;

/* ---------- small helpers ---------- */

static void anim_hub_switch_to(AnimHub* app, AnimHubView view) {
    app->current_view = view;
    view_dispatcher_switch_to_view(app->view_dispatcher, view);
}

static void anim_hub_popup_done_callback(void* context) {
    AnimHub* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, AnimHubEventPopupDone);
}

static void anim_hub_show_popup(
    AnimHub* app,
    const char* header,
    const char* text,
    AnimHubView return_view,
    uint32_t timeout_ms) {
    popup_reset(app->popup);
    popup_set_header(app->popup, header, 64, 2, AlignCenter, AlignTop);
    popup_set_text(app->popup, text, 64, 36, AlignCenter, AlignCenter);
    popup_set_context(app->popup, app);
    popup_set_callback(app->popup, anim_hub_popup_done_callback);
    popup_set_timeout(app->popup, timeout_ms);
    popup_enable_timeout(app->popup);
    app->popup_return_view = return_view;
    anim_hub_switch_to(app, AnimHubViewPopup);
}

// "L1_Kuronons_SasTV_128x64" -> "Kuronons SasTV"
static void anim_hub_pretty_name(const char* name, FuriString* out) {
    furi_string_set(out, name);
    if(furi_string_size(out) > 3 && furi_string_get_char(out, 0) == 'L' &&
       furi_string_get_char(out, 1) >= '0' && furi_string_get_char(out, 1) <= '9' &&
       furi_string_get_char(out, 2) == '_') {
        furi_string_right(out, 3);
    }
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
}

static uint32_t anim_hub_total_weight(AnimHub* app) {
    uint32_t total = 0;
    for(size_t i = 0; i < app->anim_count; i++) {
        total += app->anims[i].weight;
    }
    return total;
}

static bool anim_hub_can_play_at_level(const AnimEntry* entry, uint8_t level) {
    return level >= entry->min_level && level <= entry->max_level;
}

/* ---------- reading and writing files ---------- */

static void anim_hub_manifest_path(AnimHub* app, FuriString* out) {
    furi_string_printf(
        out, "%s/" MANIFEST_NAME, furi_string_get_cstr(app->sets[app->set_index].dir));
}

static void anim_hub_data_path(AnimHub* app, const char* kind, FuriString* out) {
    furi_string_printf(
        out, DATA_DIR "/%s_%s.txt", kind, furi_string_get_cstr(app->sets[app->set_index].key));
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
    size_t max) {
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
            entry.weight_max = MAX(entry.weight, (uint32_t)WEIGHT_MAX);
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
    FuriString* path = furi_string_alloc();
    FuriString* new_path = furi_string_alloc();
    FuriString* content = furi_string_alloc_set_str("Filetype: " MANIFEST_FILETYPE "\nVersion: 1\n");
    anim_hub_manifest_path(app, path);
    furi_string_printf(new_path, "%s.new", furi_string_get_cstr(path));

    for(size_t i = 0; i < app->anim_count; i++) {
        const AnimEntry* e = &app->anims[i];
        furi_string_cat_printf(
            content,
            "\nName: %s\nMin butthurt: %lu\nMax butthurt: %lu\nMin level: %lu\nMax level: %lu\nWeight: %lu\n",
            e->name,
            e->min_butthurt,
            e->max_butthurt,
            e->min_level,
            e->max_level,
            e->weight);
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
static bool anim_hub_write_choices(AnimHub* app) {
    FuriString* path = furi_string_alloc();
    FuriString* content = furi_string_alloc();
    anim_hub_data_path(app, "choices", path);
    for(size_t i = 0; i < app->anim_count; i++) {
        furi_string_cat_printf(content, "%lu %s\n", app->anims[i].weight, app->anims[i].name);
    }
    bool ok = anim_hub_write_text_file(app->storage, furi_string_get_cstr(path), content);
    furi_string_free(content);
    furi_string_free(path);
    return ok;
}

// Puts saved choices back onto the loaded list. Returns how many animations changed.
static size_t anim_hub_apply_choices(AnimHub* app) {
    FuriString* path = furi_string_alloc();
    FuriString* line = furi_string_alloc();
    Stream* stream = file_stream_alloc(app->storage);
    size_t changed = 0;
    anim_hub_data_path(app, "choices", path);

    if(file_stream_open(stream, furi_string_get_cstr(path), FSAM_READ, FSOM_OPEN_EXISTING)) {
        while(stream_read_line(stream, line)) {
            furi_string_trim(line);
            size_t space = furi_string_search_char(line, ' ');
            if(space == FURI_STRING_FAILURE) continue;
            uint32_t weight = strtoul(furi_string_get_cstr(line), NULL, 10);
            const char* name = furi_string_get_cstr(line) + space + 1;
            for(size_t i = 0; i < app->anim_count; i++) {
                AnimEntry* e = &app->anims[i];
                if(strcmp(e->name, name) == 0) {
                    if(e->weight != weight) {
                        e->weight = weight;
                        e->weight_max = MAX(e->weight_max, weight);
                        changed++;
                    }
                    break;
                }
            }
        }
    }
    file_stream_close(stream);
    stream_free(stream);

    // Never put back a list where nothing at all can play
    if(changed && anim_hub_total_weight(app) == 0) {
        changed = 0;
    }

    furi_string_free(line);
    furi_string_free(path);
    return changed;
}

// Keeps a copy of the list as it came, so "Reset to defaults" can go back to it
static void anim_hub_backup_defaults(AnimHub* app) {
    FuriString* backup = furi_string_alloc();
    FuriString* manifest = furi_string_alloc();
    anim_hub_data_path(app, "defaults", backup);
    anim_hub_manifest_path(app, manifest);
    if(!storage_file_exists(app->storage, furi_string_get_cstr(backup))) {
        storage_common_copy(
            app->storage, furi_string_get_cstr(manifest), furi_string_get_cstr(backup));
    }
    furi_string_free(manifest);
    furi_string_free(backup);
}

// Looks up an animation's original weight. Returns false if it is not known.
static bool anim_hub_default_weight(
    AnimEntry* defaults,
    size_t default_count,
    const char* name,
    uint32_t* weight) {
    for(size_t i = 0; i < default_count; i++) {
        if(strcmp(defaults[i].name, name) == 0) {
            *weight = defaults[i].weight;
            return true;
        }
    }
    return false;
}

static AnimEntry* anim_hub_load_defaults(AnimHub* app, size_t* count) {
    AnimEntry* defaults = malloc(sizeof(AnimEntry) * MAX_ANIMS);
    FuriString* path = furi_string_alloc();
    anim_hub_data_path(app, "defaults", path);
    if(!anim_hub_read_manifest(
           app->storage, furi_string_get_cstr(path), defaults, count, MAX_ANIMS)) {
        *count = 0;
    }
    furi_string_free(path);
    return defaults;
}

/* ---------- the list of animations ---------- */

static void anim_hub_update_item_text(AnimHub* app, size_t index, uint32_t total) {
    VariableItem* item = app->anims[index].item;
    if(!item) return;
    const AnimEntry* e = &app->anims[index];
    if(e->weight == 0) {
        furi_string_set(app->text, "Off");
    } else {
        furi_string_printf(
            app->text, "%lu (%lu%%)", e->weight, total ? (e->weight * 100 + total / 2) / total : 0);
    }
    variable_item_set_current_value_text(item, furi_string_get_cstr(app->text));
}

static void anim_hub_update_all_texts(AnimHub* app) {
    uint32_t total = anim_hub_total_weight(app);
    for(size_t i = 0; i < app->anim_count; i++) {
        anim_hub_update_item_text(app, i, total);
    }
}

static void anim_hub_weight_changed(VariableItem* item) {
    AnimHub* app = variable_item_get_context(item);
    uint8_t index = variable_item_list_get_selected_item_index(app->list);
    if(index >= app->anim_count) return;
    app->anims[index].weight = variable_item_get_current_value_index(item);
    app->dirty = true;
    anim_hub_update_all_texts(app);
}

static void anim_hub_show_info(void* context, uint32_t index) {
    AnimHub* app = context;
    if(index >= app->anim_count) return;
    const AnimEntry* e = &app->anims[index];
    uint32_t total = anim_hub_total_weight(app);
    FuriString* pretty = furi_string_alloc();
    anim_hub_pretty_name(e->name, pretty);

    furi_string_printf(app->text, "\e#%s\n", furi_string_get_cstr(pretty));
    if(e->weight == 0) {
        furi_string_cat_str(app->text, "Switched off: never plays.\n");
    } else {
        furi_string_cat_printf(
            app->text,
            "Weight %lu of %lu in total,\nso about %lu%% of the time.\n",
            e->weight,
            total,
            total ? (e->weight * 100 + total / 2) / total : 0);
    }
    furi_string_cat_printf(
        app->text,
        "Plays from level %lu to %lu.\nYour Flipper is level %u: %s\n",
        e->min_level,
        e->max_level,
        app->level,
        anim_hub_can_play_at_level(e, app->level) ? "OK" : "not yet");
    furi_string_cat_printf(
        app->text,
        "Mood: plays when grumpiness is %lu to %lu (0 happiest, 14 grumpiest).\n"
        "File: %s",
        e->min_butthurt,
        e->max_butthurt,
        e->name);

    widget_reset(app->info);
    widget_add_text_scroll_element(app->info, 0, 0, 128, 64, furi_string_get_cstr(app->text));
    furi_string_free(pretty);
    app->info_return_view = AnimHubViewList;
    anim_hub_switch_to(app, AnimHubViewInfo);
}

static void anim_hub_build_list(AnimHub* app) {
    variable_item_list_reset(app->list);
    FuriString* label = furi_string_alloc();
    for(size_t i = 0; i < app->anim_count; i++) {
        AnimEntry* e = &app->anims[i];
        anim_hub_pretty_name(e->name, label);
        VariableItem* item = variable_item_list_add(
            app->list,
            furi_string_get_cstr(label),
            e->weight_max + 1,
            anim_hub_weight_changed,
            app);
        variable_item_set_current_value_index(item, e->weight);
        e->item = item;
    }
    furi_string_free(label);
    variable_item_list_set_enter_callback(app->list, anim_hub_show_info, app);
    anim_hub_update_all_texts(app);
}

/* ---------- saving ---------- */

// Saves the list (if changed) and moves on: to the menu, or back to the list if it cannot
static void anim_hub_save_and_leave_list(AnimHub* app) {
    if(!app->dirty) {
        anim_hub_switch_to(app, AnimHubViewMenu);
        return;
    }
    if(anim_hub_total_weight(app) == 0) {
        anim_hub_show_popup(
            app, "Keep one on", "At least one animation\nmust stay on.", AnimHubViewList, 2000);
        return;
    }

    storage_simply_mkdir(app->storage, DATA_DIR);
    anim_hub_backup_defaults(app);
    bool ok = anim_hub_write_manifest(app);
    if(ok) {
        anim_hub_write_choices(app);
        app->dirty = false;
    }

    // Warn if nothing that is on can play at the Flipper's current level
    bool playable = false;
    for(size_t i = 0; i < app->anim_count; i++) {
        if(app->anims[i].weight && anim_hub_can_play_at_level(&app->anims[i], app->level)) {
            playable = true;
            break;
        }
    }

    if(!ok) {
        anim_hub_show_popup(
            app, "Not saved", "Could not write to\nthe SD card.", AnimHubViewMenu, 2500);
    } else if(!playable) {
        anim_hub_show_popup(
            app,
            "Saved, but...",
            "None of the ones that are on\ncan play at your level yet.\nTurn on a low-level one.",
            AnimHubViewList,
            4000);
    } else {
        anim_hub_show_popup(
            app, "Saved!", "Shows from the next\nanimation change.", AnimHubViewMenu, 1500);
    }
}

/* ---------- animation sets (built-in + asset packs) ---------- */

static void anim_hub_add_set(AnimHub* app, const char* label, const char* dir, const char* key) {
    if(app->set_count >= MAX_SETS) return;
    AnimSet* set = &app->sets[app->set_count++];
    set->label = furi_string_alloc_set_str(label);
    set->dir = furi_string_alloc_set_str(dir);
    set->key = furi_string_alloc_set_str(key);
}

static void anim_hub_find_sets(AnimHub* app) {
    FuriString* path = furi_string_alloc();

    furi_string_set_str(path, DOLPHIN_DIR "/" MANIFEST_NAME);
    // Recover from a save that was cut off between writing and swapping the file
    FuriString* new_path = furi_string_alloc_printf("%s.new", furi_string_get_cstr(path));
    if(!storage_file_exists(app->storage, furi_string_get_cstr(path)) &&
       storage_file_exists(app->storage, furi_string_get_cstr(new_path))) {
        storage_common_rename(
            app->storage, furi_string_get_cstr(new_path), furi_string_get_cstr(path));
    }
    furi_string_free(new_path);

    if(storage_file_exists(app->storage, furi_string_get_cstr(path))) {
        anim_hub_add_set(app, "Built-in animations", DOLPHIN_DIR, "dolphin");
    }

    File* dir = storage_file_alloc(app->storage);
    if(storage_dir_open(dir, ASSET_PACKS_DIR)) {
        FileInfo info;
        char name[NAME_LEN_MAX];
        while(app->set_count < MAX_SETS && storage_dir_read(dir, &info, name, sizeof(name))) {
            if(!file_info_is_dir(&info) || name[0] == '.') continue;
            furi_string_printf(path, ASSET_PACKS_DIR "/%s/Anims/" MANIFEST_NAME, name);
            if(!storage_file_exists(app->storage, furi_string_get_cstr(path))) continue;
            FuriString* label = furi_string_alloc_printf("Pack: %s", name);
            FuriString* anim_dir = furi_string_alloc_printf(ASSET_PACKS_DIR "/%s/Anims", name);
            FuriString* key = furi_string_alloc_printf("pack_%s", name);
            anim_hub_add_set(
                app,
                furi_string_get_cstr(label),
                furi_string_get_cstr(anim_dir),
                furi_string_get_cstr(key));
            furi_string_free(key);
            furi_string_free(anim_dir);
            furi_string_free(label);
        }
    }
    storage_dir_close(dir);
    storage_file_free(dir);
    furi_string_free(path);
}

static void anim_hub_menu_callback(void* context, uint32_t index);

static void anim_hub_build_menu(AnimHub* app) {
    submenu_reset(app->menu);
    submenu_set_header(app->menu, furi_string_get_cstr(app->sets[app->set_index].label));
    submenu_add_item(app->menu, "Choose animations", MenuIndexEdit, anim_hub_menu_callback, app);
    submenu_add_item(app->menu, "Turn all on", MenuIndexAllOn, anim_hub_menu_callback, app);
    submenu_add_item(app->menu, "Reset to defaults", MenuIndexReset, anim_hub_menu_callback, app);
    if(app->set_count > 1) {
        submenu_add_item(
            app->menu, "Other animation sets", MenuIndexSwitchSet, anim_hub_menu_callback, app);
    }
    submenu_add_item(app->menu, "How it works", MenuIndexHelp, anim_hub_menu_callback, app);
}

static void anim_hub_open_set(AnimHub* app, size_t index) {
    app->set_index = index;
    app->dirty = false;
    anim_hub_free_entries(app->anims, &app->anim_count);

    FuriString* path = furi_string_alloc();
    anim_hub_manifest_path(app, path);
    bool ok = anim_hub_read_manifest(
        app->storage, furi_string_get_cstr(path), app->anims, &app->anim_count, MAX_ANIMS);
    furi_string_free(path);

    anim_hub_build_menu(app);

    if(!ok || app->anim_count == 0) {
        anim_hub_show_popup(
            app,
            "No animations",
            "Could not read this\nanimation list.",
            app->set_count > 1 ? AnimHubViewSets : AnimHubViewMenu,
            2500);
        return;
    }

    // A firmware update puts the built-in list back to default: put the user's choices back
    size_t restored = anim_hub_apply_choices(app);
    if(restored && anim_hub_write_manifest(app)) {
        anim_hub_build_list(app);
        anim_hub_show_popup(
            app,
            "Settings restored",
            "Your animation choices\nwere put back (an update\nhad reset them).",
            AnimHubViewMenu,
            3000);
        return;
    }

    anim_hub_build_list(app);
    anim_hub_switch_to(app, AnimHubViewMenu);
}

static void anim_hub_sets_callback(void* context, uint32_t index) {
    AnimHub* app = context;
    anim_hub_open_set(app, index);
}

/* ---------- menu actions ---------- */

static void anim_hub_turn_all_on(AnimHub* app) {
    size_t default_count = 0;
    AnimEntry* defaults = anim_hub_load_defaults(app, &default_count);
    for(size_t i = 0; i < app->anim_count; i++) {
        AnimEntry* e = &app->anims[i];
        if(e->weight == 0) {
            uint32_t weight = WEIGHT_DEFAULT;
            if(!anim_hub_default_weight(defaults, default_count, e->name, &weight) ||
               weight == 0) {
                weight = WEIGHT_DEFAULT;
            }
            e->weight = weight;
            e->weight_max = MAX(e->weight_max, weight);
            app->dirty = true;
        }
    }
    anim_hub_free_entries(defaults, &default_count);
    free(defaults);

    if(!app->dirty) {
        anim_hub_show_popup(app, "All on", "Every animation is\nalready on.", AnimHubViewMenu, 1500);
        return;
    }
    anim_hub_build_list(app);
    anim_hub_save_and_leave_list(app);
}

static void anim_hub_reset(AnimHub* app) {
    size_t default_count = 0;
    AnimEntry* defaults = anim_hub_load_defaults(app, &default_count);
    if(default_count == 0) {
        free(defaults);
        anim_hub_show_popup(
            app, "Nothing to reset", "You have not changed\nthis list yet.", AnimHubViewMenu, 2000);
        return;
    }
    for(size_t i = 0; i < app->anim_count; i++) {
        AnimEntry* e = &app->anims[i];
        uint32_t weight;
        if(anim_hub_default_weight(defaults, default_count, e->name, &weight)) {
            e->weight = weight;
            e->weight_max = MAX((uint32_t)WEIGHT_MAX, weight);
        }
    }
    anim_hub_free_entries(defaults, &default_count);
    free(defaults);

    bool ok = anim_hub_total_weight(app) > 0 && anim_hub_write_manifest(app);
    if(ok) {
        FuriString* path = furi_string_alloc();
        anim_hub_data_path(app, "choices", path);
        storage_common_remove(app->storage, furi_string_get_cstr(path));
        furi_string_free(path);
    }
    app->dirty = false;
    anim_hub_build_list(app);
    anim_hub_show_popup(
        app,
        ok ? "Reset done" : "Not reset",
        ok ? "Back to the original\nanimation settings." : "Could not write to\nthe SD card.",
        AnimHubViewMenu,
        2000);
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
        "Pick which desktop animations play, and how often.\n"
        "\n"
        "In Choose animations, press Left/Right on an animation:\n"
        "Off = never plays.\n"
        "1 to 20 = how often. Higher plays more. The % shows its share.\n"
        "Press OK on one for details, like which levels it plays at.\n"
        "\n"
        "Press Back to save. Changes show from the next animation change.\n"
        "\n"
        "After a firmware update, open Anim Hub once to put your choices back.\n"
        "\n"
        "Photon by PhotoTyler");
    app->info_return_view = AnimHubViewMenu;
    anim_hub_switch_to(app, AnimHubViewInfo);
}

static void anim_hub_menu_callback(void* context, uint32_t index) {
    AnimHub* app = context;
    switch(index) {
    case MenuIndexEdit:
        anim_hub_switch_to(app, AnimHubViewList);
        break;
    case MenuIndexAllOn:
        anim_hub_turn_all_on(app);
        break;
    case MenuIndexReset:
        anim_hub_reset(app);
        break;
    case MenuIndexSwitchSet:
        anim_hub_switch_to(app, AnimHubViewSets);
        break;
    case MenuIndexHelp:
        anim_hub_show_help(app);
        break;
    default:
        break;
    }
}

/* ---------- navigation ---------- */

static bool anim_hub_custom_event_callback(void* context, uint32_t event) {
    AnimHub* app = context;
    if(event == AnimHubEventPopupDone) {
        if(app->quit_after_popup) {
            view_dispatcher_stop(app->view_dispatcher);
            return true;
        }
        anim_hub_switch_to(app, app->popup_return_view);
        return true;
    }
    return false;
}

// Back button. Returning false closes the app.
static bool anim_hub_back_callback(void* context) {
    AnimHub* app = context;
    switch(app->current_view) {
    case AnimHubViewSets:
        return false;
    case AnimHubViewMenu:
        if(app->set_count > 1) {
            anim_hub_switch_to(app, AnimHubViewSets);
            return true;
        }
        return false;
    case AnimHubViewList:
        anim_hub_save_and_leave_list(app);
        return true;
    case AnimHubViewInfo:
        anim_hub_switch_to(app, app->info_return_view);
        return true;
    case AnimHubViewPopup:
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
    app->text = furi_string_alloc();
    app->gui = furi_record_open(RECORD_GUI);
    app->storage = furi_record_open(RECORD_STORAGE);

    Dolphin* dolphin = furi_record_open(RECORD_DOLPHIN);
    DolphinStats stats = dolphin_stats(dolphin);
    app->level = stats.level;
    furi_record_close(RECORD_DOLPHIN);

    app->view_dispatcher = view_dispatcher_alloc();
    view_dispatcher_set_event_callback_context(app->view_dispatcher, app);
    view_dispatcher_set_custom_event_callback(app->view_dispatcher, anim_hub_custom_event_callback);
    view_dispatcher_set_navigation_event_callback(app->view_dispatcher, anim_hub_back_callback);
    view_dispatcher_attach_to_gui(app->view_dispatcher, app->gui, ViewDispatcherTypeFullscreen);

    app->sets_menu = submenu_alloc();
    submenu_set_header(app->sets_menu, "Anim Hub");
    view_dispatcher_add_view(
        app->view_dispatcher, AnimHubViewSets, submenu_get_view(app->sets_menu));
    app->menu = submenu_alloc();
    view_dispatcher_add_view(app->view_dispatcher, AnimHubViewMenu, submenu_get_view(app->menu));
    app->list = variable_item_list_alloc();
    view_dispatcher_add_view(
        app->view_dispatcher, AnimHubViewList, variable_item_list_get_view(app->list));
    app->info = widget_alloc();
    view_dispatcher_add_view(app->view_dispatcher, AnimHubViewInfo, widget_get_view(app->info));
    app->popup = popup_alloc();
    view_dispatcher_add_view(app->view_dispatcher, AnimHubViewPopup, popup_get_view(app->popup));
    return app;
}

static void anim_hub_free(AnimHub* app) {
    view_dispatcher_remove_view(app->view_dispatcher, AnimHubViewSets);
    view_dispatcher_remove_view(app->view_dispatcher, AnimHubViewMenu);
    view_dispatcher_remove_view(app->view_dispatcher, AnimHubViewList);
    view_dispatcher_remove_view(app->view_dispatcher, AnimHubViewInfo);
    view_dispatcher_remove_view(app->view_dispatcher, AnimHubViewPopup);
    submenu_free(app->sets_menu);
    submenu_free(app->menu);
    variable_item_list_free(app->list);
    widget_free(app->info);
    popup_free(app->popup);
    view_dispatcher_free(app->view_dispatcher);

    anim_hub_free_entries(app->anims, &app->anim_count);
    for(size_t i = 0; i < app->set_count; i++) {
        furi_string_free(app->sets[i].label);
        furi_string_free(app->sets[i].dir);
        furi_string_free(app->sets[i].key);
    }
    furi_string_free(app->text);
    furi_record_close(RECORD_STORAGE);
    furi_record_close(RECORD_GUI);
    free(app);
}

int32_t anim_hub_app(void* p) {
    UNUSED(p);
    AnimHub* app = anim_hub_alloc();

    anim_hub_find_sets(app);
    if(app->set_count == 0) {
        anim_hub_show_popup(
            app,
            "No animations found",
            "Check the SD card is in.",
            AnimHubViewPopup,
            3000);
        app->quit_after_popup = true;
    } else {
        for(size_t i = 0; i < app->set_count; i++) {
            submenu_add_item(
                app->sets_menu,
                furi_string_get_cstr(app->sets[i].label),
                i,
                anim_hub_sets_callback,
                app);
        }
        if(app->set_count == 1) {
            anim_hub_open_set(app, 0);
        } else {
            anim_hub_switch_to(app, AnimHubViewSets);
        }
    }

    view_dispatcher_run(app->view_dispatcher);

    // Pressing Back past the first screen closes the app: save anything left unsaved
    if(app->dirty && anim_hub_total_weight(app) > 0) {
        storage_simply_mkdir(app->storage, DATA_DIR);
        anim_hub_backup_defaults(app);
        if(anim_hub_write_manifest(app)) anim_hub_write_choices(app);
    }

    anim_hub_free(app);
    return 0;
}
