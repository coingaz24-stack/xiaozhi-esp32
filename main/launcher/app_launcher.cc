#include "app_launcher.h"
#include "application.h"
#include "board.h"
#include "audio_codec.h"
#include "display.h"
#include "settings.h"
#include "assets/lang_config.h"

#include <esp_log.h>
#include <algorithm>
#include <cmath>

#define TAG "AppLauncher"

AppLauncher::AppLauncher() {
    stations_ = {
        {"Europa Plus (Test)", "http://hostingradio.ru"},
        {"Record Dance (Test)", "http://radiorecord.ru"},
        {"Relax FM (Test)", "http://101.ru"}
    };
}

void AppLauncher::LoadVolumesFromNvs() {
    Settings settings("launcher", false);
    assistant_volume_ = settings.GetInt("vol_assist", 70);
    radio_volume_ = settings.GetInt("vol_radio", 50);
    ESP_LOGI(TAG, "Loaded volumes from NVS: assistant=%d, radio=%d", assistant_volume_, radio_volume_);
}

void AppLauncher::SaveVolumeToNvs(const char* key, int value) {
    Settings settings("launcher", true);
    settings.SetInt(key, value);
}

void AppLauncher::ApplyCurrentModeVolume() {
    auto codec = Board::GetInstance().GetAudioCodec();
    if (!codec) return;

    int target_vol = (current_mode_ == ActiveAppMode::kInternetRadio) ? radio_volume_ : assistant_volume_;
    codec->SetOutputVolume(target_vol);
}

void AppLauncher::AdjustVolume(int delta) {
    auto codec = Board::GetInstance().GetAudioCodec();
    auto display = Board::GetInstance().GetDisplay();
    if (!codec || !display) return;

    int* target_vol = (current_mode_ == ActiveAppMode::kInternetRadio) ? &radio_volume_ : &assistant_volume_;
    const char* nvs_key = (current_mode_ == ActiveAppMode::kInternetRadio) ? "vol_radio" : "vol_assist";

    *target_vol = std::clamp(*target_vol + delta, 0, 100);
    codec->SetOutputVolume(*target_vol);
    SaveVolumeToNvs(nvs_key, *target_vol);

    if (*target_vol == 0) {
        display->ShowNotification(Lang::Strings::MUTED);
    } else if (*target_vol == 100) {
        display->ShowNotification(Lang::Strings::MAX_VOLUME);
    } else {
        display->ShowNotification(std::string(Lang::Strings::VOLUME) + std::to_string(*target_vol / 10));
    }
}

void AppLauncher::SetVolumeDirect(int volume) {
    int delta = std::clamp(volume, 0, 100) -
                ((current_mode_ == ActiveAppMode::kInternetRadio) ? radio_volume_ : assistant_volume_);
    AdjustVolume(delta);
}

void AppLauncher::Initialize() {
    LoadVolumesFromNvs();
    ApplyCurrentModeVolume();

    auto display = Board::GetInstance().GetDisplay();
    if (!display) return;

    DisplayLockGuard lock(display);
    if (!lock) return;

    BuildHomeUI();
    BuildRadioUI();
    AttachGlobalSwipeHandler();

    // По умолчанию стартуем на главном рабочем столе
    current_mode_ = ActiveAppMode::kHomeScreen;
    lv_obj_clear_flag(home_overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(radio_overlay_, LV_OBJ_FLAG_HIDDEN);
}

void AppLauncher::AttachGlobalSwipeHandler() {
    lv_obj_t* scr = lv_scr_act();
    if (!scr) return;

    lv_obj_add_event_cb(scr, [](lv_event_t* e) {
        if (lv_event_get_code(e) == LV_EVENT_GESTURE) {
            lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_active());
            if (dir == LV_DIR_TOP) {
                ESP_LOGI(TAG, "Swipe UP detected -> returning to Home Screen");
                auto& launcher = AppLauncher::GetInstance();
                if (launcher.GetCurrentMode() != ActiveAppMode::kHomeScreen) {
                    Application::GetInstance().Schedule([&launcher]() {
                        launcher.SwitchToHome();
                    });
                }
            }
        }
    }, LV_EVENT_GESTURE, nullptr);
}

void AppLauncher::BuildHomeUI() {
    lv_obj_t* scr = lv_scr_act();

    home_overlay_ = lv_obj_create(scr);
    lv_obj_set_size(home_overlay_, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(home_overlay_, lv_color_hex(0x10141E), 0);
    lv_obj_set_style_bg_opa(home_overlay_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(home_overlay_, 0, 0);
    lv_obj_set_style_radius(home_overlay_, 0, 0);
    lv_obj_set_style_pad_all(home_overlay_, 12, 0);
    lv_obj_clear_flag(home_overlay_, LV_OBJ_FLAG_SCROLLABLE);

    // Заголовок рабочего стола
    lv_obj_t* title = lv_label_create(home_overlay_);
    lv_label_set_text(title, "XiaoZhi OS");
    lv_obj_set_style_text_color(title, lv_color_hex(0x8FA3BF), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 6);

    // Контейнер для двух иконок по центру
    lv_obj_t* row = lv_obj_create(home_overlay_);
    lv_obj_set_size(row, LV_PCT(100), 150);
    lv_obj_align(row, LV_ALIGN_CENTER, 0, 6);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    // --- Иконка 1: AI Ассистент ---
    lv_obj_t* btn_ai = lv_btn_create(row);
    lv_obj_set_size(btn_ai, 98, 124);
    lv_obj_set_style_bg_color(btn_ai, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_bg_color(btn_ai, lv_color_hex(0x2563EB), LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn_ai, 18, 0);
    lv_obj_set_style_border_width(btn_ai, 2, 0);
    lv_obj_set_style_border_color(btn_ai, lv_color_hex(0x3B82F6), 0);
    lv_obj_set_flex_flow(btn_ai, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(btn_ai, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* icon_ai = lv_label_create(btn_ai);
    lv_label_set_text(icon_ai, LV_SYMBOL_AUDIO);
    lv_obj_set_style_text_color(icon_ai, lv_color_hex(0x60A5FA), 0);
    lv_obj_set_style_transform_scale(icon_ai, 360, 0);

    lv_obj_t* lbl_ai = lv_label_create(btn_ai);
    lv_label_set_text(lbl_ai, "AI\nАссистент");
    lv_obj_set_style_text_align(lbl_ai, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(lbl_ai, lv_color_white(), 0);

    lv_obj_add_event_cb(btn_ai, [](lv_event_t* e) {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
            Application::GetInstance().Schedule([]() {
                AppLauncher::GetInstance().LaunchAssistant();
            });
        }
    }, LV_EVENT_CLICKED, nullptr);

    // --- Иконка 2: Интернет-радио ---
    lv_obj_t* btn_radio = lv_btn_create(row);
    lv_obj_set_size(btn_radio, 98, 124);
    lv_obj_set_style_bg_color(btn_radio, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_bg_color(btn_radio, lv_color_hex(0x059669), LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn_radio, 18, 0);
    lv_obj_set_style_border_width(btn_radio, 2, 0);
    lv_obj_set_style_border_color(btn_radio, lv_color_hex(0x10B981), 0);
    lv_obj_set_flex_flow(btn_radio, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(btn_radio, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* icon_radio = lv_label_create(btn_radio);
    lv_label_set_text(icon_radio, LV_SYMBOL_VOLUME_MAX);
    lv_obj_set_style_text_color(icon_radio, lv_color_hex(0x34D399), 0);
    lv_obj_set_style_transform_scale(icon_radio, 360, 0);

    lv_obj_t* lbl_radio = lv_label_create(btn_radio);
    lv_label_set_text(lbl_radio, "Интернет\nрадио");
    lv_obj_set_style_text_align(lbl_radio, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(lbl_radio, lv_color_white(), 0);

    lv_obj_add_event_cb(btn_radio, [](lv_event_t* e) {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
            Application::GetInstance().Schedule([]() {
                AppLauncher::GetInstance().LaunchRadio();
            });
        }
    }, LV_EVENT_CLICKED, nullptr);
}

void AppLauncher::BuildRadioUI() {
    lv_obj_t* scr = lv_scr_act();

    radio_overlay_ = lv_obj_create(scr);
    lv_obj_set_size(radio_overlay_, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(radio_overlay_, lv_color_hex(0x0F172A), 0);
    lv_obj_set_style_bg_opa(radio_overlay_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(radio_overlay_, 0, 0);
    lv_obj_set_style_radius(radio_overlay_, 0, 0);
    lv_obj_set_style_pad_all(radio_overlay_, 12, 0);
    lv_obj_clear_flag(radio_overlay_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* header = lv_label_create(radio_overlay_);
    lv_label_set_text(header, "ИНТЕРНЕТ-РАДИО");
    lv_obj_set_style_text_color(header, lv_color_hex(0x34D399), 0);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 8);

    station_name_label_ = lv_label_create(radio_overlay_);
    lv_label_set_long_mode(station_name_label_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(station_name_label_, 210);
    lv_obj_set_style_text_align(station_name_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(station_name_label_, lv_color_white(), 0);
    lv_obj_align(station_name_label_, LV_ALIGN_CENTER, 0, -24);

    radio_status_label_ = lv_label_create(radio_overlay_);
    lv_obj_set_style_text_color(radio_status_label_, lv_color_hex(0x94A3B8), 0);
    lv_obj_align(radio_status_label_, LV_ALIGN_CENTER, 0, 12);

    // Панель кнопок управления станцией
    lv_obj_t* ctrl_row = lv_obj_create(radio_overlay_);
    lv_obj_set_size(ctrl_row, 210, 56);
    lv_obj_align(ctrl_row, LV_ALIGN_BOTTOM_MID, 0, -24);
    lv_obj_set_style_bg_opa(ctrl_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ctrl_row, 0, 0);
    lv_obj_set_style_pad_all(ctrl_row, 0, 0);
    lv_obj_set_flex_flow(ctrl_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ctrl_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(ctrl_row, LV_OBJ_FLAG_SCROLLABLE);

    // Кнопка Пред.
    lv_obj_t* btn_prev = lv_btn_create(ctrl_row);
    lv_obj_set_size(btn_prev, 56, 48);
    lv_obj_set_style_radius(btn_prev, 12, 0);
    lv_obj_t* lbl_prev = lv_label_create(btn_prev);
    lv_label_set_text(lbl_prev, LV_SYMBOL_PREV);
    lv_obj_center(lbl_prev);
    lv_obj_add_event_cb(btn_prev, [](lv_event_t* e) {
if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
AppLauncher::GetInstance().PrevStation();
}
}, LV_EVENT_CLICKED, nullptr);
// Кнопка Play/Pause
lv_obj_t* btn_play = lv_btn_create(ctrl_row);
lv_obj_set_size(btn_play, 72, 52);
lv_obj_set_style_radius(btn_play, 14, 0);
lv_obj_set_style_bg_color(btn_play, lv_color_hex(0x10B981), 0);
play_btn_label_ = lv_label_create(btn_play);
lv_label_set_text(play_btn_label_, LV_SYMBOL_PAUSE);
lv_obj_center(play_btn_label_);
lv_obj_add_event_cb(btn_play, [](lv_event_t* e) {
if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
AppLauncher::GetInstance().ToggleRadioPlayPause();
}
}, LV_EVENT_CLICKED, nullptr);
// Кнопка След.
lv_obj_t* btn_next = lv_btn_create(ctrl_row);
lv_obj_set_size(btn_next, 56, 48);
lv_obj_set_style_radius(btn_next, 12, 0);
lv_obj_t* lbl_next = lv_label_create(btn_next);
lv_label_set_text(lbl_next, LV_SYMBOL_NEXT);
lv_obj_center(lbl_next);
lv_obj_add_event_cb(btn_next, [](lv_event_t* e) {
if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
AppLauncher::GetInstance().NextStation();
}
}, LV_EVENT_CLICKED, nullptr);
// Подсказка свайпа снизу
lv_obj_t* hint = lv_label_create(radio_overlay_);
lv_label_set_text(hint, "^ Свайп вверх: Домой");
lv_obj_set_style_text_color(hint, lv_color_hex(0x64748B), 0);
lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -2);
UpdateRadioUI();
}
void AppLauncher::UpdateRadioUI() {
if (!station_name_label_ || stations_.empty()) return;
lv_label_set_text(station_name_label_, stations_[current_station_idx_].name.c_str());
lv_label_set_text(radio_status_label_, radio_playing_ ? "Эфир (Этап 1: тест)" : "Пауза");
if (play_btn_label_) {
lv_label_set_text(play_btn_label_, radio_playing_ ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
}
}
void AppLauncher::SwitchToHome() {
if (current_mode_ == ActiveAppMode::kHomeScreen) return;
ESP_LOGI(TAG, "Switching to Home Screen and releasing active app resources...");
auto& app = Application::GetInstance();
auto display = Board::GetInstance().GetDisplay();
// 1. Останавливаем ресурсы ассистента (микрофон, wake-word, сетевой канал, декодер)
app.SuspendAssistantForLauncher();
// 2. Останавливаем ресурсы интернет-радио
radio_playing_ = false;
current_mode_ = ActiveAppMode::kHomeScreen;
ApplyCurrentModeVolume();
if (display) {
DisplayLockGuard lock(display);
if (lock) {
lv_obj_add_flag(radio_overlay_, LV_OBJ_FLAG_HIDDEN);
lv_obj_clear_flag(home_overlay_, LV_OBJ_FLAG_HIDDEN);
lv_obj_move_foreground(home_overlay_);
}
}
}
void AppLauncher::LaunchAssistant() {
ESP_LOGI(TAG, "Launching AI Assistant...");
auto& app = Application::GetInstance();
auto display = Board::GetInstance().GetDisplay();
radio_playing_ = false;
current_mode_ = ActiveAppMode::kAssistant;
ApplyCurrentModeVolume();
if (display) {
DisplayLockGuard lock(display);
if (lock) {
lv_obj_add_flag(home_overlay_, LV_OBJ_FLAG_HIDDEN);
lv_obj_add_flag(radio_overlay_, LV_OBJ_FLAG_HIDDEN);
}
}
// Активируем ассистента и открываем диалог
app.ResumeAssistantFromLauncher();
}
void AppLauncher::LaunchRadio() {
ESP_LOGI(TAG, "Launching Internet Radio...");
auto& app = Application::GetInstance();
auto display = Board::GetInstance().GetDisplay();
// Освобождаем ресурсы ассистента перед запуском радио
app.SuspendAssistantForLauncher();
current_mode_ = ActiveAppMode::kInternetRadio;
radio_playing_ = true;
ApplyCurrentModeVolume();
if (display) {
DisplayLockGuard lock(display);
if (lock) {
lv_obj_add_flag(home_overlay_, LV_OBJ_FLAG_HIDDEN);
lv_obj_clear_flag(radio_overlay_, LV_OBJ_FLAG_HIDDEN);
lv_obj_move_foreground(radio_overlay_);
UpdateRadioUI();
}
}
// Звуковое подтверждение запуска радио (Этап 1)
app.PlaySound(Lang::Sounds::OGG_POPUP);
}
void AppLauncher::NextStation() {
if (stations_.empty()) return;
current_station_idx_ = (current_station_idx_ + 1) % stations_.size();
radio_playing_ = true;
auto display = Board::GetInstance().GetDisplay();
if (display) {
DisplayLockGuard lock(display);
if (lock) UpdateRadioUI();
}
Application::GetInstance().PlaySound(Lang::Sounds::OGG_POPUP);
}
void AppLauncher::PrevStation() {
if (stations_.empty()) return;
current_station_idx_ = (current_station_idx_ == 0) ? (stations_.size() - 1) : (current_station_idx_ - 1);
radio_playing_ = true;
auto display = Board::GetInstance().GetDisplay();
if (display) {
DisplayLockGuard lock(display);
if (lock) UpdateRadioUI();
}
Application::GetInstance().PlaySound(Lang::Sounds::OGG_POPUP);
}
void AppLauncher::ToggleRadioPlayPause() {
radio_playing_ = !radio_playing_;
auto display = Board::GetInstance().GetDisplay();
if (display) {
DisplayLockGuard lock(display);
if (lock) UpdateRadioUI();
}
}
