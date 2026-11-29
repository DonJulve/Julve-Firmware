#include "../julve_app.h"

#define JULVE_BACKUP_DIR         EXT_PATH("julve_backup")
#define JULVE_BACKUP_PROF_DIR    EXT_PATH("julve_backup/profiles")
#define JULVE_BACKUP_NORMAL_DIR  EXT_PATH("julve_backup/profiles/normal")
#define JULVE_BACKUP_ARCADE_DIR  EXT_PATH("julve_backup/profiles/arcade")
#define JULVE_PROFILES_DIR       EXT_PATH("julve_profiles")
#define JULVE_PROFILE_NORMAL_DIR EXT_PATH("julve_profiles/normal")
#define JULVE_PROFILE_ARCADE_DIR EXT_PATH("julve_profiles/arcade")

typedef struct {
    const char* sys_path;
    const char* bak_name;
    const char* alt_bak_name;
    const char* mkdir_path;
} JulveBackupEntry;

static const JulveBackupEntry backup_entries[] = {
    {MOMENTUM_SETTINGS_PATH, "julve_settings.txt", "momentum_settings.txt", NULL},
    {INT_PATH(".desktop.settings"), "desktop_settings", NULL, NULL},
    {INT_PATH(".desktop_keybinds.txt"), "desktop_keybinds.txt", NULL, NULL},
    {INT_PATH(".notification.settings"), "notification_settings", NULL, NULL},
    {INT_PATH(".power.settings"), "power_settings", NULL, NULL},
    {INT_PATH(".rgb_backlight.settings"), "rgb_backlight_settings", NULL, NULL},
    {MAINMENU_APPS_PATH, "mainmenu_apps.txt", NULL, NULL},
    {EXT_PATH("apps/Games/games_menu.txt"), "games_menu.txt", NULL, EXT_PATH("apps/Games")},
    {EXT_PATH("favorites.txt"), "favorites.txt", NULL, NULL},
    {EXT_PATH("subghz/assets/setting_user"),
     "subghz_setting_user.txt",
     NULL,
     EXT_PATH("subghz/assets")},
    {EXT_PATH("subghz/assets/extend_range.txt"),
     "subghz_extend_range.txt",
     NULL,
     EXT_PATH("subghz/assets")},
};

enum {
    SubmenuIndexBackupNow = 0,
    SubmenuIndexRestoreBackup = 1,
};

enum {
    BackupEventResultBase = 100,
};

typedef enum {
    BackupUiSubmenu,
    BackupUiConfirmRestore,
    BackupUiNotice,
} BackupUiState;

static BackupUiState backup_ui_state = BackupUiSubmenu;

static void julve_app_scene_misc_backup_submenu_cb(void* context, uint32_t index) {
    JulveApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

static void julve_app_scene_misc_backup_dialog_cb(DialogExResult result, void* context) {
    JulveApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, BackupEventResultBase + result);
}

static void
    julve_app_scene_misc_backup_show_notice(JulveApp* app, const char* header, const char* text) {
    backup_ui_state = BackupUiNotice;
    DialogEx* dialog_ex = app->dialog_ex;
    dialog_ex_reset(dialog_ex);
    dialog_ex_set_header(dialog_ex, header, 64, 10, AlignCenter, AlignCenter);
    dialog_ex_set_text(dialog_ex, text, 64, 32, AlignCenter, AlignCenter);
    dialog_ex_set_center_button_text(dialog_ex, "OK");
    dialog_ex_set_context(dialog_ex, app);
    dialog_ex_set_result_callback(dialog_ex, julve_app_scene_misc_backup_dialog_cb);
    view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewDialogEx);
}

static uint32_t backup_copy_dir_files(Storage* storage, const char* src_dir, const char* dst_dir) {
    if(!storage_dir_exists(storage, src_dir)) return 0;

    uint32_t count = 0;
    FileInfo* info = malloc(sizeof(FileInfo));
    char* name = malloc(256);
    FuriString* src = furi_string_alloc();
    FuriString* dst = furi_string_alloc();
    File* dir = storage_file_alloc(storage);

    if(info && name && storage_dir_open(dir, src_dir)) {
        storage_simply_mkdir(storage, dst_dir);
        while(storage_dir_read(dir, info, name, 256)) {
            if(name[0] == '.' || file_info_is_dir(info)) continue;
            furi_string_printf(src, "%s/%s", src_dir, name);
            furi_string_printf(dst, "%s/%s", dst_dir, name);
            storage_common_remove(storage, furi_string_get_cstr(dst));
            if(storage_common_copy(
                   storage, furi_string_get_cstr(src), furi_string_get_cstr(dst)) == FSE_OK) {
                count++;
            }
        }
    }

    storage_dir_close(dir);
    storage_file_free(dir);
    furi_string_free(dst);
    furi_string_free(src);
    free(name);
    free(info);
    return count;
}

static uint32_t julve_app_scene_misc_backup_run_backup(JulveApp* app) {
    storage_simply_mkdir(app->storage, JULVE_BACKUP_DIR);
    FuriString* dst = furi_string_alloc();
    uint32_t copied = 0;

    for(size_t i = 0; i < COUNT_OF(backup_entries); i++) {
        if(!storage_file_exists(app->storage, backup_entries[i].sys_path)) continue;
        furi_string_printf(dst, "%s/%s", JULVE_BACKUP_DIR, backup_entries[i].bak_name);
        storage_common_remove(app->storage, furi_string_get_cstr(dst));
        if(storage_common_copy(
               app->storage, backup_entries[i].sys_path, furi_string_get_cstr(dst)) == FSE_OK) {
            copied++;
        }
    }

    if(storage_dir_exists(app->storage, JULVE_PROFILES_DIR)) {
        storage_simply_mkdir(app->storage, JULVE_BACKUP_PROF_DIR);
        copied +=
            backup_copy_dir_files(app->storage, JULVE_PROFILE_NORMAL_DIR, JULVE_BACKUP_NORMAL_DIR);
        copied +=
            backup_copy_dir_files(app->storage, JULVE_PROFILE_ARCADE_DIR, JULVE_BACKUP_ARCADE_DIR);
    }

    furi_string_free(dst);
    return copied;
}

static uint32_t julve_app_scene_misc_backup_run_restore(JulveApp* app) {
    FuriString* src = furi_string_alloc();
    uint32_t restored = 0;

    for(size_t i = 0; i < COUNT_OF(backup_entries); i++) {
        furi_string_printf(src, "%s/%s", JULVE_BACKUP_DIR, backup_entries[i].bak_name);
        if(!storage_file_exists(app->storage, furi_string_get_cstr(src))) {
            if(backup_entries[i].alt_bak_name) {
                furi_string_printf(src, "%s/%s", JULVE_BACKUP_DIR, backup_entries[i].alt_bak_name);
            }
            if(!storage_file_exists(app->storage, furi_string_get_cstr(src))) continue;
        }
        if(backup_entries[i].mkdir_path) {
            if(strcmp(backup_entries[i].mkdir_path, EXT_PATH("subghz/assets")) == 0) {
                storage_simply_mkdir(app->storage, EXT_PATH("subghz"));
            } else if(strcmp(backup_entries[i].mkdir_path, EXT_PATH("apps/Games")) == 0) {
                storage_simply_mkdir(app->storage, EXT_PATH("apps"));
            }
            storage_simply_mkdir(app->storage, backup_entries[i].mkdir_path);
        }
        storage_common_remove(app->storage, backup_entries[i].sys_path);
        if(storage_common_copy(
               app->storage, furi_string_get_cstr(src), backup_entries[i].sys_path) == FSE_OK) {
            restored++;
        }
    }

    if(storage_dir_exists(app->storage, JULVE_BACKUP_PROF_DIR)) {
        storage_simply_mkdir(app->storage, JULVE_PROFILES_DIR);
        restored +=
            backup_copy_dir_files(app->storage, JULVE_BACKUP_NORMAL_DIR, JULVE_PROFILE_NORMAL_DIR);
        restored +=
            backup_copy_dir_files(app->storage, JULVE_BACKUP_ARCADE_DIR, JULVE_PROFILE_ARCADE_DIR);
    }

    furi_string_free(src);
    return restored;
}

void julve_app_scene_misc_backup_on_enter(void* context) {
    JulveApp* app = context;
    Submenu* submenu = app->submenu;
    backup_ui_state = BackupUiSubmenu;

    submenu_add_item(
        submenu,
        "Backup CFW Config",
        SubmenuIndexBackupNow,
        julve_app_scene_misc_backup_submenu_cb,
        app);
    submenu_add_item(
        submenu,
        "Restore CFW Config",
        SubmenuIndexRestoreBackup,
        julve_app_scene_misc_backup_submenu_cb,
        app);

    submenu_set_header(submenu, "CFW Backup (/ext/julve_backup)");
    view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewSubmenu);
}

bool julve_app_scene_misc_backup_on_event(void* context, SceneManagerEvent event) {
    JulveApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        consumed = true;
        if(backup_ui_state == BackupUiSubmenu) {
            if(event.event == SubmenuIndexBackupNow) {
                uint32_t copied = julve_app_scene_misc_backup_run_backup(app);
                char msg[64];
                snprintf(
                    msg,
                    sizeof(msg),
                    "Saved %lu files & profiles\nto /ext/julve_backup/",
                    (unsigned long)copied);
                julve_app_scene_misc_backup_show_notice(app, "Backup Complete", msg);
            } else if(event.event == SubmenuIndexRestoreBackup) {
                backup_ui_state = BackupUiConfirmRestore;
                DialogEx* dialog_ex = app->dialog_ex;
                dialog_ex_reset(dialog_ex);
                dialog_ex_set_header(
                    dialog_ex, "Restore Backup?", 64, 10, AlignCenter, AlignCenter);
                dialog_ex_set_text(
                    dialog_ex,
                    "Overwrites settings & profiles\nfrom /ext/julve_backup/",
                    64,
                    32,
                    AlignCenter,
                    AlignCenter);
                dialog_ex_set_left_button_text(dialog_ex, "Cancel");
                dialog_ex_set_right_button_text(dialog_ex, "Restore");
                dialog_ex_set_context(dialog_ex, app);
                dialog_ex_set_result_callback(dialog_ex, julve_app_scene_misc_backup_dialog_cb);
                view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewDialogEx);
            }
        } else if(backup_ui_state == BackupUiConfirmRestore) {
            DialogExResult res = (DialogExResult)(event.event - BackupEventResultBase);
            if(res == DialogExResultRight) {
                uint32_t restored = julve_app_scene_misc_backup_run_restore(app);
                if(restored > 0) {
                    app->save_mainmenu_apps = false;
                    app->save_desktop = false;
                    app->save_subghz_freqs = false;
                    app->save_subghz = false;
                    app->save_name = false;
                    app->save_xp = false;
                    app->save_angry = false;
                    app->save_dolphin = false;
                    app->save_backlight = false;
                    app->save_settings = false;
                    app->switch_profile = false;
                    app->require_reboot = true;
                    julve_app_apply(app);
                } else {
                    julve_app_scene_misc_backup_show_notice(
                        app, "Restore Failed", "No backup found in\n/ext/julve_backup/");
                }
            } else {
                backup_ui_state = BackupUiSubmenu;
                view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewSubmenu);
            }
        } else if(backup_ui_state == BackupUiNotice) {
            backup_ui_state = BackupUiSubmenu;
            view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewSubmenu);
        }
    } else if(event.type == SceneManagerEventTypeBack) {
        if(backup_ui_state != BackupUiSubmenu) {
            backup_ui_state = BackupUiSubmenu;
            view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewSubmenu);
            consumed = true;
        }
    }

    return consumed;
}

void julve_app_scene_misc_backup_on_exit(void* context) {
    JulveApp* app = context;
    submenu_reset(app->submenu);
    dialog_ex_reset(app->dialog_ex);
}
