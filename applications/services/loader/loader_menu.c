#include <gui/modules/menu.h>
#include <gui/modules/submenu.h>
#include <assets_icons.h>
#include <applications.h>
#include <archive/helpers/archive_favorites.h>
#include <toolbox/run_parallel.h>
#include <archive/helpers/archive_helpers_ext.h>

#include "loader.h"
#include "loader_i.h"
#include "loader_menu.h"
#include "loader_menu_storage_i.h"

#include <flipper_application/flipper_application.h>
#include <toolbox/stream/file_stream.h>
#include <gui/modules/file_browser.h>
#include <core/dangerous_defines.h>
#include <momentum/momentum.h>
#include <gui/icon_i.h>
#include <furi_hal.h>
#include <m-array.h>

extern void menu_set_julve_nav_callbacks(
    Menu* menu,
    MenuItemCallback up_cb,
    MenuItemCallback down_cb,
    void* context);

#define TAG                  "LoaderMenu"
#define GAMES_MENU_PATH      EXT_PATH("apps/Games/games_menu.txt")
#define GAMES_LAST_GAME_PATH EXT_PATH("apps/Games/.last_game.txt")

typedef enum {
    LoaderMenuViewPrimary,
    LoaderMenuViewSettings,
} LoaderMenuView;

struct LoaderMenu {
    FuriThread* thread;
    void (*closed_cb)(void*);
    void* context;

    Loader* loader;
    FuriPubSubSubscription* subscription;

    uint32_t selected_primary;
    uint32_t selected_setting;
    LoaderMenuView current_view;
    bool settings_only;
};

static int32_t loader_menu_thread(void* p);

static void loader_pubsub_callback(const void* message, void* context) {
    const LoaderEvent* event = message;
    LoaderMenu* loader_menu = context;

    if(event->type == LoaderEventTypeApplicationBeforeLoad) {
        if(loader_menu->thread) {
            furi_thread_flags_set(furi_thread_get_id(loader_menu->thread), 0);
            furi_thread_join(loader_menu->thread);
            furi_thread_free(loader_menu->thread);
            loader_menu->thread = NULL;
        }
    } else if(event->type == LoaderEventTypeNoMoreAppsInQueue) {
        if(!loader_menu->thread) {
            loader_menu->thread = furi_thread_alloc_ex(TAG, 3072, loader_menu_thread, loader_menu);
            furi_thread_start(loader_menu->thread);
        }
    }
}

enum {
    LoaderMenuIndexApplications = (uint32_t)-1,
    LoaderMenuIndexLast = (uint32_t)-2,
    LoaderMenuIndexSettings = (uint32_t)-3,
    LoaderMenuIndexNoGames = (uint32_t)-5,
};

LoaderMenu* loader_menu_alloc(void (*closed_cb)(void*), void* context, bool settings_only) {
    LoaderMenu* loader_menu = malloc(sizeof(LoaderMenu));
    loader_menu->closed_cb = closed_cb;
    loader_menu->context = context;
    loader_menu->selected_primary = LoaderMenuIndexApplications;
    loader_menu->selected_setting = 0;
    loader_menu->settings_only = settings_only;
    loader_menu->current_view = settings_only ? LoaderMenuViewSettings : LoaderMenuViewPrimary;
    loader_menu->loader = furi_record_open(RECORD_LOADER);

    view_holder_set_back_callback(loader_menu->loader->view_holder, NULL, NULL);
    view_holder_set_view(
        loader_menu->loader->view_holder, loading_get_view(loader_menu->loader->loading));

    loader_menu->subscription = furi_pubsub_subscribe(
        loader_get_pubsub(loader_menu->loader), loader_pubsub_callback, loader_menu);

    loader_menu->thread = furi_thread_alloc_ex(TAG, 3072, loader_menu_thread, loader_menu);
    furi_thread_start(loader_menu->thread);
    return loader_menu;
}

void loader_menu_free(LoaderMenu* loader_menu) {
    furi_assert(loader_menu);

    furi_pubsub_unsubscribe(loader_get_pubsub(loader_menu->loader), loader_menu->subscription);
    furi_record_close(RECORD_LOADER);

    if(loader_menu->thread) {
        furi_thread_join(loader_menu->thread);
        furi_thread_free(loader_menu->thread);
    }

    view_holder_set_view(loader_menu->loader->view_holder, NULL);

    free(loader_menu);
}

typedef struct {
    const char* name;
    const Icon* icon;
    const char* path;
    bool icon_dynamic; // true if icon was malloc'd and must be freed
} MenuApp;

ARRAY_DEF(MenuAppList, MenuApp, M_POD_OPLIST)
#define M_OPL_MenuAppList_t() ARRAY_OPLIST(MenuAppList, M_POD_OPLIST)

typedef struct {
    LoaderMenu* loader_menu;
    Menu* primary_menu;
    Submenu* settings_menu;
    MenuAppList_t apps_list;
} LoaderMenuApp;

static void loader_menu_save_last_game(const char* path) {
    if(!path || !path[0]) return;
    Storage* storage = furi_record_open(RECORD_STORAGE);
    storage_simply_mkdir(storage, EXT_PATH("apps/Games"));
    Stream* stream = file_stream_alloc(storage);
    if(file_stream_open(stream, GAMES_LAST_GAME_PATH, FSAM_WRITE, FSOM_CREATE_ALWAYS)) {
        stream_write_format(stream, "%s\n", path);
    }
    file_stream_close(stream);
    stream_free(stream);
    furi_record_close(RECORD_STORAGE);
}

static void loader_menu_start(const char* name) {
    Loader* loader = furi_record_open(RECORD_LOADER);
    loader_start_detached_with_gui_error(loader, name, NULL);
    furi_record_close(RECORD_LOADER);
}

static void loader_menu_apps_callback(void* context, uint32_t index) {
    LoaderMenuApp* app = context;
    const MenuApp* menu_app = MenuAppList_get(app->apps_list, index);
    const char* name = menu_app->path ? menu_app->path : menu_app->name;

    if((momentum_settings.game_menu_only || momentum_settings.kid_mode) && menu_app->path) {
        loader_menu_save_last_game(menu_app->path);
    }

    if(menu_app->path && !strstr(menu_app->path, ".fap")) {
        run_with_default_app(menu_app->path);
    } else {
        loader_menu_start(name);
    }
}

static void loader_menu_select_random_callback(void* context, uint32_t index) {
    UNUSED(index);
    LoaderMenuApp* app = context;
    size_t count = MenuAppList_size(app->apps_list);
    if(count == 0) return;

    uint32_t pick = 0;
    if(count > 1) {
        uint32_t cur = menu_get_selected_item(app->primary_menu);
        if(cur >= count) cur = 0;
        pick = (cur + 1 + (furi_hal_random_get() % (count - 1))) % count;
    }
    menu_set_selected_item(app->primary_menu, pick);
}

static void loader_menu_select_last_game_callback(void* context, uint32_t index) {
    UNUSED(index);
    LoaderMenuApp* app = context;
    size_t count = MenuAppList_size(app->apps_list);
    if(count == 0) return;

    Storage* storage = furi_record_open(RECORD_STORAGE);
    FuriString* last_str = furi_string_alloc();
    FuriString* full_str = furi_string_alloc();
    bool has_last = false;

    Stream* last_stream = file_stream_alloc(storage);
    if(file_stream_open(last_stream, GAMES_LAST_GAME_PATH, FSAM_READ, FSOM_OPEN_EXISTING)) {
        if(stream_read_line(last_stream, last_str)) {
            furi_string_trim(last_str);
            if(!furi_string_empty(last_str)) {
                if(furi_string_start_with(last_str, "/")) {
                    furi_string_set(full_str, last_str);
                } else {
                    furi_string_printf(
                        full_str, "%s/%s", EXT_PATH("apps/Games"), furi_string_get_cstr(last_str));
                }
                has_last = true;
            }
        }
    }
    file_stream_close(last_stream);
    stream_free(last_stream);
    furi_record_close(RECORD_STORAGE);

    if(has_last) {
        const char* target = furi_string_get_cstr(full_str);
        uint32_t idx = 0;
        for
            M_EACH(menu_app, app->apps_list, MenuAppList_t) {
                if(menu_app->path && strcmp(menu_app->path, target) == 0) {
                    menu_set_selected_item(app->primary_menu, idx);
                    break;
                }
                idx++;
            }
    }

    furi_string_free(full_str);
    furi_string_free(last_str);
}

static void loader_menu_noop_callback(void* context, uint32_t index) {
    UNUSED(context);
    UNUSED(index);
}

static void loader_menu_last_callback(void* context, uint32_t index) {
    UNUSED(index);
    UNUSED(context);
    const char* path = FLIPPER_EXTERNAL_APPS[FLIPPER_EXTERNAL_APPS_COUNT - 1].name;
    loader_menu_start(path);
}

static void loader_menu_applications_callback(void* context, uint32_t index) {
    UNUSED(index);
    UNUSED(context);
    const char* name = LOADER_APPLICATIONS_NAME;
    loader_menu_start(name);
}

// Can't do this in GUI callbacks because now ViewHolder waits for ongoing
// input, and inputs are not processed because GUI is processing callbacks
static int32_t loader_menu_setting_pin_unpin_parallel(void* context) {
    const char* name = context;
    archive_favorites_handle_setting_pin_unpin(name, NULL);
    return 0;
}

static void
    loader_menu_settings_menu_callback(void* context, InputType input_type, uint32_t index) {
    UNUSED(context);
    const char* name = FLIPPER_SETTINGS_APPS[index].name;

    if(input_type == InputTypeShort) {
        // Workaround for SD format when app can't be opened
        if(!strcmp(name, "Storage")) {
            Storage* storage = furi_record_open(RECORD_STORAGE);
            FS_Error status = storage_sd_status(storage);
            furi_record_close(RECORD_STORAGE);
            // If SD card not ready, cannot be formatted, so we want loader to give
            // normal error message, with function below
            if(status != FSE_NOT_READY) {
                // Attempt to launch the app, and if failed offer to format SD card
                run_parallel(loader_menu_storage_settings, storage, 512);
                return;
            }
        }
        loader_menu_start(name);
    } else if(input_type == InputTypeLong) {
        run_parallel(loader_menu_setting_pin_unpin_parallel, (void*)name, 512);
    }
}

// Can't do this in GUI callbacks because now ViewHolder waits for ongoing
// input, and inputs are not processed because GUI is processing callbacks
static void loader_menu_set_view_pending(void* context, uint32_t arg) {
    LoaderMenuApp* app = context;
    view_holder_set_view(app->loader_menu->loader->view_holder, (View*)arg);
}

static void loader_menu_switch_to_settings(void* context, uint32_t index) {
    UNUSED(index);
    LoaderMenuApp* app = context;
    furi_timer_pending_callback(
        loader_menu_set_view_pending, app, (uint32_t)submenu_get_view(app->settings_menu));
    app->loader_menu->current_view = LoaderMenuViewSettings;
}

static void loader_menu_back(void* context) {
    LoaderMenuApp* app = context;
    if(app->loader_menu->current_view == LoaderMenuViewSettings &&
       !app->loader_menu->settings_only) {
        furi_timer_pending_callback(
            loader_menu_set_view_pending, app, (uint32_t)menu_get_view(app->primary_menu));
        app->loader_menu->current_view = LoaderMenuViewPrimary;
    } else {
        furi_thread_flags_set(furi_thread_get_id(app->loader_menu->thread), 0);
        if(app->loader_menu->closed_cb) {
            app->loader_menu->closed_cb(app->loader_menu->context);
        }
    }
}

static void loader_menu_add_app_entry(
    LoaderMenuApp* app,
    const char* name,
    const Icon* icon,
    const char* path,
    bool icon_dynamic) {
    MenuAppList_push_back(app->apps_list, (MenuApp){name, icon, path, icon_dynamic});
    menu_add_item(
        app->primary_menu,
        name,
        icon,
        MenuAppList_size(app->apps_list) - 1,
        loader_menu_apps_callback,
        app);
}

static const Icon* loader_menu_get_ext_icon(Storage* storage, const char* path) {
    if(storage_dir_exists(storage, path)) return &I_dir_10px;
    const char* ext = strrchr(path, '.');
    if(ext && strcasecmp(ext, ".js") == 0) return &I_js_script_10px;

    return &I_file_10px;
}

bool loader_menu_load_fap_meta(
    Storage* storage,
    FuriString* path,
    FuriString* name,
    const Icon** icon) {
    *icon = NULL;
    uint8_t* icon_buf = calloc(1, CUSTOM_ICON_MAX_SIZE);
    if(!flipper_application_load_name_and_icon(path, storage, &icon_buf, name)) {
        free(icon_buf);
        icon_buf = NULL;
        return false;
    }
    *icon = malloc(sizeof(Icon));
    FURI_CONST_ASSIGN((*icon)->frame_count, 1);
    FURI_CONST_ASSIGN((*icon)->frame_rate, 1);
    FURI_CONST_ASSIGN((*icon)->width, 10);
    FURI_CONST_ASSIGN((*icon)->height, 10);
    FURI_CONST_ASSIGN_PTR((*icon)->frames, malloc(sizeof(const uint8_t*)));
    FURI_CONST_ASSIGN_PTR((*icon)->frames[0], icon_buf);
    return true;
}

static void loader_menu_find_add_app(LoaderMenuApp* app, Storage* storage, FuriString* line) {
    const char* name = NULL;
    const Icon* icon = NULL;
    const char* path = NULL;
    bool icon_dynamic = false;
    if(furi_string_start_with(line, "/")) {
        path = strdup(furi_string_get_cstr(line));
        if(loader_menu_load_fap_meta(storage, line, line, &icon)) {
            icon_dynamic = true;
        } else {
            icon = loader_menu_get_ext_icon(storage, path);
            icon_dynamic = false;
        }
        name = strdup(furi_string_get_cstr(line));
    } else {
        for(size_t i = 0; !name && i < FLIPPER_APPS_COUNT; i++) {
            if(furi_string_equal(line, FLIPPER_APPS[i].name)) {
                name = FLIPPER_APPS[i].name;
                icon = FLIPPER_APPS[i].icon;
            }
        }
        for(size_t i = 0; !name && i < FLIPPER_EXTERNAL_APPS_COUNT; i++) {
            if(furi_string_equal(line, FLIPPER_EXTERNAL_APPS[i].name)) {
                name = FLIPPER_EXTERNAL_APPS[i].name;
                icon = FLIPPER_EXTERNAL_APPS[i].icon;
            }
        }
    }
    // Path only set for FAPs
    if(name && icon) {
        loader_menu_add_app_entry(app, name, icon, path, icon_dynamic);
    }
}

static void loader_menu_scan_games_dir(
    Storage* storage,
    const char* dir_path,
    const char* rel_prefix,
    char*** games,
    size_t* count,
    size_t* cap,
    uint8_t depth) {
    if(depth > 3) return;

    FileInfo* file_info = malloc(sizeof(FileInfo));
    char* name = malloc(256);
    size_t subdir_cap = 8;
    size_t subdir_count = 0;
    char** subdirs = malloc(subdir_cap * sizeof(char*));
    File* dir = storage_file_alloc(storage);

    if(file_info && name && subdirs && storage_dir_open(dir, dir_path)) {
        while(storage_dir_read(dir, file_info, name, 256)) {
            if(name[0] == '.') continue;
            if(file_info_is_dir(file_info)) {
                if(depth < 3) {
                    if(subdir_count == subdir_cap) {
                        subdir_cap *= 2;
                        subdirs = realloc(subdirs, subdir_cap * sizeof(char*));
                    }
                    subdirs[subdir_count++] = strdup(name);
                }
            } else {
                const char* ext = strrchr(name, '.');
                if(ext && strcasecmp(ext, ".fap") == 0) {
                    if(*count == *cap) {
                        *cap *= 2;
                        *games = realloc(*games, *cap * sizeof(char*));
                    }
                    if(rel_prefix[0] != '\0') {
                        size_t len = strlen(rel_prefix) + strlen(name) + 2;
                        char* rel = malloc(len);
                        snprintf(rel, len, "%s/%s", rel_prefix, name);
                        (*games)[(*count)++] = rel;
                    } else {
                        (*games)[(*count)++] = strdup(name);
                    }
                }
            }
        }
    }

    storage_dir_close(dir);
    storage_file_free(dir);
    free(name);
    free(file_info);

    if(subdirs) {
        for(size_t i = 0; i < subdir_count; i++) {
            size_t next_dir_len = strlen(dir_path) + strlen(subdirs[i]) + 2;
            char* next_dir = malloc(next_dir_len);
            snprintf(next_dir, next_dir_len, "%s/%s", dir_path, subdirs[i]);

            size_t next_rel_len =
                (rel_prefix[0] != '\0' ? strlen(rel_prefix) + 1 : 0) + strlen(subdirs[i]) + 1;
            char* next_rel = malloc(next_rel_len);
            if(rel_prefix[0] != '\0') {
                snprintf(next_rel, next_rel_len, "%s/%s", rel_prefix, subdirs[i]);
            } else {
                snprintf(next_rel, next_rel_len, "%s", subdirs[i]);
            }

            loader_menu_scan_games_dir(storage, next_dir, next_rel, games, count, cap, depth + 1);
            free(next_rel);
            free(next_dir);
            free(subdirs[i]);
        }
        free(subdirs);
    }
}

static void loader_menu_build_menu(LoaderMenuApp* app, LoaderMenu* menu) {
    MenuAppList_init(app->apps_list);

    if(momentum_settings.game_menu_only || momentum_settings.kid_mode) {
        Storage* storage = furi_record_open(RECORD_STORAGE);

        // If games_menu.txt does not exist, automatically populate it recursively up to depth 3
        if(!storage_file_exists(storage, GAMES_MENU_PATH)) {
            size_t cap = 32;
            size_t count = 0;
            char** games = malloc(cap * sizeof(char*));

            if(games) {
                loader_menu_scan_games_dir(
                    storage, EXT_PATH("apps/Games"), "", &games, &count, &cap, 0);

                for(size_t i = 0; i < count; i++) {
                    for(size_t j = i + 1; j < count; j++) {
                        if(strcasecmp(games[i], games[j]) > 0) {
                            char* tmp = games[i];
                            games[i] = games[j];
                            games[j] = tmp;
                        }
                    }
                }

                storage_simply_mkdir(storage, EXT_PATH("apps/Games"));
                Stream* out_stream = file_stream_alloc(storage);
                if(file_stream_open(out_stream, GAMES_MENU_PATH, FSAM_WRITE, FSOM_CREATE_ALWAYS)) {
                    for(size_t i = 0; i < count; i++) {
                        stream_write_format(out_stream, "%s\n", games[i]);
                    }
                }
                file_stream_close(out_stream);
                stream_free(out_stream);

                for(size_t i = 0; i < count; i++) {
                    free(games[i]);
                }
                free(games);
            }
        }

        FuriString* str = furi_string_alloc();
        FuriString* line = furi_string_alloc();
        FuriString* custom_str = furi_string_alloc();
        Stream* stream = file_stream_alloc(storage);
        if(file_stream_open(stream, GAMES_MENU_PATH, FSAM_READ, FSOM_OPEN_EXISTING)) {
            while(stream_read_line(stream, line)) {
                furi_string_trim(line);
                if(furi_string_empty(line) || furi_string_start_with(line, "#")) continue;

                // Optional syntax: path|Custom Display Name
                furi_string_reset(custom_str);
                size_t sep_pos = furi_string_search_char(line, '|');
                if(sep_pos != FURI_STRING_FAILURE) {
                    furi_string_set_n(
                        custom_str, line, sep_pos + 1, furi_string_size(line) - sep_pos - 1);
                    furi_string_trim(custom_str);
                    furi_string_left(line, sep_pos);
                    furi_string_trim(line);
                }
                if(furi_string_empty(line)) continue;

                // Support both full path (/ext/apps/Games/foo.fap) and relative path (Arcade/foo.fap)
                if(furi_string_start_with(line, "/")) {
                    furi_string_set(str, line);
                } else {
                    furi_string_printf(
                        str, "%s/%s", EXT_PATH("apps/Games"), furi_string_get_cstr(line));
                }

                const char* full_path = furi_string_get_cstr(str);
                const char* filename = strrchr(full_path, '/');
                filename = filename ? filename + 1 : full_path;

                // Format default display name from filename (strip .fap and replace underscores)
                char disp_name[64];
                strlcpy(disp_name, filename, sizeof(disp_name));
                char* ext = strrchr(disp_name, '.');
                if(ext && strcasecmp(ext, ".fap") == 0) {
                    *ext = '\0';
                }
                for(char* p = disp_name; *p; p++) {
                    if(*p == '_') *p = ' ';
                }

                const Icon* icon = NULL;
                bool icon_dynamic = false;
                FuriString* temp_name = furi_string_alloc();
                if(loader_menu_load_fap_meta(storage, str, temp_name, &icon)) {
                    icon_dynamic = true;
                    if(!furi_string_empty(temp_name)) {
                        strlcpy(disp_name, furi_string_get_cstr(temp_name), sizeof(disp_name));
                    }
                } else {
                    icon = loader_menu_get_ext_icon(storage, full_path);
                    icon_dynamic = false;
                }
                furi_string_free(temp_name);

                if(!furi_string_empty(custom_str)) {
                    strlcpy(disp_name, furi_string_get_cstr(custom_str), sizeof(disp_name));
                }

                MenuAppList_push_back(
                    app->apps_list,
                    (MenuApp){strdup(disp_name), icon, strdup(full_path), icon_dynamic});
            }
        }
        file_stream_close(stream);
        stream_free(stream);

        size_t total_games = MenuAppList_size(app->apps_list);
        if(total_games == 0) {
            menu_add_item(
                app->primary_menu,
                "No Games Found",
                &A_Plugins_14,
                LoaderMenuIndexNoGames,
                loader_menu_noop_callback,
                NULL);
        } else {
            if(menu->selected_primary == LoaderMenuIndexApplications) {
                menu->selected_primary = 0;
            }

            uint32_t idx = 0;
            for
                M_EACH(menu_app, app->apps_list, MenuAppList_t) {
                    menu_add_item(
                        app->primary_menu,
                        menu_app->name,
                        menu_app->icon,
                        idx,
                        loader_menu_apps_callback,
                        app);
                    idx++;
                }

            menu_set_julve_nav_callbacks(
                app->primary_menu,
                loader_menu_select_random_callback,
                loader_menu_select_last_game_callback,
                app);
        }

        furi_string_free(custom_str);
        furi_string_free(line);
        furi_string_free(str);
        furi_record_close(RECORD_STORAGE);
        menu_set_selected_item(app->primary_menu, menu->selected_primary);
        return;
    }

    menu_add_item(
        app->primary_menu,
        LOADER_APPLICATIONS_NAME,
        &A_Plugins_14,
        LoaderMenuIndexApplications,
        loader_menu_applications_callback,
        NULL);

    Storage* storage = furi_record_open(RECORD_STORAGE);

    Stream* stream = file_stream_alloc(storage);
    FuriString* line = furi_string_alloc();
    uint32_t version;
    if(file_stream_open(stream, MAINMENU_APPS_PATH, FSAM_READ, FSOM_OPEN_EXISTING) &&
       stream_read_line(stream, line) &&
       sscanf(furi_string_get_cstr(line), "MenuAppList Version %lu", &version) == 1 &&
       version <= 1) {
        while(stream_read_line(stream, line)) {
            furi_string_trim(line);
            if(version == 0) {
                if(furi_string_equal(line, "RFID")) {
                    furi_string_set(line, "125 kHz RFID");
                } else if(furi_string_equal(line, "SubGHz")) {
                    furi_string_set(line, "Sub-GHz");
                } else if(furi_string_equal(line, "Xtreme") || furi_string_equal(line, "Momentum")) {
                    furi_string_set(line, "Julve CFW Settings");
                }
            }
            loader_menu_find_add_app(app, storage, line);
        }
    } else {
        for(size_t i = 0; i < FLIPPER_APPS_COUNT; i++) {
            loader_menu_add_app_entry(
                app, FLIPPER_APPS[i].name, FLIPPER_APPS[i].icon, NULL, false);
        }
        // Until count - 1 because last app is hardcoded below
        for(size_t i = 0; i < FLIPPER_EXTERNAL_APPS_COUNT - 1; i++) {
            loader_menu_add_app_entry(
                app, FLIPPER_EXTERNAL_APPS[i].name, FLIPPER_EXTERNAL_APPS[i].icon, NULL, false);
        }
    }
    furi_string_free(line);
    stream_free(stream);
    furi_record_close(RECORD_STORAGE);

    const FlipperExternalApplication* last =
        &FLIPPER_EXTERNAL_APPS[FLIPPER_EXTERNAL_APPS_COUNT - 1];
    menu_add_item(
        app->primary_menu,
        last->name,
        last->icon,
        LoaderMenuIndexLast,
        loader_menu_last_callback,
        NULL);
    menu_add_item(
        app->primary_menu,
        "Settings",
        &A_Settings_14,
        LoaderMenuIndexSettings,
        loader_menu_switch_to_settings,
        app);

    menu_set_selected_item(app->primary_menu, menu->selected_primary);
}

static void loader_menu_build_submenu(LoaderMenuApp* app, LoaderMenu* loader_menu) {
    for(size_t i = 0; i < FLIPPER_SETTINGS_APPS_COUNT; i++) {
        submenu_add_item_ex(
            app->settings_menu,
            FLIPPER_SETTINGS_APPS[i].name,
            i,
            loader_menu_settings_menu_callback,
            NULL);
    }
    submenu_set_selected_item(app->settings_menu, loader_menu->selected_setting);
}

static LoaderMenuApp* loader_menu_app_alloc(LoaderMenu* loader_menu) {
    LoaderMenuApp* app = malloc(sizeof(LoaderMenuApp));
    app->loader_menu = loader_menu;

    // Primary menu
    if(!app->loader_menu->settings_only) {
        app->primary_menu = menu_alloc();
        loader_menu_build_menu(app, loader_menu);
    }

    // Settings menu
    app->settings_menu = submenu_alloc();
    loader_menu_build_submenu(app, loader_menu);

    View* view = app->loader_menu->current_view == LoaderMenuViewSettings ?
                     submenu_get_view(app->settings_menu) :
                     menu_get_view(app->primary_menu);
    view_holder_set_view(app->loader_menu->loader->view_holder, view);
    view_holder_set_back_callback(app->loader_menu->loader->view_holder, loader_menu_back, app);

    return app;
}

static void loader_menu_app_free(LoaderMenuApp* app) {
    view_holder_set_back_callback(app->loader_menu->loader->view_holder, NULL, NULL);
    view_holder_set_view(
        app->loader_menu->loader->view_holder,
        loading_get_view(app->loader_menu->loader->loading));

    if(!app->loader_menu->settings_only) {
        app->loader_menu->selected_primary = menu_get_selected_item(app->primary_menu);
        menu_free(app->primary_menu);
        for
            M_EACH(menu_app, app->apps_list, MenuAppList_t) {
                // Path only set for FAPs, if unset then name and
                // icon point to flash and must not be freed
                if(menu_app->path) {
                    free((void*)menu_app->name);
                    if(menu_app->icon_dynamic && menu_app->icon) {
                        free((void*)menu_app->icon->frames[0]);
                        free((void*)menu_app->icon->frames);
                        free((void*)menu_app->icon);
                    }
                    free((void*)menu_app->path);
                }
            }
        MenuAppList_clear(app->apps_list);
    }
    app->loader_menu->selected_setting = app->loader_menu->current_view == LoaderMenuViewSettings ?
                                             submenu_get_selected_item(app->settings_menu) :
                                             0;
    submenu_free(app->settings_menu);

    free(app);
}

static int32_t loader_menu_thread(void* p) {
    LoaderMenu* loader_menu = p;
    furi_assert(loader_menu);

    LoaderMenuApp* app = loader_menu_app_alloc(loader_menu);

    furi_thread_flags_wait(0, FuriFlagWaitAll, FuriWaitForever);

    loader_menu_app_free(app);

    return 0;
}
