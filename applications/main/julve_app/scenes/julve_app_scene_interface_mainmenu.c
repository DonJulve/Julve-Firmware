#include "../julve_app.h"

#define GAMES_MENU_FILE_PATH EXT_PATH("apps/Games/games_menu.txt")
#define GAMES_DIR_PATH       EXT_PATH("apps/Games")
#define GAME_FAV_PREFIX      "[*] "
#define GAME_FAV_PREFIX_LEN  4

ARRAY_DEF(GameList, char*)

static GameList_t games_list;
static size_t game_selected_index = 0;
static bool games_list_initialized = false;

static void games_menu_reset_list(void) {
    if(!games_list_initialized) {
        GameList_init(games_list);
        games_list_initialized = true;
        return;
    }
    for(size_t i = 0; i < GameList_size(games_list); i++) {
        char** entry = GameList_get(games_list, i);
        if(entry && *entry) {
            free(*entry);
            *entry = NULL;
        }
    }
    GameList_reset(games_list);
}

static void games_menu_free_list(void) {
    if(!games_list_initialized) return;
    for(size_t i = 0; i < GameList_size(games_list); i++) {
        char** entry = GameList_get(games_list, i);
        if(entry && *entry) {
            free(*entry);
            *entry = NULL;
        }
    }
    GameList_clear(games_list);
    games_list_initialized = false;
}

static void games_menu_save_list(Storage* storage) {
    if(!games_list_initialized || !storage) return;
    storage_simply_mkdir(storage, GAMES_DIR_PATH);
    Stream* stream = file_stream_alloc(storage);
    if(file_stream_open(stream, GAMES_MENU_FILE_PATH, FSAM_WRITE, FSOM_CREATE_ALWAYS)) {
        for(size_t i = 0; i < GameList_size(games_list); i++) {
            char** entry = GameList_get(games_list, i);
            if(entry && *entry) {
                stream_write_format(stream, "%s\n", *entry);
            }
        }
    }
    file_stream_close(stream);
    stream_free(stream);
}

static void games_menu_scan_dir(
    Storage* storage,
    const char* dir_path,
    const char* rel_prefix,
    uint8_t depth) {
    if(depth > 3 || !storage) return;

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
                    if(rel_prefix[0] != '\0') {
                        size_t len = strlen(rel_prefix) + strlen(name) + 2;
                        char* rel = malloc(len);
                        snprintf(rel, len, "%s/%s", rel_prefix, name);
                        GameList_push_back(games_list, rel);
                    } else {
                        GameList_push_back(games_list, strdup(name));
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

            games_menu_scan_dir(storage, next_dir, next_rel, depth + 1);
            free(next_rel);
            free(next_dir);
            free(subdirs[i]);
        }
        free(subdirs);
    }
}

static void games_menu_add_all_from_sd(Storage* storage) {
    games_menu_reset_list();

    if(storage) {
        games_menu_scan_dir(storage, GAMES_DIR_PATH, "", 0);
    }

    size_t count = GameList_size(games_list);
    for(size_t i = 0; i < count; i++) {
        for(size_t j = i + 1; j < count; j++) {
            char** a = GameList_get(games_list, i);
            char** b = GameList_get(games_list, j);
            if(a && *a && b && *b && strcasecmp(*a, *b) > 0) {
                char* tmp = *a;
                *a = *b;
                *b = tmp;
            }
        }
    }
    game_selected_index = 0;
    games_menu_save_list(storage);
}

static void games_menu_load_list(Storage* storage) {
    games_menu_reset_list();

    if(!storage) return;

    if(!storage_file_exists(storage, GAMES_MENU_FILE_PATH)) {
        games_menu_add_all_from_sd(storage);
        return;
    }

    Stream* stream = file_stream_alloc(storage);
    FuriString* line = furi_string_alloc();
    if(file_stream_open(stream, GAMES_MENU_FILE_PATH, FSAM_READ, FSOM_OPEN_EXISTING)) {
        while(stream_read_line(stream, line)) {
            furi_string_trim(line);
            if(furi_string_empty(line) || furi_string_start_with(line, "#")) continue;
            GameList_push_back(games_list, strdup(furi_string_get_cstr(line)));
        }
    }
    file_stream_close(stream);
    stream_free(stream);
    furi_string_free(line);

    size_t count = GameList_size(games_list);
    if(game_selected_index >= count) {
        game_selected_index = count ? count - 1 : 0;
    }
}

static void get_path_part(const char* raw, char* out, size_t out_len) {
    if(!raw) {
        if(out_len > 0) out[0] = '\0';
        return;
    }
    const char* sep = strchr(raw, '|');
    size_t len = sep ? (size_t)(sep - raw) : strlen(raw);
    if(len >= out_len) len = out_len - 1;
    memcpy(out, raw, len);
    out[len] = '\0';
}

static void get_auto_display_name(const char* raw, char* out, size_t out_len) {
    char path_part[160];
    get_path_part(raw, path_part, sizeof(path_part));
    const char* slash = strrchr(path_part, '/');
    const char* fn = slash ? slash + 1 : path_part;
    strlcpy(out, fn, out_len);
    char* ext = strrchr(out, '.');
    if(ext && strcasecmp(ext, ".fap") == 0) {
        *ext = '\0';
    }
    for(char* p = out; *p; p++) {
        if(*p == '_') *p = ' ';
    }
}

static void get_display_name(const char* raw, char* out, size_t out_len) {
    if(!raw) {
        if(out_len > 0) out[0] = '\0';
        return;
    }
    const char* sep = strchr(raw, '|');
    if(sep && sep[1] != '\0') {
        strlcpy(out, sep + 1, out_len);
        return;
    }
    get_auto_display_name(raw, out, out_len);
}

void julve_app_games_do_add_all(JulveApp* app) {
    games_menu_add_all_from_sd(app->storage);
    games_menu_free_list();
}

void julve_app_games_do_delete_all(JulveApp* app) {
    games_menu_reset_list();
    game_selected_index = 0;
    games_menu_save_list(app->storage);
    games_menu_free_list();
}

static bool is_entry_favorite(const char* raw) {
    char disp[64];
    get_display_name(raw, disp, sizeof(disp));
    return strncmp(disp, GAME_FAV_PREFIX, GAME_FAV_PREFIX_LEN) == 0;
}

bool julve_app_games_get_selected_name(JulveApp* app, char* out, size_t out_len) {
    games_menu_load_list(app->storage);
    size_t count = GameList_size(games_list);
    if(count == 0) {
        games_menu_free_list();
        return false;
    }
    if(game_selected_index >= count) game_selected_index = count - 1;
    char** entry = GameList_get(games_list, game_selected_index);
    if(entry && *entry) {
        char disp[64];
        get_display_name(*entry, disp, sizeof(disp));
        if(strncmp(disp, GAME_FAV_PREFIX, GAME_FAV_PREFIX_LEN) == 0) {
            strlcpy(out, disp + GAME_FAV_PREFIX_LEN, out_len);
        } else {
            strlcpy(out, disp, out_len);
        }
    }
    games_menu_free_list();
    return true;
}

void julve_app_games_set_selected_name(JulveApp* app, const char* custom_name) {
    games_menu_load_list(app->storage);
    size_t count = GameList_size(games_list);
    if(count > 0) {
        if(game_selected_index >= count) game_selected_index = count - 1;
        char** entry = GameList_get(games_list, game_selected_index);
        if(entry && *entry) {
            bool was_fav = is_entry_favorite(*entry);
            char path_part[160];
            char auto_disp[64];
            get_path_part(*entry, path_part, sizeof(path_part));
            get_auto_display_name(*entry, auto_disp, sizeof(auto_disp));
            free(*entry);

            const char* clean_name = custom_name ? custom_name : "";
            while(strncmp(clean_name, GAME_FAV_PREFIX, GAME_FAV_PREFIX_LEN) == 0) {
                clean_name += GAME_FAV_PREFIX_LEN;
            }

            if(clean_name[0] != '\0') {
                if(was_fav) {
                    size_t len = strlen(path_part) + GAME_FAV_PREFIX_LEN + strlen(clean_name) + 2;
                    *entry = malloc(len);
                    snprintf(*entry, len, "%s|%s%s", path_part, GAME_FAV_PREFIX, clean_name);
                } else if(strcmp(clean_name, auto_disp) == 0) {
                    *entry = strdup(path_part);
                } else {
                    size_t len = strlen(path_part) + strlen(clean_name) + 2;
                    *entry = malloc(len);
                    snprintf(*entry, len, "%s|%s", path_part, clean_name);
                }
            } else if(was_fav) {
                size_t len = strlen(path_part) + GAME_FAV_PREFIX_LEN + strlen(auto_disp) + 2;
                *entry = malloc(len);
                snprintf(*entry, len, "%s|%s%s", path_part, GAME_FAV_PREFIX, auto_disp);
            } else {
                *entry = strdup(path_part);
            }
            games_menu_save_list(app->storage);
        }
    }
    games_menu_free_list();
}

enum VarItemListIndex {
    VarItemListIndexMenuStyle,
    VarItemListIndexResetMenu,
    VarItemListIndexGamesOnlyMode,
    VarItemListIndexItem,
    VarItemListIndexAddItem,
    VarItemListIndexMoveItem,
    VarItemListIndexRemoveItem,
    VarItemListIndexGameItem,
    VarItemListIndexAddGame,
    VarItemListIndexRenameGame,
    VarItemListIndexFavoriteGame,
    VarItemListIndexMoveGame,
    VarItemListIndexRemoveGame,
    VarItemListIndexAddAllGames,
    VarItemListIndexDeleteAllGames,
};

void julve_app_scene_interface_mainmenu_var_item_list_callback(void* context, uint32_t index) {
    JulveApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

const char* const menu_style_names[MenuStyleCount] = {
    "List",
    "Wii",
    "DSi",
    "PS4",
    "Vertical",
    "C64",
    "Compact",
    "Julve Classic",
    "CoverFlow",
    "Julve",
};

static void julve_app_scene_interface_mainmenu_menu_style_changed(VariableItem* item) {
    JulveApp* app = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);
    variable_item_set_current_value_text(item, menu_style_names[index]);
    momentum_settings.menu_style = index;
    app->save_settings = true;
}

static void julve_app_scene_interface_mainmenu_game_menu_only_changed(VariableItem* item) {
    JulveApp* app = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);
    momentum_settings.game_menu_only = (index == 1);
    variable_item_set_current_value_text(item, momentum_settings.game_menu_only ? "ON" : "OFF");
    app->save_settings = true;
    app->require_reboot = true;
}

static void julve_app_scene_interface_mainmenu_game_item_changed(VariableItem* item) {
    if(!games_list_initialized) return;
    size_t count = GameList_size(games_list);
    if(count == 0) {
        game_selected_index = 0;
        variable_item_set_item_label(item, "Game");
        variable_item_set_current_value_text(item, "None");
        return;
    }

    game_selected_index = variable_item_get_current_value_index(item);
    if(game_selected_index >= count) game_selected_index = count - 1;
    char** entry = GameList_get(games_list, game_selected_index);
    char disp[64] = {0};
    if(entry && *entry) {
        get_display_name(*entry, disp, sizeof(disp));
    }
    variable_item_set_current_value_text(item, disp);
    char label[32];
    snprintf(
        label,
        sizeof(label),
        "Game  %u/%u",
        (unsigned int)(1 + game_selected_index),
        (unsigned int)count);
    variable_item_set_item_label(item, label);
}

static void julve_app_scene_interface_mainmenu_move_game_changed(VariableItem* item) {
    JulveApp* app = variable_item_get_context(item);
    if(games_list_initialized) {
        size_t size = GameList_size(games_list);
        uint8_t dir = variable_item_get_current_value_index(item);
        if(size >= 2) {
            if(game_selected_index >= size) game_selected_index = size - 1;
            if(dir == 2 && game_selected_index < size - 1) {
                // Right (mover adelante)
                GameList_swap_at(games_list, game_selected_index, game_selected_index + 1);
                game_selected_index++;
                games_menu_save_list(app->storage);
            } else if(dir == 0 && game_selected_index > 0) {
                // Left (mover atras)
                GameList_swap_at(games_list, game_selected_index, game_selected_index - 1);
                game_selected_index--;
                games_menu_save_list(app->storage);
            }
            view_dispatcher_send_custom_event(app->view_dispatcher, VarItemListIndexMoveGame);
        }
    }
    variable_item_set_current_value_index(item, 1);
}

static void julve_app_scene_interface_mainmenu_app_changed(VariableItem* item) {
    JulveApp* app = variable_item_get_context(item);
    size_t count = CharList_size(app->mainmenu_app_labels);
    if(count == 0) {
        app->mainmenu_app_index = 0;
        variable_item_set_item_label(item, "Item");
        variable_item_set_current_value_text(item, "None");
        return;
    }
    app->mainmenu_app_index = variable_item_get_current_value_index(item);
    if(app->mainmenu_app_index >= count) app->mainmenu_app_index = count - 1;
    variable_item_set_current_value_text(
        item, *CharList_get(app->mainmenu_app_labels, app->mainmenu_app_index));
    char label[32];
    snprintf(
        label,
        sizeof(label),
        "Item  %u/%u",
        (unsigned int)(1 + app->mainmenu_app_index),
        (unsigned int)count);
    variable_item_set_item_label(item, label);
}

static void julve_app_scene_interface_mainmenu_move_app_changed(VariableItem* item) {
    JulveApp* app = variable_item_get_context(item);
    uint8_t idx = app->mainmenu_app_index;
    size_t size = CharList_size(app->mainmenu_app_labels);
    uint8_t dir = variable_item_get_current_value_index(item);
    if(size >= 2) {
        if(dir == 2 && idx != size - 1) {
            // Right
            CharList_swap_at(app->mainmenu_app_labels, idx, idx + 1);
            CharList_swap_at(app->mainmenu_app_exes, idx, idx + 1);
            app->mainmenu_app_index++;
        } else if(dir == 0 && idx != 0) {
            // Left
            CharList_swap_at(app->mainmenu_app_labels, idx, idx - 1);
            CharList_swap_at(app->mainmenu_app_exes, idx, idx - 1);
            app->mainmenu_app_index--;
        }
        view_dispatcher_send_custom_event(app->view_dispatcher, VarItemListIndexMoveItem);
    }
    variable_item_set_current_value_index(item, 1);
}

static void update_game_item_widget(VariableItemList* var_item_list) {
    VariableItem* item = variable_item_list_get(var_item_list, VarItemListIndexGameItem);
    if(!item) return;

    size_t count = games_list_initialized ? GameList_size(games_list) : 0;
    uint8_t ui_count = count > 255 ? 255 : (uint8_t)count;
    variable_item_set_values_count(item, ui_count);
    if(count) {
        if(game_selected_index >= count) game_selected_index = count - 1;
        char** entry = GameList_get(games_list, game_selected_index);
        char disp[64] = {0};
        if(entry && *entry) {
            get_display_name(*entry, disp, sizeof(disp));
        }
        variable_item_set_current_value_text(item, disp);
        char label[32];
        snprintf(
            label,
            sizeof(label),
            "Game  %u/%u",
            (unsigned int)(1 + game_selected_index),
            (unsigned int)count);
        variable_item_set_item_label(item, label);
        variable_item_set_current_value_index(
            item, game_selected_index > 254 ? 254 : (uint8_t)game_selected_index);
    } else {
        game_selected_index = 0;
        variable_item_set_item_label(item, "Game");
        variable_item_set_current_value_text(item, "None");
        variable_item_set_current_value_index(item, 0);
    }

    VariableItem* move_item = variable_item_list_get(var_item_list, VarItemListIndexMoveGame);
    if(move_item) {
        variable_item_set_locked(move_item, count < 2, "Can't move\nwith less\nthan 2 games!");
    }
}

void julve_app_scene_interface_mainmenu_on_enter(void* context) {
    JulveApp* app = context;
    VariableItemList* var_item_list = app->var_item_list;
    VariableItem* item;

    games_menu_load_list(app->storage);

    item = variable_item_list_add(
        var_item_list,
        "Menu Style",
        MenuStyleCount,
        julve_app_scene_interface_mainmenu_menu_style_changed,
        app);
    variable_item_set_current_value_text(item, menu_style_names[momentum_settings.menu_style]);
    variable_item_set_current_value_index(item, momentum_settings.menu_style);

    variable_item_list_add(var_item_list, "Reset Menu", 0, NULL, app);

    item = variable_item_list_add(
        var_item_list,
        "Games Only Mode",
        2,
        julve_app_scene_interface_mainmenu_game_menu_only_changed,
        app);
    variable_item_set_current_value_text(item, momentum_settings.game_menu_only ? "ON" : "OFF");
    variable_item_set_current_value_index(item, momentum_settings.game_menu_only ? 1 : 0);

    // 1. Main Menu items management section (arriba)
    size_t count = CharList_size(app->mainmenu_app_labels);
    uint8_t ui_app_count = count > 255 ? 255 : (uint8_t)count;
    item = variable_item_list_add(
        var_item_list, "Item", ui_app_count, julve_app_scene_interface_mainmenu_app_changed, app);
    if(count) {
        app->mainmenu_app_index = CLAMP(app->mainmenu_app_index, count - 1, 0U);
        char label[32];
        snprintf(
            label,
            sizeof(label),
            "Item  %u/%u",
            (unsigned int)(1 + app->mainmenu_app_index),
            (unsigned int)count);
        variable_item_set_item_label(item, label);
        variable_item_set_current_value_text(
            item, *CharList_get(app->mainmenu_app_labels, app->mainmenu_app_index));
    } else {
        app->mainmenu_app_index = 0;
        variable_item_set_current_value_text(item, "None");
    }
    variable_item_set_current_value_index(item, app->mainmenu_app_index);

    variable_item_list_add(var_item_list, "Add Item", 0, NULL, app);

    item = variable_item_list_add(
        var_item_list, "Move Item", 3, julve_app_scene_interface_mainmenu_move_app_changed, app);
    variable_item_set_current_value_text(item, "");
    variable_item_set_current_value_index(item, 1);
    variable_item_set_locked(item, count < 2, "Can't move\nwith less\nthan 2 apps!");

    variable_item_list_add(var_item_list, "Remove Item", 0, NULL, app);

    // 2. Games Menu management section (abajo del todo)
    size_t game_count = games_list_initialized ? GameList_size(games_list) : 0;
    uint8_t ui_game_count = game_count > 255 ? 255 : (uint8_t)game_count;
    item = variable_item_list_add(
        var_item_list,
        "Game",
        ui_game_count,
        julve_app_scene_interface_mainmenu_game_item_changed,
        app);
    if(game_count) {
        if(game_selected_index >= game_count) game_selected_index = game_count - 1;
        char** entry = GameList_get(games_list, game_selected_index);
        char disp[64] = {0};
        if(entry && *entry) {
            get_display_name(*entry, disp, sizeof(disp));
        }
        variable_item_set_current_value_text(item, disp);
        char label[32];
        snprintf(
            label,
            sizeof(label),
            "Game  %u/%u",
            (unsigned int)(1 + game_selected_index),
            (unsigned int)game_count);
        variable_item_set_item_label(item, label);
        variable_item_set_current_value_index(
            item, game_selected_index > 254 ? 254 : (uint8_t)game_selected_index);
    } else {
        game_selected_index = 0;
        variable_item_set_current_value_text(item, "None");
        variable_item_set_current_value_index(item, 0);
    }

    variable_item_list_add(var_item_list, "Add Game", 0, NULL, app);
    variable_item_list_add(var_item_list, "Rename Game", 0, NULL, app);
    variable_item_list_add(var_item_list, "Toggle Favorite [*]", 0, NULL, app);

    item = variable_item_list_add(
        var_item_list, "Move Game", 3, julve_app_scene_interface_mainmenu_move_game_changed, app);
    variable_item_set_current_value_text(item, "");
    variable_item_set_current_value_index(item, 1);
    variable_item_set_locked(item, game_count < 2, "Can't move\nwith less\nthan 2 games!");

    variable_item_list_add(var_item_list, "Remove Game", 0, NULL, app);
    variable_item_list_add(var_item_list, "Add All Games (A-Z)", 0, NULL, app);
    variable_item_list_add(var_item_list, "Delete All Games", 0, NULL, app);

    variable_item_list_set_enter_callback(
        var_item_list, julve_app_scene_interface_mainmenu_var_item_list_callback, app);

    uint32_t prev_state =
        scene_manager_get_scene_state(app->scene_manager, JulveAppSceneInterfaceMainmenu);
    if(prev_state > VarItemListIndexDeleteAllGames) {
        prev_state = 0;
    }
    variable_item_list_set_selected_item(var_item_list, prev_state);

    view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewVarItemList);
}

bool julve_app_scene_interface_mainmenu_on_event(void* context, SceneManagerEvent event) {
    JulveApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        scene_manager_set_scene_state(
            app->scene_manager, JulveAppSceneInterfaceMainmenu, event.event);
        consumed = true;
        switch(event.event) {
        case VarItemListIndexMenuStyle:
            scene_manager_next_scene(app->scene_manager, JulveAppSceneInterfaceMainmenuStyle);
            break;
        case VarItemListIndexResetMenu:
            scene_manager_next_scene(app->scene_manager, JulveAppSceneInterfaceMainmenuReset);
            break;
        case VarItemListIndexGamesOnlyMode:
            // Handled by value-change callback (arrows)
            break;
        case VarItemListIndexItem:
            break;
        case VarItemListIndexAddItem:
            scene_manager_next_scene(app->scene_manager, JulveAppSceneInterfaceMainmenuAdd);
            break;
        case VarItemListIndexRemoveItem:
            if(!CharList_size(app->mainmenu_app_labels)) break;
            if(!CharList_size(app->mainmenu_app_exes)) break;
            free(*CharList_get(app->mainmenu_app_labels, app->mainmenu_app_index));
            free(*CharList_get(app->mainmenu_app_exes, app->mainmenu_app_index));
            CharList_remove_v(
                app->mainmenu_app_labels, app->mainmenu_app_index, app->mainmenu_app_index + 1);
            CharList_remove_v(
                app->mainmenu_app_exes, app->mainmenu_app_index, app->mainmenu_app_index + 1);
            /* fall through */
        case VarItemListIndexMoveItem: {
            app->save_mainmenu_apps = true;
            size_t count = CharList_size(app->mainmenu_app_labels);
            VariableItem* item = variable_item_list_get(app->var_item_list, VarItemListIndexItem);
            if(item) {
                if(count) {
                    app->mainmenu_app_index = CLAMP(app->mainmenu_app_index, count - 1, 0U);
                    char label[32];
                    snprintf(
                        label,
                        sizeof(label),
                        "Item  %u/%u",
                        (unsigned int)(1 + app->mainmenu_app_index),
                        (unsigned int)count);
                    variable_item_set_item_label(item, label);
                    variable_item_set_current_value_text(
                        item, *CharList_get(app->mainmenu_app_labels, app->mainmenu_app_index));
                } else {
                    app->mainmenu_app_index = 0;
                    variable_item_set_item_label(item, "Item");
                    variable_item_set_current_value_text(item, "None");
                }
                variable_item_set_current_value_index(item, app->mainmenu_app_index);
                variable_item_set_values_count(item, count > 255 ? 255 : (uint8_t)count);
            }
            break;
        }
        case VarItemListIndexGameItem:
            break;
        case VarItemListIndexAddGame: {
            DialogsFileBrowserOptions browser_options = {0};
            dialog_file_browser_set_basic_options(&browser_options, ".fap", &I_file_10px);
            browser_options.base_path = GAMES_DIR_PATH;
            browser_options.skip_assets = true;
            browser_options.hide_ext = false;

            FuriString* chosen_path = furi_string_alloc_set_str(GAMES_DIR_PATH);
            if(dialog_file_browser_show(app->dialogs, chosen_path, chosen_path, &browser_options)) {
                const char* full = furi_string_get_cstr(chosen_path);
                const char* prefix = GAMES_DIR_PATH "/";
                const char* entry_path = full;
                if(strncmp(full, prefix, strlen(prefix)) == 0) {
                    entry_path = full + strlen(prefix);
                }

                if(!games_list_initialized) {
                    GameList_init(games_list);
                    games_list_initialized = true;
                }

                // Check if already in list
                bool already_exists = false;
                char curr_path[160];
                for(size_t i = 0; i < GameList_size(games_list); i++) {
                    char** curr = GameList_get(games_list, i);
                    if(!curr || !*curr) continue;
                    get_path_part(*curr, curr_path, sizeof(curr_path));
                    if(strcasecmp(curr_path, entry_path) == 0) {
                        already_exists = true;
                        game_selected_index = i;
                        break;
                    }
                }

                if(!already_exists) {
                    GameList_push_back(games_list, strdup(entry_path));
                    game_selected_index = GameList_size(games_list) - 1;
                    games_menu_save_list(app->storage);
                }
                update_game_item_widget(app->var_item_list);
            }
            furi_string_free(chosen_path);
            break;
        }
        case VarItemListIndexRenameGame:
            if(games_list_initialized && GameList_size(games_list) > 0) {
                scene_manager_next_scene(
                    app->scene_manager, JulveAppSceneInterfaceMainmenuRenameGame);
            }
            break;
        case VarItemListIndexFavoriteGame:
            if(games_list_initialized && GameList_size(games_list) > 0) {
                size_t size = GameList_size(games_list);
                if(game_selected_index >= size) {
                    game_selected_index = size - 1;
                }
                char** entry = GameList_get(games_list, game_selected_index);
                if(entry && *entry) {
                    char path_part[160];
                    char disp[64];
                    char auto_disp[64];
                    get_path_part(*entry, path_part, sizeof(path_part));
                    get_display_name(*entry, disp, sizeof(disp));
                    get_auto_display_name(*entry, auto_disp, sizeof(auto_disp));
                    free(*entry);
                    if(strncmp(disp, GAME_FAV_PREFIX, GAME_FAV_PREFIX_LEN) == 0) {
                        const char* unfav = disp + GAME_FAV_PREFIX_LEN;
                        if(strcmp(unfav, auto_disp) == 0) {
                            *entry = strdup(path_part);
                        } else {
                            size_t len = strlen(path_part) + strlen(unfav) + 2;
                            *entry = malloc(len);
                            snprintf(*entry, len, "%s|%s", path_part, unfav);
                        }
                        while(game_selected_index + 1 < size &&
                              is_entry_favorite(*GameList_get(games_list, game_selected_index + 1))) {
                            GameList_swap_at(
                                games_list, game_selected_index, game_selected_index + 1);
                            game_selected_index++;
                        }
                    } else {
                        size_t len = strlen(path_part) + GAME_FAV_PREFIX_LEN + strlen(disp) + 2;
                        *entry = malloc(len);
                        snprintf(*entry, len, "%s|%s%s", path_part, GAME_FAV_PREFIX, disp);
                        while(game_selected_index > 0) {
                            GameList_swap_at(
                                games_list, game_selected_index, game_selected_index - 1);
                            game_selected_index--;
                        }
                    }
                    games_menu_save_list(app->storage);
                    update_game_item_widget(app->var_item_list);
                }
            }
            break;
        case VarItemListIndexMoveGame: {
            update_game_item_widget(app->var_item_list);
            break;
        }
        case VarItemListIndexRemoveGame:
            if(games_list_initialized && GameList_size(games_list) > 0) {
                if(game_selected_index >= GameList_size(games_list)) {
                    game_selected_index = GameList_size(games_list) - 1;
                }
                char** to_free = GameList_get(games_list, game_selected_index);
                if(to_free && *to_free) {
                    free(*to_free);
                }
                GameList_remove_v(games_list, game_selected_index, game_selected_index + 1);
                if(game_selected_index >= GameList_size(games_list)) {
                    game_selected_index =
                        GameList_size(games_list) ? GameList_size(games_list) - 1 : 0;
                }
                games_menu_save_list(app->storage);
                update_game_item_widget(app->var_item_list);
            }
            break;
        case VarItemListIndexAddAllGames:
            app->games_confirm_action = 1;
            scene_manager_next_scene(
                app->scene_manager, JulveAppSceneInterfaceMainmenuGamesConfirm);
            break;
        case VarItemListIndexDeleteAllGames:
            app->games_confirm_action = 2;
            scene_manager_next_scene(
                app->scene_manager, JulveAppSceneInterfaceMainmenuGamesConfirm);
            break;
        default:
            break;
        }
    }

    return consumed;
}

void julve_app_scene_interface_mainmenu_on_exit(void* context) {
    JulveApp* app = context;
    variable_item_list_reset(app->var_item_list);
    games_menu_free_list();
}
