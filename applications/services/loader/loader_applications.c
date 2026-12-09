#include "loader.h"
#include "loader_applications.h"
#include <dialogs/dialogs.h>
#include <flipper_application/flipper_application.h>
#include <assets_icons.h>
#include <gui/gui.h>
#include <gui/view_holder.h>
#include <gui/modules/loading.h>
#include <dolphin/dolphin.h>
#include <lib/toolbox/path.h>

#define TAG "LoaderApplications"

#ifdef JS_RUNNER_FAP
#define JS_RUNNER_APP EXT_PATH("apps/assets/js_app.fap")
#else
#define JS_RUNNER_APP "JS Runner"
#endif

struct LoaderApplications {
    FuriThread* thread;
    void (*closed_cb)(void*);
    void* context;
};

static int32_t loader_applications_thread(void* p);

LoaderApplications* loader_applications_alloc(void (*closed_cb)(void*), void* context) {
    LoaderApplications* loader_applications = malloc(sizeof(LoaderApplications));
    loader_applications->thread =
        furi_thread_alloc_ex(TAG, 768, loader_applications_thread, (void*)loader_applications);
    loader_applications->closed_cb = closed_cb;
    loader_applications->context = context;
    furi_thread_start(loader_applications->thread);
    return loader_applications;
}

void loader_applications_free(LoaderApplications* loader_applications) {
    furi_assert(loader_applications);
    furi_thread_join(loader_applications->thread);
    furi_thread_free(loader_applications->thread);
    free(loader_applications);
}

/* Photon: remember each app's name and icon while the Apps list is open, so coming back
 * from an app doesn't have to open every .fap again. Kept small (it stays in memory while
 * the app runs): a hash of the path plus the file size, the name and the 10x10 icon. */
#define APPS_CACHE_MAX      64
#define APPS_CACHE_NAME_LEN 32

typedef struct {
    uint32_t path_hash;
    uint32_t size;
    char name[APPS_CACHE_NAME_LEN];
    uint8_t icon[FAP_MANIFEST_MAX_ICON_SIZE];
} AppsCacheEntry;

typedef struct {
    AppsCacheEntry* entries;
    size_t count;
    size_t next; // oldest entry, replaced first when full
    FuriMutex* mutex;
} AppsCache;

typedef struct {
    FuriString* file_path;
    AppsCache cache;
    DialogsApp* dialogs;
    Storage* storage;
    Loader* loader;

    Gui* gui;
    ViewHolder* view_holder;
    Loading* loading;
} LoaderApplicationsApp;

static LoaderApplicationsApp* loader_applications_app_alloc(void) {
    LoaderApplicationsApp* app = malloc(sizeof(LoaderApplicationsApp)); //-V799
    app->file_path = furi_string_alloc_set(EXT_PATH("apps"));
    app->cache.mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    app->dialogs = furi_record_open(RECORD_DIALOGS);
    app->storage = furi_record_open(RECORD_STORAGE);
    app->loader = furi_record_open(RECORD_LOADER);

    app->gui = furi_record_open(RECORD_GUI);
    app->view_holder = view_holder_alloc();
    app->loading = loading_alloc();

    view_holder_attach_to_gui(app->view_holder, app->gui);

    return app;
} //-V773

static void loader_applications_app_free(LoaderApplicationsApp* app) {
    furi_assert(app);

    view_holder_free(app->view_holder);
    loading_free(app->loading);
    furi_record_close(RECORD_GUI);

    furi_record_close(RECORD_LOADER);
    furi_record_close(RECORD_DIALOGS);
    furi_record_close(RECORD_STORAGE);
    furi_string_free(app->file_path);
    free(app->cache.entries);
    furi_mutex_free(app->cache.mutex);
    free(app);
}

static bool loader_applications_item_callback(
    FuriString* path,
    void* context,
    uint8_t** icon_ptr,
    FuriString* item_name) {
    LoaderApplicationsApp* loader_applications_app = context;
    furi_assert(loader_applications_app);
    if(furi_string_end_with(path, ".fap")) {
        AppsCache* cache = &loader_applications_app->cache;
        FileInfo info;
        bool have_size = storage_common_stat(
                             loader_applications_app->storage, furi_string_get_cstr(path), &info) ==
                         FSE_OK;
        uint32_t hash = 2166136261u; // FNV-1a
        for(const char* c = furi_string_get_cstr(path); *c; c++) {
            hash = (hash ^ (uint8_t)*c) * 16777619u;
        }

        if(have_size) {
            bool hit = false;
            furi_mutex_acquire(cache->mutex, FuriWaitForever);
            for(size_t i = 0; i < cache->count; i++) {
                AppsCacheEntry* e = &cache->entries[i];
                if(e->path_hash == hash && e->size == (uint32_t)info.size) {
                    furi_string_set_str(item_name, e->name);
                    memcpy(*icon_ptr, e->icon, FAP_MANIFEST_MAX_ICON_SIZE);
                    hit = true;
                    break;
                }
            }
            furi_mutex_release(cache->mutex);
            if(hit) return true;
        }

        bool ok = flipper_application_load_name_and_icon(
            path, loader_applications_app->storage, icon_ptr, item_name);

        if(ok && have_size) {
            furi_mutex_acquire(cache->mutex, FuriWaitForever);
            if(!cache->entries) {
                cache->entries = malloc(sizeof(AppsCacheEntry) * APPS_CACHE_MAX);
            }
            AppsCacheEntry* e;
            if(cache->count < APPS_CACHE_MAX) {
                e = &cache->entries[cache->count++];
            } else {
                e = &cache->entries[cache->next];
                cache->next = (cache->next + 1) % APPS_CACHE_MAX;
            }
            e->path_hash = hash;
            e->size = info.size;
            strlcpy(e->name, furi_string_get_cstr(item_name), sizeof(e->name));
            memcpy(e->icon, *icon_ptr, FAP_MANIFEST_MAX_ICON_SIZE);
            furi_mutex_release(cache->mutex);
        }
        return ok;
    } else {
        path_extract_filename(path, item_name, false);
        memcpy(*icon_ptr, icon_get_frame_data(&I_js_script_10px, 0), FAP_MANIFEST_MAX_ICON_SIZE);
        return true;
    }
}

static bool loader_applications_select_app(LoaderApplicationsApp* loader_applications_app) {
    const DialogsFileBrowserOptions browser_options = {
        .extension = ".fap|.js",
        .skip_assets = true,
        .icon = &I_unknown_10px,
        .hide_ext = true,
        .item_loader_callback = loader_applications_item_callback,
        .item_loader_context = loader_applications_app,
        .base_path = EXT_PATH("apps"),
    };

    return dialog_file_browser_show(
        loader_applications_app->dialogs,
        loader_applications_app->file_path,
        loader_applications_app->file_path,
        &browser_options);
}

#define APPLICATION_STOP_EVENT 1

static void loader_pubsub_callback(const void* message, void* context) {
    const LoaderEvent* event = message;
    const FuriThreadId thread_id = (FuriThreadId)context;

    if(event->type == LoaderEventTypeNoMoreAppsInQueue) {
        furi_thread_flags_set(thread_id, APPLICATION_STOP_EVENT);
    }
}

static void
    loader_applications_start_app(LoaderApplicationsApp* app, const char* name, const char* args) {
    if(!furi_string_start_with_str(app->file_path, EXT_PATH("apps/Games/")) &&
       !furi_string_start_with_str(app->file_path, EXT_PATH("apps/Media/"))) {
        dolphin_deed(DolphinDeedPluginInternalStart);
    }

    // load app
    FuriThreadId thread_id = furi_thread_get_current_id();
    FuriPubSubSubscription* subscription =
        furi_pubsub_subscribe(loader_get_pubsub(app->loader), loader_pubsub_callback, thread_id);

    LoaderStatus status = loader_start_with_gui_error(app->loader, name, args);

    if(status == LoaderStatusOk) {
        furi_thread_flags_wait(APPLICATION_STOP_EVENT, FuriFlagWaitAny, FuriWaitForever);
    }

    furi_pubsub_unsubscribe(loader_get_pubsub(app->loader), subscription);
    furi_thread_flags_clear(APPLICATION_STOP_EVENT);
}

static int32_t loader_applications_thread(void* p) {
    LoaderApplications* loader_applications = p;
    LoaderApplicationsApp* app = loader_applications_app_alloc();

    // start loading animation
    view_holder_set_view(app->view_holder, loading_get_view(app->loading));

    while(loader_applications_select_app(app)) {
        if(!furi_string_end_with(app->file_path, ".js")) {
            loader_applications_start_app(app, furi_string_get_cstr(app->file_path), NULL);
        } else {
            loader_applications_start_app(
                app, JS_RUNNER_APP, furi_string_get_cstr(app->file_path));
        }
    }

    // stop loading animation
    view_holder_set_view(app->view_holder, NULL);

    loader_applications_app_free(app);

    if(loader_applications->closed_cb) {
        loader_applications->closed_cb(loader_applications->context);
    }

    return 0;
}
