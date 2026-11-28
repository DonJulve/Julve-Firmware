#include "../julve_app.h"

enum VarItemListIndex {
    VarItemListIndexGraphics,
    VarItemListIndexMainmenu,
    VarItemListIndexLockscreen,
    VarItemListIndexStatusbar,
    VarItemListIndexFileBrowser,
    VarItemListIndexGeneral,
};

void julve_app_scene_interface_var_item_list_callback(void* context, uint32_t index) {
    JulveApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

void julve_app_scene_interface_on_enter(void* context) {
    JulveApp* app = context;
    VariableItemList* var_item_list = app->var_item_list;
    VariableItem* item;

    item = variable_item_list_add(var_item_list, "Graphics", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    item = variable_item_list_add(var_item_list, "Mainmenu", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    item = variable_item_list_add(var_item_list, "Lockscreen", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    item = variable_item_list_add(var_item_list, "Statusbar", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    item = variable_item_list_add(var_item_list, "File Browser", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    item = variable_item_list_add(var_item_list, "General", 0, NULL, app);
    variable_item_set_current_value_text(item, ">");

    variable_item_list_set_enter_callback(
        var_item_list, julve_app_scene_interface_var_item_list_callback, app);

    variable_item_list_set_selected_item(
        var_item_list,
        scene_manager_get_scene_state(app->scene_manager, JulveAppSceneInterface));

    view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewVarItemList);
}

bool julve_app_scene_interface_on_event(void* context, SceneManagerEvent event) {
    JulveApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        scene_manager_set_scene_state(app->scene_manager, JulveAppSceneInterface, event.event);
        consumed = true;
        switch(event.event) {
        case VarItemListIndexGraphics:
            scene_manager_set_scene_state(
                app->scene_manager, JulveAppSceneInterfaceGraphics, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneInterfaceGraphics);
            break;
        case VarItemListIndexMainmenu:
            scene_manager_set_scene_state(
                app->scene_manager, JulveAppSceneInterfaceMainmenu, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneInterfaceMainmenu);
            break;
        case VarItemListIndexLockscreen:
            scene_manager_set_scene_state(
                app->scene_manager, JulveAppSceneInterfaceLockscreen, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneInterfaceLockscreen);
            break;
        case VarItemListIndexStatusbar:
            scene_manager_set_scene_state(
                app->scene_manager, JulveAppSceneInterfaceStatusbar, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneInterfaceStatusbar);
            break;
        case VarItemListIndexFileBrowser:
            scene_manager_set_scene_state(
                app->scene_manager, JulveAppSceneInterfaceFilebrowser, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneInterfaceFilebrowser);
            break;
        case VarItemListIndexGeneral:
            scene_manager_set_scene_state(app->scene_manager, JulveAppSceneInterfaceGeneral, 0);
            scene_manager_next_scene(app->scene_manager, JulveAppSceneInterfaceGeneral);
            break;
        default:
            break;
        }
    }

    return consumed;
}

void julve_app_scene_interface_on_exit(void* context) {
    JulveApp* app = context;
    variable_item_list_reset(app->var_item_list);
}
