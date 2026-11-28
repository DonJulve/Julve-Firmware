#include "../julve_app.h"

enum VarItemListIndex {
    VarItemListIndexScreen,
    VarItemListIndexDolphin,
    VarItemListIndexSpoof,
    VarItemListIndexVgm,
    VarItemListIndexShowMomentumIntro,
    VarItemListIndexBootChime,
    VarItemListIndexArcadeTimer,
    VarItemListIndexKidMode,
    VarItemListIndexSystemPulse,
    VarItemListIndexBackup,
};

static const char* const arcade_timer_names[] = {
    "OFF",
    "5m",
    "10m",
    "15m",
    "30m",
    "60m",
};
static const uint32_t arcade_timer_values[] = {0, 5, 10, 15, 30, 60};

void julve_app_scene_misc_var_item_list_callback(void* context, uint32_t index) {
    JulveApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

static void julve_app_scene_misc_boot_chime_changed(VariableItem* item) {
    JulveApp* app = variable_item_get_context(item);
    bool value = variable_item_get_current_value_index(item);
    variable_item_set_current_value_text(item, value ? "ON" : "OFF");
    momentum_settings.boot_chime = value;
    app->save_settings = true;
}

static void julve_app_scene_misc_arcade_timer_changed(VariableItem* item) {
    JulveApp* app = variable_item_get_context(item);
    uint8_t index = variable_item_get_current_value_index(item);
    variable_item_set_current_value_text(item, arcade_timer_names[index]);
    momentum_settings.arcade_timer_min = arcade_timer_values[index];
    app->save_settings = true;
}

static void julve_app_scene_misc_kid_mode_changed(VariableItem* item) {
    JulveApp* app = variable_item_get_context(item);
    bool value = variable_item_get_current_value_index(item);
    if(value) {
        uint8_t pin_len = furi_hal_rtc_get_register(FuriHalRtcRegisterPinValue) >> 28;
        if(pin_len < 4 || pin_len > 10) {
            variable_item_set_current_value_index(item, 0);
            variable_item_set_current_value_text(item, "OFF");
            app->kid_pin_setup = true;
            scene_manager_set_scene_state(
                app->scene_manager, JulveAppSceneMisc, VarItemListIndexKidMode);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneKidPin);
            return;
        }
    }
    variable_item_set_current_value_text(item, value ? "ON" : "OFF");
    momentum_settings.kid_mode = value;
    app->save_settings = true;
    app->require_reboot = true;
}

void julve_app_scene_misc_on_enter(void* context) {
    JulveApp* app = context;
    VariableItemList* var_item_list = app->var_item_list;
    VariableItem* item;

    item = variable_item_list_add(var_item_list, "Screen", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    item = variable_item_list_add(var_item_list, "Dolphin", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    item = variable_item_list_add(var_item_list, "Spoofing Options", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    item = variable_item_list_add(var_item_list, "VGM Options", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    variable_item_list_add(var_item_list, "Show Julve Intro", 0, NULL, app);

    item = variable_item_list_add(
        var_item_list, "Boot Chime & LED", 2, julve_app_scene_misc_boot_chime_changed, app);
    variable_item_set_current_value_index(item, momentum_settings.boot_chime);
    variable_item_set_current_value_text(item, momentum_settings.boot_chime ? "ON" : "OFF");

    item = variable_item_list_add(
        var_item_list,
        "Arcade Play Timer",
        COUNT_OF(arcade_timer_values),
        julve_app_scene_misc_arcade_timer_changed,
        app);
    uint8_t timer_idx = value_index_uint32(
        momentum_settings.arcade_timer_min, arcade_timer_values, COUNT_OF(arcade_timer_values));
    variable_item_set_current_value_index(item, timer_idx);
    variable_item_set_current_value_text(item, arcade_timer_names[timer_idx]);

    item = variable_item_list_add(
        var_item_list, "Kid / Guest Mode", 2, julve_app_scene_misc_kid_mode_changed, app);
    variable_item_set_current_value_index(item, momentum_settings.kid_mode);
    variable_item_set_current_value_text(item, momentum_settings.kid_mode ? "ON" : "OFF");

    item = variable_item_list_add(var_item_list, "System Pulse", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    item = variable_item_list_add(var_item_list, "CFW Backup / Restore", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    variable_item_list_set_enter_callback(
        var_item_list, julve_app_scene_misc_var_item_list_callback, app);

    variable_item_list_set_selected_item(
        var_item_list, scene_manager_get_scene_state(app->scene_manager, JulveAppSceneMisc));

    view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewVarItemList);
}

bool julve_app_scene_misc_on_event(void* context, SceneManagerEvent event) {
    JulveApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        scene_manager_set_scene_state(app->scene_manager, JulveAppSceneMisc, event.event);
        consumed = true;
        switch(event.event) {
        case VarItemListIndexScreen:
            scene_manager_set_scene_state(app->scene_manager, JulveAppSceneMiscScreen, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneMiscScreen);
            break;
        case VarItemListIndexDolphin:
            scene_manager_set_scene_state(app->scene_manager, JulveAppSceneMiscDolphin, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneMiscDolphin);
            break;
        case VarItemListIndexSpoof:
            scene_manager_set_scene_state(app->scene_manager, JulveAppSceneMiscSpoof, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneMiscSpoof);
            break;
        case VarItemListIndexVgm:
            scene_manager_set_scene_state(app->scene_manager, JulveAppSceneMiscVgm, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneMiscVgm);
            break;
        case VarItemListIndexShowMomentumIntro: {
            for(int i = 0; i < 10; i++) {
                if(storage_common_copy(
                       app->storage, EXT_PATH("dolphin/firstboot.bin"), SLIDESHOW_FS_PATH)) {
                    app->show_slideshow = true;
                    julve_app_apply(app);
                    break;
                }
            }
            break;
        }
        case VarItemListIndexKidMode: {
            if(!momentum_settings.kid_mode) {
                uint8_t pin_len = furi_hal_rtc_get_register(FuriHalRtcRegisterPinValue) >> 28;
                if(pin_len < 4 || pin_len > 10) {
                    app->kid_pin_setup = true;
                    scene_manager_next_scene(app->scene_manager, JulveAppSceneKidPin);
                }
            }
            break;
        }
        case VarItemListIndexSystemPulse:
            scene_manager_next_scene(app->scene_manager, JulveAppSceneMiscSystemPulse);
            break;
        case VarItemListIndexBackup:
            scene_manager_next_scene(app->scene_manager, JulveAppSceneMiscBackup);
            break;
        default:
            break;
        }
    }

    return consumed;
}

void julve_app_scene_misc_on_exit(void* context) {
    JulveApp* app = context;
    variable_item_list_reset(app->var_item_list);
}
