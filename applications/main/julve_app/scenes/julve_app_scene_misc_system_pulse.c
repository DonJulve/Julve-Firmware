#include "../julve_app.h"
#include <furi_hal_power.h>

static void julve_app_scene_misc_system_pulse_render(JulveApp* app) {
    Widget* widget = app->widget;
    widget_reset(widget);

    widget_add_string_element(widget, 64, 2, AlignCenter, AlignTop, FontPrimary, "System Pulse");

    uint8_t bat_pct = furi_hal_power_get_pct();
    float v_bat = furi_hal_power_get_battery_voltage(FuriHalPowerICFuelGauge);
    uint32_t mv = (v_bat > 0.0f) ? (uint32_t)(v_bat * 1000.0f) : 0;
    float i_bat = furi_hal_power_get_battery_current(FuriHalPowerICFuelGauge);
    int32_t ma = (int32_t)(i_bat * 1000.0f);
    int32_t temp_c = (int32_t)furi_hal_power_get_battery_temperature(FuriHalPowerICFuelGauge);
    bool charging = furi_hal_power_is_charging();

    char line1[48];
    snprintf(
        line1,
        sizeof(line1),
        "Bat: %u%%  %lu.%02luV  %s",
        (unsigned int)bat_pct,
        (unsigned long)(mv / 1000),
        (unsigned long)((mv % 1000) / 10),
        charging ? "CHG" : "DIS");
    widget_add_string_element(widget, 4, 16, AlignLeft, AlignTop, FontSecondary, line1);

    char line2[48];
    snprintf(line2, sizeof(line2), "Cur: %ldmA   Temp: %ldC", (long)ma, (long)temp_c);
    widget_add_string_element(widget, 4, 27, AlignLeft, AlignTop, FontSecondary, line2);

    size_t heap_free_kb = memmgr_get_free_heap() / 1024;
    size_t heap_tot_kb = memmgr_get_total_heap() / 1024;
    uint64_t sd_total = 0;
    uint64_t sd_free = 0;
    bool sd_ok = (storage_common_fs_info(app->storage, "/ext", &sd_total, &sd_free) == FSE_OK);

    char line3[48];
    if(sd_ok) {
        uint32_t sd_free_mb = (uint32_t)(sd_free / (1024ULL * 1024ULL));
        snprintf(
            line3,
            sizeof(line3),
            "RAM: %u/%uK  SD: %luM",
            (unsigned int)heap_free_kb,
            (unsigned int)heap_tot_kb,
            (unsigned long)sd_free_mb);
    } else {
        snprintf(
            line3,
            sizeof(line3),
            "RAM: %u/%uK  SD: N/A",
            (unsigned int)heap_free_kb,
            (unsigned int)heap_tot_kb);
    }
    widget_add_string_element(widget, 4, 38, AlignLeft, AlignTop, FontSecondary, line3);

    uint32_t freq = furi_kernel_get_tick_frequency();
    uint32_t up_s = freq ? (furi_get_tick() / freq) : 0;
    const char* mode_str = "Normal";
    if(momentum_settings.kid_mode) {
        mode_str = "Kid";
    } else if(momentum_settings.cfw_arcade_mode) {
        mode_str = "Arcade";
    } else if(momentum_settings.game_menu_only) {
        mode_str = "Games";
    }

    char line4[48];
    snprintf(
        line4,
        sizeof(line4),
        "Up: %luh%02lum%02lus  [%s]",
        (unsigned long)(up_s / 3600),
        (unsigned long)((up_s % 3600) / 60),
        (unsigned long)(up_s % 60),
        mode_str);
    widget_add_string_element(widget, 4, 49, AlignLeft, AlignTop, FontSecondary, line4);
}

void julve_app_scene_misc_system_pulse_on_enter(void* context) {
    JulveApp* app = context;
    julve_app_scene_misc_system_pulse_render(app);
    view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewWidget);
}

bool julve_app_scene_misc_system_pulse_on_event(void* context, SceneManagerEvent event) {
    JulveApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeTick) {
        julve_app_scene_misc_system_pulse_render(app);
        consumed = true;
    }

    return consumed;
}

void julve_app_scene_misc_system_pulse_on_exit(void* context) {
    JulveApp* app = context;
    widget_reset(app->widget);
}
