#include "../julve_app.h"

static void julve_app_scene_interface_mainmenu_games_confirm_dialog_cb(
    DialogExResult result,
    void* context) {
    JulveApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, result);
}

void julve_app_scene_interface_mainmenu_games_confirm_on_enter(void* context) {
    JulveApp* app = context;
    DialogEx* dialog_ex = app->dialog_ex;

    if(app->games_confirm_action == 2) {
        dialog_ex_set_header(dialog_ex, "Delete All Games?", 64, 10, AlignCenter, AlignCenter);
        dialog_ex_set_text(
            dialog_ex, "Clears all entries in\ngames_menu.txt!", 64, 32, AlignCenter, AlignCenter);
        dialog_ex_set_left_button_text(dialog_ex, "Cancel");
        dialog_ex_set_right_button_text(dialog_ex, "Delete");
    } else {
        dialog_ex_set_header(dialog_ex, "Add All Games?", 64, 10, AlignCenter, AlignCenter);
        dialog_ex_set_text(
            dialog_ex,
            "Scans SD card and resets\ngames_menu.txt A-Z",
            64,
            32,
            AlignCenter,
            AlignCenter);
        dialog_ex_set_left_button_text(dialog_ex, "Cancel");
        dialog_ex_set_right_button_text(dialog_ex, "Add All");
    }

    dialog_ex_set_context(dialog_ex, app);
    dialog_ex_set_result_callback(
        dialog_ex, julve_app_scene_interface_mainmenu_games_confirm_dialog_cb);

    view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewDialogEx);
}

bool julve_app_scene_interface_mainmenu_games_confirm_on_event(
    void* context,
    SceneManagerEvent event) {
    JulveApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == DialogExResultRight) {
            if(app->games_confirm_action == 2) {
                julve_app_games_do_delete_all(app);
            } else {
                julve_app_games_do_add_all(app);
            }
            scene_manager_previous_scene(app->scene_manager);
            consumed = true;
        } else if(event.event == DialogExResultLeft) {
            scene_manager_previous_scene(app->scene_manager);
            consumed = true;
        }
    } else if(event.type == SceneManagerEventTypeBack) {
        scene_manager_previous_scene(app->scene_manager);
        consumed = true;
    }

    return consumed;
}

void julve_app_scene_interface_mainmenu_games_confirm_on_exit(void* context) {
    JulveApp* app = context;
    dialog_ex_reset(app->dialog_ex);
}
