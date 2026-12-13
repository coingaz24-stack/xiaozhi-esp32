
#ifndef APP_LAUNCHER_H
#define APP_LAUNCHER_H

#include <lvgl.h>
#include <string>
#include <vector>
#include <cstdint>

enum class ActiveAppMode {
    kHomeScreen,
    kAssistant,
    kInternetRadio
};

struct RadioStation {
    std::string name;
    std::string url;
};

class AppLauncher {
public:
    static AppLauncher& GetInstance() {
        static AppLauncher instance;
        return instance;
    }

    AppLauncher(const AppLauncher&) = delete;
    AppLauncher& operator=(const AppLauncher&) = delete;

    // Инициализация UI рабочего стола и экрана радио (вызывать после display->SetupUI())
    void Initialize();

    // Текущий активный режим
    ActiveAppMode GetCurrentMode() const { return current_mode_; }
    bool IsAssistantActive() const { return current_mode_ == ActiveAppMode::kAssistant; }
    bool IsRadioActive() const { return current_mode_ == ActiveAppMode::kInternetRadio; }

    // Переключение режимов
    void SwitchToHome();
    void LaunchAssistant();
    void LaunchRadio();

    // Управление громкостью аппаратными кнопками + и - (с раздельным сохранением в NVS)
    void AdjustVolume(int delta);
    void SetVolumeDirect(int volume);
    void ApplyCurrentModeVolume();

    // Управление станциями радио (Этап 1: переключение и тестовый сигнал; Этап 2: HTTP MP3 поток)
    void NextStation();
    void PrevStation();
    void ToggleRadioPlayPause();

private:
    AppLauncher();
    ~AppLauncher() = default;

    ActiveAppMode current_mode_ = ActiveAppMode::kHomeScreen;

    // Раздельные уровни громкости (сохраняются в NVS)
    int assistant_volume_ = 70;
    int radio_volume_ = 50;

    // Список тестовых станций
    std::vector<RadioStation> stations_;
    size_t current_station_idx_ = 0;
    bool radio_playing_ = false;

    // Элементы LVGL
    lv_obj_t* home_overlay_ = nullptr;
    lv_obj_t* radio_overlay_ = nullptr;
    lv_obj_t* station_name_label_ = nullptr;
    lv_obj_t* radio_status_label_ = nullptr;
    lv_obj_t* play_btn_label_ = nullptr;

    void LoadVolumesFromNvs();
    void SaveVolumeToNvs(const char* key, int value);
    void BuildHomeUI();
    void BuildRadioUI();
    void UpdateRadioUI();
    void AttachGlobalSwipeHandler();
};

#endif // APP_LAUNCHER_H
