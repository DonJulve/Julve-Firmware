#include "../julve_app.h"

enum VarItemListIndex {
    VarItemListIndexInterface,
    VarItemListIndexProtocols,
    VarItemListIndexMisc,
    VarItemListIndexProfile,
};

void julve_app_scene_start_var_item_list_callback(void* context, uint32_t index) {
    JulveApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

static void julve_app_scene_start_profile_changed(VariableItem* item) {
    JulveApp* app = variable_item_get_context(item);
    bool arcade = variable_item_get_current_value_index(item) == 1;
    app->target_arcade_mode = arcade;
    app->switch_profile = (arcade != app->initial_arcade_mode);
    app->require_reboot = app->switch_profile;
    variable_item_set_current_value_text(item, arcade ? "Arcade" : "Normal");
}

void julve_app_scene_start_on_enter(void* context) {
    JulveApp* app = context;
    VariableItemList* var_item_list = app->var_item_list;
    VariableItem* item;

    item = variable_item_list_add(var_item_list, "Interface", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    item = variable_item_list_add(var_item_list, "Protocols", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    item = variable_item_list_add(var_item_list, "Misc", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    item = variable_item_list_add(
        var_item_list, "CFW Profile", 2, julve_app_scene_start_profile_changed, app);
    variable_item_set_current_value_index(item, app->target_arcade_mode ? 1 : 0);
    variable_item_set_current_value_text(item, app->target_arcade_mode ? "Arcade" : "Normal");

    variable_item_list_set_header(var_item_list, furi_string_get_cstr(app->version_tag));

    variable_item_list_set_enter_callback(
        var_item_list, julve_app_scene_start_var_item_list_callback, app);

    variable_item_list_set_selected_item(
        var_item_list, scene_manager_get_scene_state(app->scene_manager, JulveAppSceneStart));

    view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewVarItemList);
}

bool julve_app_scene_start_on_event(void* context, SceneManagerEvent event) {
    JulveApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        scene_manager_set_scene_state(app->scene_manager, JulveAppSceneStart, event.event);
        consumed = true;
        switch(event.event) {
        case VarItemListIndexInterface:
            scene_manager_set_scene_state(app->scene_manager, JulveAppSceneInterface, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneInterface);
            break;
        case VarItemListIndexProtocols:
            scene_manager_set_scene_state(app->scene_manager, JulveAppSceneProtocols, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneProtocols);
            break;
        case VarItemListIndexMisc:
            scene_manager_set_scene_state(app->scene_manager, JulveAppSceneMisc, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneMisc);
            break;
        case VarItemListIndexProfile:
            break;
        default:
            break;
        }
    }

    return consumed;
}

void julve_app_scene_start_on_exit(void* context) {
    JulveApp* app = context;
    variable_item_list_reset(app->var_item_list);
}
