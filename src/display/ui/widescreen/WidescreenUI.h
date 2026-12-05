#ifndef WIDESCREENUI_H
#define WIDESCREENUI_H

#include <atomic>
#include <display/core/PluginManager.h>
#include <display/core/ProfileManager.h>
#include <display/core/constants.h>
#include <display/drivers/Driver.h>
#include <display/models/profile.h>
#include <lvgl.h>
#include <mutex>
#include <vector>

class Controller;

class WidescreenUI {
  public:
    WidescreenUI(Controller *controller, Driver *driver, PluginManager *pluginManager);

    void init();
    void loop();

    void setBrightness(int brightness) {
        if (panelDriver) {
            panelDriver->setBrightness(brightness);
        }
    }

    void setBrewConfirmVisible(bool visible) {
        brewConfirmVisible = visible;
        rerender = true;
    }
    bool isBrewConfirmVisible() const { return brewConfirmVisible; }

    void markDirty() { rerender = true; }

    bool isTaskHealthy() const { return is_task_healthy(eTaskGetState(taskHandle)); }

  private:
    static constexpr int CHART_POINTS = 120; // 30s at 250ms
    static constexpr unsigned long CHART_SAMPLE_MS = 250;
    static constexpr int RERENDER_INTERVAL_MS = 100;

    void buildLayout();
    void buildTopBar(lv_obj_t *parent);
    void buildLeftPanel(lv_obj_t *parent);
    void buildRightPanel(lv_obj_t *parent);
    void buildBottomNav(lv_obj_t *parent);
    void buildBrewConfirmModal(lv_obj_t *parent);

    void refreshUI();
    void sampleChart();
    void resetChart();
    void reloadProfiles();
    void cycleProfile(int delta);
    void setInfoView(bool showInfo);
    void updateModeButtons();

    // LVGL event trampolines
    static void onModeBtnClick(lv_event_t *e);
    static void onInfoBtnClick(lv_event_t *e);
    static void onTempMinusClick(lv_event_t *e);
    static void onTempPlusClick(lv_event_t *e);
    static void onPrevProfileClick(lv_event_t *e);
    static void onNextProfileClick(lv_event_t *e);
    static void onBrewBtnClick(lv_event_t *e);
    static void onFlushBtnEvent(lv_event_t *e);
    static void onTareBtnClick(lv_event_t *e);
    static void onConfirmBrewYes(lv_event_t *e);
    static void onConfirmBrewNo(lv_event_t *e);

    static void loopTask(void *arg);

    Controller *controller;
    Driver *panelDriver;
    PluginManager *pluginManager;
    ProfileManager *profileManager = nullptr;

    xTaskHandle taskHandle = nullptr;

    // State
    std::atomic<bool> rerender{true};
    bool uiBuilt = false;
    bool infoViewActive = false;
    bool brewConfirmVisible = false;
    bool flushHeld = false;
    bool wasBrewActive = false;

    int mode = MODE_STANDBY;
    bool waitingForController = true;
    bool apActive = false;
    float currentTemp = 0.0f;
    float targetTemp = 93.0f;
    float currentPressure = 0.0f;
    double activeWeight = 0.0;

    unsigned long lastRenderMs = 0;
    unsigned long lastChartSampleMs = 0;

    // Profiles
    std::mutex profilesMutex;
    std::vector<String> favoriteIds;
    std::vector<String> favoriteNames;
    int currentProfileIdx = 0;
    std::atomic<bool> profilesDirty{true};

    // Widgets — Top Bar
    lv_obj_t *lblModeBadge = nullptr;
    lv_obj_t *lblCtrlBadge = nullptr;
    lv_obj_t *lblWifiBadge = nullptr;

    // Widgets — Left Telemetry & Control Card
    lv_obj_t *lblTempValue = nullptr;
    lv_obj_t *lblTargetTemp = nullptr;
    lv_obj_t *lblPressureValue = nullptr;
    lv_obj_t *barPressure = nullptr;
    lv_obj_t *lblShotTimer = nullptr;
    lv_obj_t *lblWeightValue = nullptr;
    lv_obj_t *lblProfileName = nullptr;

    // Widgets — Right Chart / Info Card
    lv_obj_t *chartContainer = nullptr;
    lv_obj_t *infoContainer = nullptr;
    lv_obj_t *chart = nullptr;
    lv_chart_series_t *seriesPressure = nullptr;
    lv_chart_series_t *seriesFlow = nullptr;
    lv_chart_series_t *seriesTemp = nullptr;
    lv_obj_t *lblChartPhase = nullptr;
    lv_obj_t *btnBrew = nullptr;
    lv_obj_t *lblBrewBtn = nullptr;
    lv_obj_t *btnFlush = nullptr;
    lv_obj_t *lblInfoText = nullptr;

    // Widgets — Bottom Nav
    lv_obj_t *navBtns[5] = {}; // Standby, Brew, Steam, Water, Info

    // Widgets — Brew Confirm Modal
    lv_obj_t *confirmModal = nullptr;
};

#endif // WIDESCREENUI_H
