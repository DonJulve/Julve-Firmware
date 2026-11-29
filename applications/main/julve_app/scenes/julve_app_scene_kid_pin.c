#include "../julve_app.h"
#include <furi_hal_rtc.h>
#include <notification/notification_messages.h>

typedef struct {
    uint8_t digits[10];
    uint8_t first_digits[10];
    uint8_t length;
    uint8_t first_len;
    uint8_t setup_mode; // 0 = unlock, 1 = setup step 1, 2 = setup step 2 (confirm)
    uint8_t msg_state; // 0 = normal, 1 = wrong/mismatch, 2 = min 4 digits
} KidPinModel;

_Static_assert(sizeof(KidPinModel) <= 32, "KidPinModel exceeds allocated view model");

enum {
    KidPinEventUnlocked = 1,
    KidPinEventSetupComplete = 2,
};

static uint32_t pending_setup_pin_value = 0;

static uint32_t kid_pin_pack(const uint8_t* digits, uint8_t len) {
    uint32_t val = ((uint32_t)len) << 28;
    for(uint8_t i = 0; i < len && i < 10; i++) {
        val |= ((uint32_t)(digits[i] & 0x3U) << (i * 2));
    }
    return val;
}

static void julve_app_scene_kid_pin_draw_callback(Canvas* canvas, void* model) {
    const KidPinModel* m = model;

    canvas_clear(canvas);
    canvas_set_color(canvas, ColorBlack);

    canvas_set_font(canvas, FontPrimary);
    canvas_draw_icon(canvas, 14, 6, &I_Lock_7x8);

    const char* header = "Kid Mode Locked";
    const char* sub = "Enter PIN to unlock Settings";
    uint8_t slots = 4;

    if(m->setup_mode == 0) {
        uint8_t expected_len = furi_hal_rtc_get_register(FuriHalRtcRegisterPinValue) >> 28;
        slots = (expected_len >= 4 && expected_len <= 10) ? expected_len : 4;
        if(m->msg_state == 1) {
            sub = "Wrong PIN! Try again";
        }
    } else if(m->setup_mode == 1) {
        header = "Set Kid Mode PIN";
        if(m->msg_state == 1) {
            sub = "PINs did not match!";
        } else if(m->msg_state == 2) {
            sub = "Need at least 4 digits!";
        } else {
            sub = "D-Pad (4-10), OK: Next";
        }
        slots = m->length >= 4 ? m->length : 4;
    } else {
        header = "Confirm Kid PIN";
        sub = "Repeat your new PIN";
        slots = m->first_len;
    }

    canvas_draw_str_aligned(canvas, 68, 6, AlignCenter, AlignTop, header);
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str_aligned(canvas, 64, 22, AlignCenter, AlignTop, sub);

    int32_t spacing = (slots > 8) ? 10 : 11;
    int32_t total_w = (int32_t)(slots - 1) * spacing;
    int32_t start_x = 64 - total_w / 2;

    for(uint8_t i = 0; i < slots; i++) {
        int32_t x = start_x + (int32_t)i * spacing;
        if(i < m->length) {
            canvas_draw_icon(canvas, x - 3, 36, &I_Pin_star_7x7);
        } else {
            canvas_draw_line(canvas, x - 2, 41, x + 2, 41);
        }
    }

    const char* footer = (m->setup_mode == 1) ? "D-Pad: Pin  OK: Next  Back: Exit" :
                                                "D-Pad: PIN   Back: Exit";
    canvas_draw_str_aligned(canvas, 64, 58, AlignCenter, AlignBottom, footer);
}

static bool julve_app_scene_kid_pin_input_callback(InputEvent* event, void* context) {
    JulveApp* app = context;
    if(event->type != InputTypeShort) {
        return false;
    }

    if(event->key == InputKeyBack) {
        bool exit_scene = false;
        with_view_model(
            app->pin_view,
            KidPinModel * m,
            {
                if(m->setup_mode > 0 && m->length > 0) {
                    m->length--;
                    m->msg_state = 0;
                } else if(m->setup_mode == 2) {
                    m->setup_mode = 1;
                    m->length = 0;
                    m->msg_state = 0;
                } else {
                    exit_scene = true;
                }
            },
            true);
        return !exit_scene;
    }

    if(event->key == InputKeyOk) {
        bool handled = false;
        bool err = false;
        with_view_model(
            app->pin_view,
            KidPinModel * m,
            {
                if(m->setup_mode == 1) {
                    handled = true;
                    if(m->length >= 4) {
                        memcpy(m->first_digits, m->digits, m->length);
                        m->first_len = m->length;
                        m->length = 0;
                        m->setup_mode = 2;
                        m->msg_state = 0;
                    } else {
                        m->msg_state = 2;
                        err = true;
                    }
                }
            },
            true);
        if(err) {
            notification_message(app->notification, &sequence_error);
        }
        return handled;
    }

    if(event->key != InputKeyUp && event->key != InputKeyDown && event->key != InputKeyRight &&
       event->key != InputKeyLeft) {
        return false;
    }

    uint32_t stored = furi_hal_rtc_get_register(FuriHalRtcRegisterPinValue);
    bool unlocked = false;
    bool setup_done = false;
    bool wrong = false;

    with_view_model(
        app->pin_view,
        KidPinModel * m,
        {
            if(m->setup_mode == 0) {
                uint8_t expected_len = stored >> 28;
                if(expected_len < 4 || expected_len > 10) {
                    unlocked = true;
                } else {
                    if(m->length < expected_len && m->length < 10) {
                        m->digits[m->length++] = (uint8_t)event->key;
                        m->msg_state = 0;
                    }
                    if(m->length >= expected_len) {
                        if(kid_pin_pack(m->digits, m->length) == stored) {
                            unlocked = true;
                        } else {
                            m->length = 0;
                            m->msg_state = 1;
                            wrong = true;
                        }
                    }
                }
            } else if(m->setup_mode == 1) {
                if(m->length < 10) {
                    m->digits[m->length++] = (uint8_t)event->key;
                    m->msg_state = 0;
                }
            } else {
                if(m->length < m->first_len) {
                    m->digits[m->length++] = (uint8_t)event->key;
                    m->msg_state = 0;
                }
                if(m->length >= m->first_len) {
                    if(memcmp(m->digits, m->first_digits, m->first_len) == 0) {
                        pending_setup_pin_value = kid_pin_pack(m->first_digits, m->first_len);
                        setup_done = true;
                    } else {
                        m->setup_mode = 1;
                        m->length = 0;
                        m->first_len = 0;
                        m->msg_state = 1;
                        wrong = true;
                    }
                }
            }
        },
        true);

    if(unlocked) {
        furi_hal_rtc_set_pin_fails(0);
        view_dispatcher_send_custom_event(app->view_dispatcher, KidPinEventUnlocked);
    } else if(setup_done) {
        view_dispatcher_send_custom_event(app->view_dispatcher, KidPinEventSetupComplete);
    } else if(wrong) {
        if(!app->kid_pin_setup) {
            furi_hal_rtc_set_pin_fails(furi_hal_rtc_get_pin_fails() + 1);
        }
        notification_message(app->notification, &sequence_error);
    }

    return true;
}

void julve_app_scene_kid_pin_on_enter(void* context) {
    JulveApp* app = context;

    with_view_model(
        app->pin_view,
        KidPinModel * m,
        {
            memset(m, 0, sizeof(KidPinModel));
            m->setup_mode = app->kid_pin_setup ? 1 : 0;
        },
        true);

    view_set_context(app->pin_view, app);
    view_set_draw_callback(app->pin_view, julve_app_scene_kid_pin_draw_callback);
    view_set_input_callback(app->pin_view, julve_app_scene_kid_pin_input_callback);
    view_dispatcher_switch_to_view(app->view_dispatcher, JulveAppViewPinInput);
}

bool julve_app_scene_kid_pin_on_event(void* context, SceneManagerEvent event) {
    JulveApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == KidPinEventUnlocked) {
            scene_manager_next_scene(app->scene_manager, JulveAppSceneStart);
            consumed = true;
        } else if(event.event == KidPinEventSetupComplete) {
            furi_hal_rtc_set_register(FuriHalRtcRegisterPinValue, pending_setup_pin_value);
            furi_hal_rtc_set_pin_fails(0);
            momentum_settings.kid_mode = true;
            app->save_settings = true;
            app->require_reboot = true;
            app->kid_pin_setup = false;
            notification_message(app->notification, &sequence_success);
            scene_manager_previous_scene(app->scene_manager);
            consumed = true;
        }
    }

    return consumed;
}

void julve_app_scene_kid_pin_on_exit(void* context) {
    JulveApp* app = context;
    app->kid_pin_setup = false;
    view_set_input_callback(app->pin_view, NULL);
    view_set_draw_callback(app->pin_view, NULL);
}
