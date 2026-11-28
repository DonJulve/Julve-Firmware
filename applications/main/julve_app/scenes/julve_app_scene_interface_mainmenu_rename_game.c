#include "../julve_app.h"

enum {
    TextInputResultOk = 1,
};

static void julve_app_scene_interface_mainmenu_rename_game_text_cb(void* context) {
    JulveApp* app = context;
    julve_app_games_set_selected_name(app, app->game_rename_buf);
    view_dispatcher_send_custom_event(app->view_dispatcher, TextInputResultOk);
}

static bool julve_app_scene_interface_mainmenu_rename_game_validator(
    const char* text,
    FuriString* error,
    void* context) {
    UNUSED(context);
    if(strchr(text, '|') != NULL) {
        furi_string_printf(error, "Cannot use '|'\ncharacter!");
        return false;
    }
    return true;
}

void julve_app_scene_interface_mainmenu_rename_game_on_enter(void* context) {
    JulveApp* app = context;
    TextInput* text_input = app->text_input;

    memset(app->game_rename_buf, 0, sizeof(app->game_rename_buf));
    julve_app_games_get_selected_name(app, app->game_rename_buf, sizeof(app->game_rename_buf));

    text_input_set_header_text(text_input, "Name (empty = default)");
    text_input_set_validator(
        text_input, julve_app_scene_interface_mainmenu_rename_game_validator, NULL);
    text_input_set_minimum_length(text_input, 0);
    text_input_set_result_callback(
        text_input,
        julve_app_scene_interface_mainmenu_rename_game_text_cb,
        app,
        app->game_rename_buf,
        sizeof(app->game_rename_buf),
        false);

    view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewTextInput);
}

bool julve_app_scene_interface_mainmenu_rename_game_on_event(
    void* context,
    SceneManagerEvent event) {
    JulveApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom && event.event == TextInputResultOk) {
        scene_manager_previous_scene(app->scene_manager);
        consumed = true;
    }

    return consumed;
}

void julve_app_scene_interface_mainmenu_rename_game_on_exit(void* context) {
    JulveApp* app = context;
    text_input_reset(app->text_input);
}
