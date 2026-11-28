#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_power.h>
#include <locale/locale.h>
#include <momentum/settings.h>

#include "../desktop_i.h"

static void desktop_screensaver_draw_callback(Canvas* canvas, void* model) {
    const uint8_t* step_ptr = model;
    uint8_t step = step_ptr ? *step_ptr : 0;

    canvas_set_color(canvas, ColorBlack);
    canvas_draw_box(canvas, 0, 0, 128, 64);
    canvas_set_color(canvas, ColorWhite);

    DateTime dt;
    furi_hal_rtc_get_datetime(&dt);
    uint8_t hour = dt.hour;
    if(locale_get_time_format() == LocaleTimeFormat12h) {
        if(hour > 12) hour -= 12;
        if(hour == 0) hour = momentum_settings.midnight_format_00 ? 0 : 12;
    }

    // Shift clock position gently every ~5s
    uint8_t pos = step / 10;
    int32_t ox = (int32_t)(pos % 3) * 3 - 3;
    int32_t oy = (int32_t)((pos / 3) % 2) * 3 - 1;

    char time_str[16];
    snprintf(time_str, sizeof(time_str), "%02u:%02u", hour, dt.minute);
    canvas_set_font(canvas, FontBigNumbers);
    canvas_draw_str_aligned(canvas, 64 + ox, 26 + oy, AlignCenter, AlignCenter, time_str);

    uint8_t bat = furi_hal_power_get_pct();
    char info_str[32];
    snprintf(
        info_str,
        sizeof(info_str),
        "%02u/%02u/%04u  %u%%",
        (unsigned int)dt.day,
        (unsigned int)dt.month,
        (unsigned int)dt.year,
        (unsigned int)bat);
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str_aligned(canvas, 64 + ox, 45 + oy, AlignCenter, AlignCenter, info_str);

    canvas_set_font(canvas, FontBatteryPercent);
    canvas_draw_str_aligned(canvas, 64, 60, AlignCenter, AlignBottom, "JULVE CFW");
}

static bool desktop_screensaver_input_callback(InputEvent* event, void* context) {
    Desktop* desktop = context;
    if(event->type == InputTypeShort || event->type == InputTypeLong) {
        desktop->last_activity_tick = furi_get_tick();
        view_dispatcher_send_custom_event(desktop->view_dispatcher, DesktopScreensaverEventExit);
    }
    return true;
}

void desktop_scene_screensaver_on_enter(void* context) {
    Desktop* desktop = context;
    view_set_context(desktop->screensaver_view, desktop);
    view_set_draw_callback(desktop->screensaver_view, desktop_screensaver_draw_callback);
    view_set_input_callback(desktop->screensaver_view, desktop_screensaver_input_callback);
    view_dispatcher_switch_to_view(desktop->view_dispatcher, DesktopViewIdScreensaver);
}

bool desktop_scene_screensaver_on_event(void* context, SceneManagerEvent event) {
    Desktop* desktop = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == DesktopScreensaverEventExit) {
            desktop->last_activity_tick = furi_get_tick();
            scene_manager_previous_scene(desktop->scene_manager);
            consumed = true;
        }
    } else if(event.type == SceneManagerEventTypeBack) {
        desktop->last_activity_tick = furi_get_tick();
        scene_manager_previous_scene(desktop->scene_manager);
        consumed = true;
    } else if(event.type == SceneManagerEventTypeTick) {
        with_view_model(
            desktop->screensaver_view,
            uint8_t* m,
            { (*m)++; },
            true);
        consumed = true;
    }

    return consumed;
}

void desktop_scene_screensaver_on_exit(void* context) {
    Desktop* desktop = context;
    view_set_input_callback(desktop->screensaver_view, NULL);
    view_set_draw_callback(desktop->screensaver_view, NULL);
}
