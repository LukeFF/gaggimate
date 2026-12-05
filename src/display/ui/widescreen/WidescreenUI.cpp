#ifdef WAVESHARE_43B_WIDESCREEN

#include "WidescreenUI.h"

#include <WiFi.h>
#include <cmath>
#include <cstdio>
#include <display/config.h>
#include <display/core/Controller.h>
#include <display/core/process/BrewProcess.h>
#include <display/core/process/Process.h>
#include <version.h>

namespace {
// Espresso dark palette
constexpr uint32_t COL_BG = 0x0F1115;
constexpr uint32_t COL_SURFACE = 0x181C22;
constexpr uint32_t COL_SURFACE_ALT = 0x222831;
constexpr uint32_t COL_BORDER = 0x2E3540;
constexpr uint32_t COL_TEXT = 0xF1F5F9;
constexpr uint32_t COL_MUTED = 0x94A3B8;
constexpr uint32_t COL_ACCENT = 0xE56E3D;
constexpr uint32_t COL_TEAL = 0x2DD4BF;
constexpr uint32_t COL_CORAL = 0xF87171;
constexpr uint32_t COL_AMBER = 0xFBBF24;
constexpr uint32_t COL_GREEN = 0x4ADE80;
constexpr uint32_t COL_RED = 0xEF4444;

lv_obj_t *makeCard(lv_obj_t *parent, lv_coord_t w, lv_coord_t h) {
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, w, h);
    lv_obj_set_style_bg_color(card, lv_color_hex(COL_SURFACE), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(COL_BORDER), 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_radius(card, 14, 0);
    lv_obj_set_style_pad_all(card, 14, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    return card;
}

lv_obj_t *makeButton(lv_obj_t *parent, const char *text, lv_coord_t w, lv_coord_t h, uint32_t bgHex,
                     const lv_font_t *font = &lv_font_montserrat_18) {
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_style_bg_color(btn, lv_color_hex(bgHex), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn, 10, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(COL_BORDER), 0);

    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, font, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(COL_TEXT), 0);
    lv_obj_center(lbl);
    return btn;
}

const char *modeName(int mode) {
    switch (mode) {
    case MODE_STANDBY:
        return "STANDBY";
    case MODE_BREW:
        return "BREW";
    case MODE_STEAM:
        return "STEAM";
    case MODE_WATER:
        return "WATER";
    case MODE_GRIND:
        return "GRIND";
    default:
        return "READY";
    }
}

void setLabelIfChanged(lv_obj_t *lbl, const char *text) {
    if (!lbl || !text)
        return;
    const char *cur = lv_label_get_text(lbl);
    if (!cur || strcmp(cur, text) != 0) {
        lv_label_set_text(lbl, text);
    }
}
} // namespace

WidescreenUI::WidescreenUI(Controller *controller, Driver *driver, PluginManager *pluginManager)
    : controller(controller), panelDriver(driver), pluginManager(pluginManager) {
    xTaskCreatePinnedToCore(loopTask, "WidescreenUI", configMINIMAL_STACK_SIZE * 6, this, 1, &taskHandle, 1);
}

void WidescreenUI::init() {
    profileManager = controller->getProfileManager();
    auto mark = [this](Event const &) { rerender = true; };

    pluginManager->on("boiler:currentTemperature:change", [this](Event const &e) {
        currentTemp = e.getFloat("value");
        rerender = true;
    });
    pluginManager->on("boiler:targetTemperature:change", [this](Event const &e) {
        targetTemp = e.getFloat("value");
        rerender = true;
    });
    pluginManager->on("boiler:pressure:change", [this](Event const &e) {
        currentPressure = e.getFloat("value");
        rerender = true;
    });
    pluginManager->on("controller:mode:change", [this](Event const &e) {
        mode = e.getInt("value");
        rerender = true;
    });
    pluginManager->on("controller:volumetric-measurement:active:change", [this](Event const &e) {
        activeWeight = e.getFloat("value");
        rerender = true;
    });
    pluginManager->on("controller:bluetooth:waiting", [this](Event const &) {
        waitingForController = true;
        rerender = true;
    });
    pluginManager->on("controller:bluetooth:connect", [this](Event const &) {
        waitingForController = false;
        rerender = true;
    });
    pluginManager->on("controller:bluetooth:disconnect", [this](Event const &) {
        waitingForController = true;
        rerender = true;
    });
    pluginManager->on("controller:wifi:connect", [this](Event const &e) {
        apActive = e.getInt("AP") != 0;
        rerender = true;
    });
    pluginManager->on("controller:brew:confirm", [this](Event const &) {
        brewConfirmVisible = true;
        rerender = true;
    });
    pluginManager->on("controller:brew:confirm:cancel", [this](Event const &) {
        brewConfirmVisible = false;
        rerender = true;
    });
    pluginManager->on("controller:brew:start", [this](Event const &) {
        brewConfirmVisible = false;
        infoViewActive = false;
        rerender = true;
    });
    pluginManager->on("controller:process:start", mark);
    pluginManager->on("controller:process:end", mark);
    pluginManager->on("controller:error", mark);
    pluginManager->on("profiles:profile:select", [this](Event const &) {
        profilesDirty = true;
        rerender = true;
    });
    pluginManager->on("profiles:profile:favorite", [this](Event const &) { profilesDirty = true; });
    pluginManager->on("profiles:profile:unfavorite", [this](Event const &) { profilesDirty = true; });
    pluginManager->on("profiles:profile:save", [this](Event const &) { profilesDirty = true; });
}

void WidescreenUI::buildLayout() {
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    buildTopBar(scr);

    // Middle 2-column content area (y = 56, h = 348)
    lv_obj_t *content = lv_obj_create(scr);
    lv_obj_set_pos(content, 12, 56);
    lv_obj_set_size(content, 776, 348);
    lv_obj_set_style_bg_opa(content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_pad_all(content, 0, 0);
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(content, 12, 0);
    lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLLABLE);

    buildLeftPanel(content);
    buildRightPanel(content);
    buildBottomNav(scr);
    buildBrewConfirmModal(scr);

    uiBuilt = true;
    controller->onScreenReady();
}

void WidescreenUI::buildTopBar(lv_obj_t *parent) {
    lv_obj_t *bar = lv_obj_create(parent);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 800, 48);
    lv_obj_set_style_bg_color(bar, lv_color_hex(COL_SURFACE), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(COL_BORDER), 0);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_set_style_pad_hor(bar, 16, 0);
    lv_obj_set_style_pad_ver(bar, 0, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    // Left: Brand + Mode badge
    lv_obj_t *left = lv_obj_create(bar);
    lv_obj_set_size(left, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(left, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(left, 0, 0);
    lv_obj_set_style_pad_all(left, 0, 0);
    lv_obj_set_flex_flow(left, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(left, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(left, 12, 0);

    lv_obj_t *title = lv_label_create(left);
    lv_label_set_text(title, "GaggiMate");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(COL_TEXT), 0);

    lblModeBadge = lv_label_create(left);
    lv_label_set_text(lblModeBadge, "STANDBY");
    lv_obj_set_style_text_font(lblModeBadge, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblModeBadge, lv_color_hex(COL_TEXT), 0);
    lv_obj_set_style_bg_color(lblModeBadge, lv_color_hex(COL_SURFACE_ALT), 0);
    lv_obj_set_style_bg_opa(lblModeBadge, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(lblModeBadge, 6, 0);
    lv_obj_set_style_pad_hor(lblModeBadge, 10, 0);
    lv_obj_set_style_pad_ver(lblModeBadge, 4, 0);

    // Right: Controller + Wi-Fi badges
    lv_obj_t *right = lv_obj_create(bar);
    lv_obj_set_size(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(right, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(right, 0, 0);
    lv_obj_set_style_pad_all(right, 0, 0);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(right, 10, 0);

    lblCtrlBadge = lv_label_create(right);
    lv_label_set_text(lblCtrlBadge, "Waiting for Controller");
    lv_obj_set_style_text_font(lblCtrlBadge, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblCtrlBadge, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_color(lblCtrlBadge, lv_color_hex(COL_AMBER), 0);
    lv_obj_set_style_bg_opa(lblCtrlBadge, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(lblCtrlBadge, 6, 0);
    lv_obj_set_style_pad_hor(lblCtrlBadge, 10, 0);
    lv_obj_set_style_pad_ver(lblCtrlBadge, 4, 0);

    lblWifiBadge = lv_label_create(right);
    lv_label_set_text(lblWifiBadge, "WiFi: --");
    lv_obj_set_style_text_font(lblWifiBadge, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblWifiBadge, lv_color_hex(COL_MUTED), 0);
}

void WidescreenUI::buildLeftPanel(lv_obj_t *parent) {
    lv_obj_t *card = makeCard(parent, 304, 348);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    // Temperature section
    lv_obj_t *tempBox = lv_obj_create(card);
    lv_obj_set_size(tempBox, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(tempBox, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(tempBox, 0, 0);
    lv_obj_set_style_pad_all(tempBox, 0, 0);
    lv_obj_set_flex_flow(tempBox, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(tempBox, 4, 0);

    lv_obj_t *lblTempHdr = lv_label_create(tempBox);
    lv_label_set_text(lblTempHdr, "BOILER TEMPERATURE");
    lv_obj_set_style_text_font(lblTempHdr, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblTempHdr, lv_color_hex(COL_MUTED), 0);

    lblTempValue = lv_label_create(tempBox);
    lv_label_set_text(lblTempValue, "--.- °C");
    lv_obj_set_style_text_font(lblTempValue, &lv_font_montserrat_34, 0);
    lv_obj_set_style_text_color(lblTempValue, lv_color_hex(COL_AMBER), 0);

    // Target temp row with - / + buttons
    lv_obj_t *targetRow = lv_obj_create(tempBox);
    lv_obj_set_size(targetRow, LV_PCT(100), 46);
    lv_obj_set_style_bg_opa(targetRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(targetRow, 0, 0);
    lv_obj_set_style_pad_all(targetRow, 0, 0);
    lv_obj_set_flex_flow(targetRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(targetRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *btnMinus = makeButton(targetRow, "-", 54, 42, COL_SURFACE_ALT, &lv_font_montserrat_24);
    lv_obj_add_event_cb(btnMinus, onTempMinusClick, LV_EVENT_CLICKED, this);

    lblTargetTemp = lv_label_create(targetRow);
    lv_label_set_text(lblTargetTemp, "Target 93 °C");
    lv_obj_set_style_text_font(lblTargetTemp, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lblTargetTemp, lv_color_hex(COL_TEXT), 0);

    lv_obj_t *btnPlus = makeButton(targetRow, "+", 54, 42, COL_SURFACE_ALT, &lv_font_montserrat_24);
    lv_obj_add_event_cb(btnPlus, onTempPlusClick, LV_EVENT_CLICKED, this);

    // Pressure section
    lv_obj_t *pressBox = lv_obj_create(card);
    lv_obj_set_size(pressBox, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(pressBox, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(pressBox, 0, 0);
    lv_obj_set_style_pad_all(pressBox, 0, 0);
    lv_obj_set_flex_flow(pressBox, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(pressBox, 6, 0);

    lv_obj_t *pressHdrRow = lv_obj_create(pressBox);
    lv_obj_set_size(pressHdrRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(pressHdrRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(pressHdrRow, 0, 0);
    lv_obj_set_style_pad_all(pressHdrRow, 0, 0);
    lv_obj_set_flex_flow(pressHdrRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(pressHdrRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *lblPressHdr = lv_label_create(pressHdrRow);
    lv_label_set_text(lblPressHdr, "PRESSURE");
    lv_obj_set_style_text_font(lblPressHdr, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblPressHdr, lv_color_hex(COL_MUTED), 0);

    lblPressureValue = lv_label_create(pressHdrRow);
    lv_label_set_text(lblPressureValue, "0.0 bar");
    lv_obj_set_style_text_font(lblPressureValue, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lblPressureValue, lv_color_hex(COL_TEAL), 0);

    barPressure = lv_bar_create(pressBox);
    lv_obj_set_size(barPressure, LV_PCT(100), 14);
    lv_bar_set_range(barPressure, 0, 120); // 0.0..12.0 bar in 0.1 bar units
    lv_bar_set_value(barPressure, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(barPressure, lv_color_hex(COL_SURFACE_ALT), LV_PART_MAIN);
    lv_obj_set_style_bg_color(barPressure, lv_color_hex(COL_TEAL), LV_PART_INDICATOR);
    lv_obj_set_style_radius(barPressure, 7, LV_PART_MAIN);
    lv_obj_set_style_radius(barPressure, 7, LV_PART_INDICATOR);

    // Timer & Weight row
    lv_obj_t *statsRow = lv_obj_create(card);
    lv_obj_set_size(statsRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(statsRow, lv_color_hex(COL_SURFACE_ALT), 0);
    lv_obj_set_style_bg_opa(statsRow, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(statsRow, 0, 0);
    lv_obj_set_style_radius(statsRow, 10, 0);
    lv_obj_set_style_pad_hor(statsRow, 12, 0);
    lv_obj_set_style_pad_ver(statsRow, 8, 0);
    lv_obj_set_flex_flow(statsRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(statsRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lblShotTimer = lv_label_create(statsRow);
    lv_label_set_text(lblShotTimer, "0:00");
    lv_obj_set_style_text_font(lblShotTimer, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(lblShotTimer, lv_color_hex(COL_TEXT), 0);

    lblWeightValue = lv_label_create(statsRow);
    lv_label_set_text(lblWeightValue, "0.0 g");
    lv_obj_set_style_text_font(lblWeightValue, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(lblWeightValue, lv_color_hex(COL_GREEN), 0);

    // Profile selector row
    lv_obj_t *profRow = lv_obj_create(card);
    lv_obj_set_size(profRow, LV_PCT(100), 46);
    lv_obj_set_style_bg_opa(profRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(profRow, 0, 0);
    lv_obj_set_style_pad_all(profRow, 0, 0);
    lv_obj_set_flex_flow(profRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(profRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *btnPrev = makeButton(profRow, "<", 44, 42, COL_SURFACE_ALT, &lv_font_montserrat_20);
    lv_obj_add_event_cb(btnPrev, onPrevProfileClick, LV_EVENT_CLICKED, this);

    lblProfileName = lv_label_create(profRow);
    lv_label_set_text(lblProfileName, "Default");
    lv_label_set_long_mode(lblProfileName, LV_LABEL_LONG_DOT);
    lv_obj_set_width(lblProfileName, 174);
    lv_obj_set_style_text_align(lblProfileName, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(lblProfileName, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lblProfileName, lv_color_hex(COL_TEXT), 0);

    lv_obj_t *btnNext = makeButton(profRow, ">", 44, 42, COL_SURFACE_ALT, &lv_font_montserrat_20);
    lv_obj_add_event_cb(btnNext, onNextProfileClick, LV_EVENT_CLICKED, this);
}

void WidescreenUI::buildRightPanel(lv_obj_t *parent) {
    lv_obj_t *card = makeCard(parent, 460, 348);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    // Chart container (default view)
    chartContainer = lv_obj_create(card);
    lv_obj_set_size(chartContainer, LV_PCT(100), 246);
    lv_obj_set_style_bg_opa(chartContainer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(chartContainer, 0, 0);
    lv_obj_set_style_pad_all(chartContainer, 0, 0);
    lv_obj_set_flex_flow(chartContainer, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(chartContainer, 6, 0);
    lv_obj_clear_flag(chartContainer, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *chartHdr = lv_obj_create(chartContainer);
    lv_obj_set_size(chartHdr, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(chartHdr, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(chartHdr, 0, 0);
    lv_obj_set_style_pad_all(chartHdr, 0, 0);
    lv_obj_set_flex_flow(chartHdr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(chartHdr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lblChartPhase = lv_label_create(chartHdr);
    lv_label_set_text(lblChartPhase, "LIVE TELEMETRY");
    lv_obj_set_style_text_font(lblChartPhase, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblChartPhase, lv_color_hex(COL_MUTED), 0);

    lv_obj_t *legend = lv_label_create(chartHdr);
    lv_label_set_text(legend, "P (bar)  F (ml/s)  T (°C)");
    lv_obj_set_style_text_font(legend, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(legend, lv_color_hex(COL_TEAL), 0);

    chart = lv_chart_create(chartContainer);
    lv_obj_set_size(chart, LV_PCT(100), 218);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart, CHART_POINTS);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 120); // 0..12 bar / 0..12 ml/s / scaled temp
    lv_chart_set_div_line_count(chart, 4, 6);
    lv_chart_set_update_mode(chart, LV_CHART_UPDATE_MODE_SHIFT);
    lv_obj_set_style_bg_color(chart, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_border_color(chart, lv_color_hex(COL_BORDER), 0);
    lv_obj_set_style_border_width(chart, 1, 0);
    lv_obj_set_style_radius(chart, 10, 0);
    lv_obj_set_style_line_color(chart, lv_color_hex(COL_SURFACE_ALT), LV_PART_MAIN);
    lv_obj_set_style_size(chart, 0, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(chart, 2, LV_PART_ITEMS);

    seriesPressure = lv_chart_add_series(chart, lv_color_hex(COL_TEAL), LV_CHART_AXIS_PRIMARY_Y);
    seriesFlow = lv_chart_add_series(chart, lv_color_hex(COL_CORAL), LV_CHART_AXIS_PRIMARY_Y);
    seriesTemp = lv_chart_add_series(chart, lv_color_hex(COL_AMBER), LV_CHART_AXIS_PRIMARY_Y);
    resetChart();

    // Info container (hidden by default, shown when INFO nav tab is active)
    infoContainer = lv_obj_create(card);
    lv_obj_set_size(infoContainer, LV_PCT(100), 246);
    lv_obj_set_style_bg_color(infoContainer, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(infoContainer, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(infoContainer, lv_color_hex(COL_BORDER), 0);
    lv_obj_set_style_border_width(infoContainer, 1, 0);
    lv_obj_set_style_radius(infoContainer, 10, 0);
    lv_obj_set_style_pad_all(infoContainer, 14, 0);
    lv_obj_add_flag(infoContainer, LV_OBJ_FLAG_HIDDEN);

    lblInfoText = lv_label_create(infoContainer);
    lv_label_set_text(lblInfoText, "Loading system info...");
    lv_obj_set_style_text_font(lblInfoText, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lblInfoText, lv_color_hex(COL_TEXT), 0);
    lv_obj_set_width(lblInfoText, LV_PCT(100));

    // Action button row (Brew/Stop, Flush, Tare)
    lv_obj_t *actRow = lv_obj_create(card);
    lv_obj_set_size(actRow, LV_PCT(100), 62);
    lv_obj_set_style_bg_opa(actRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(actRow, 0, 0);
    lv_obj_set_style_pad_all(actRow, 0, 0);
    lv_obj_set_flex_flow(actRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(actRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(actRow, 10, 0);

    btnBrew = makeButton(actRow, "START BREW", 210, 58, COL_ACCENT, &lv_font_montserrat_20);
    lblBrewBtn = lv_obj_get_child(btnBrew, 0);
    lv_obj_add_event_cb(btnBrew, onBrewBtnClick, LV_EVENT_CLICKED, this);

    btnFlush = makeButton(actRow, "FLUSH", 104, 58, COL_SURFACE_ALT, &lv_font_montserrat_18);
    lv_obj_add_event_cb(btnFlush, onFlushBtnEvent, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(btnFlush, onFlushBtnEvent, LV_EVENT_RELEASED, this);
    lv_obj_add_event_cb(btnFlush, onFlushBtnEvent, LV_EVENT_PRESS_LOST, this);

    lv_obj_t *btnTare = makeButton(actRow, "TARE", 96, 58, COL_SURFACE_ALT, &lv_font_montserrat_18);
    lv_obj_add_event_cb(btnTare, onTareBtnClick, LV_EVENT_CLICKED, this);
}

void WidescreenUI::buildBottomNav(lv_obj_t *parent) {
    lv_obj_t *nav = lv_obj_create(parent);
    lv_obj_set_pos(nav, 12, 412);
    lv_obj_set_size(nav, 776, 60);
    lv_obj_set_style_bg_opa(nav, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(nav, 0, 0);
    lv_obj_set_style_pad_all(nav, 0, 0);
    lv_obj_set_flex_flow(nav, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(nav, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(nav, 10, 0);
    lv_obj_clear_flag(nav, LV_OBJ_FLAG_SCROLLABLE);

    const char *labels[5] = {"STANDBY", "BREW", "STEAM", "WATER", "INFO"};
    const int modes[4] = {MODE_STANDBY, MODE_BREW, MODE_STEAM, MODE_WATER};

    for (int i = 0; i < 5; i++) {
        navBtns[i] = makeButton(nav, labels[i], 147, 54, COL_SURFACE, &lv_font_montserrat_16);
        if (i < 4) {
            lv_obj_set_user_data(navBtns[i], reinterpret_cast<void *>(static_cast<intptr_t>(modes[i])));
            lv_obj_add_event_cb(navBtns[i], onModeBtnClick, LV_EVENT_CLICKED, this);
        } else {
            lv_obj_add_event_cb(navBtns[i], onInfoBtnClick, LV_EVENT_CLICKED, this);
        }
    }
}

void WidescreenUI::buildBrewConfirmModal(lv_obj_t *parent) {
    confirmModal = lv_obj_create(parent);
    lv_obj_set_pos(confirmModal, 0, 0);
    lv_obj_set_size(confirmModal, 800, 480);
    lv_obj_set_style_bg_color(confirmModal, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(confirmModal, LV_OPA_70, 0);
    lv_obj_set_style_border_width(confirmModal, 0, 0);
    lv_obj_add_flag(confirmModal, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *dialog = makeCard(confirmModal, 460, 210);
    lv_obj_center(dialog);
    lv_obj_set_flex_flow(dialog, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(dialog, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *title = lv_label_create(dialog);
    lv_label_set_text(title, "Confirm Brew Start?");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(COL_TEXT), 0);

    lv_obj_t *msg = lv_label_create(dialog);
    lv_label_set_text(msg, "Machine reported a warning.\nProceed with brew anyway?");
    lv_obj_set_style_text_align(msg, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(msg, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(msg, lv_color_hex(COL_MUTED), 0);

    lv_obj_t *btnRow = lv_obj_create(dialog);
    lv_obj_set_size(btnRow, LV_PCT(100), 54);
    lv_obj_set_style_bg_opa(btnRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btnRow, 0, 0);
    lv_obj_set_style_pad_all(btnRow, 0, 0);
    lv_obj_set_flex_flow(btnRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btnRow, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *btnNo = makeButton(btnRow, "CANCEL", 160, 48, COL_SURFACE_ALT, &lv_font_montserrat_18);
    lv_obj_add_event_cb(btnNo, onConfirmBrewNo, LV_EVENT_CLICKED, this);

    lv_obj_t *btnYes = makeButton(btnRow, "BREW ANYWAY", 190, 48, COL_ACCENT, &lv_font_montserrat_18);
    lv_obj_add_event_cb(btnYes, onConfirmBrewYes, LV_EVENT_CLICKED, this);
}

void WidescreenUI::resetChart() {
    if (!chart)
        return;
    lv_chart_set_all_value(chart, seriesPressure, LV_CHART_POINT_NONE);
    lv_chart_set_all_value(chart, seriesFlow, LV_CHART_POINT_NONE);
    lv_chart_set_all_value(chart, seriesTemp, LV_CHART_POINT_NONE);
    lv_chart_refresh(chart);
}

void WidescreenUI::sampleChart() {
    if (!chart)
        return;
    const float p = controller->getCurrentPressure();
    const float f = controller->getCurrentPuckFlow();
    const float t = controller->getCurrentTemp();

    const lv_coord_t pVal = static_cast<lv_coord_t>(LV_CLAMP(0, lroundf(p * 10.0f), 120));
    const lv_coord_t fVal = static_cast<lv_coord_t>(LV_CLAMP(0, lroundf(f * 10.0f), 120));
    // Map 70..110°C onto 0..120 chart axis so temp line sits cleanly in view
    const lv_coord_t tVal = static_cast<lv_coord_t>(LV_CLAMP(0, lroundf((t - 70.0f) * 3.0f), 120));

    lv_chart_set_next_value(chart, seriesPressure, pVal);
    lv_chart_set_next_value(chart, seriesFlow, fVal);
    lv_chart_set_next_value(chart, seriesTemp, tVal);
}

void WidescreenUI::reloadProfiles() {
    if (!profileManager)
        return;
    std::lock_guard<std::mutex> lock(profilesMutex);
    favoriteIds = controller->getSettings().getFavoritedProfiles();
    favoriteNames.clear();
    const String selectedId = controller->getSettings().getSelectedProfile();
    currentProfileIdx = 0;

    for (size_t i = 0; i < favoriteIds.size(); i++) {
        Profile p{};
        if (profileManager->loadProfile(favoriteIds[i], p)) {
            favoriteNames.push_back(p.label);
        } else {
            favoriteNames.push_back(favoriteIds[i]);
        }
        if (favoriteIds[i] == selectedId) {
            currentProfileIdx = static_cast<int>(i);
        }
    }
    if (favoriteNames.empty()) {
        favoriteNames.push_back(profileManager->getSelectedProfile().label);
    }
    profilesDirty = false;
}

void WidescreenUI::cycleProfile(int delta) {
    std::lock_guard<std::mutex> lock(profilesMutex);
    if (favoriteIds.empty())
        return;
    const int n = static_cast<int>(favoriteIds.size());
    currentProfileIdx = (currentProfileIdx + delta + n) % n;
    profileManager->selectProfile(favoriteIds[currentProfileIdx]);
    rerender = true;
}

void WidescreenUI::setInfoView(bool showInfo) {
    infoViewActive = showInfo;
    if (showInfo) {
        lv_obj_add_flag(chartContainer, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(infoContainer, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_clear_flag(chartContainer, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(infoContainer, LV_OBJ_FLAG_HIDDEN);
    }
    updateModeButtons();
    rerender = true;
}

void WidescreenUI::updateModeButtons() {
    const int modes[4] = {MODE_STANDBY, MODE_BREW, MODE_STEAM, MODE_WATER};
    for (int i = 0; i < 4; i++) {
        const bool active = !infoViewActive && (mode == modes[i]);
        lv_obj_set_style_bg_color(navBtns[i], lv_color_hex(active ? COL_ACCENT : COL_SURFACE), 0);
    }
    lv_obj_set_style_bg_color(navBtns[4], lv_color_hex(infoViewActive ? COL_ACCENT : COL_SURFACE), 0);
}

void WidescreenUI::refreshUI() {
    char buf[160];

    // Mode & controller badges
    setLabelIfChanged(lblModeBadge, modeName(mode));

    const SystemState state = controller->getSystemState();
    if (state == SYSTEM_ERROR) {
        setLabelIfChanged(lblCtrlBadge, "ERROR");
        lv_obj_set_style_bg_color(lblCtrlBadge, lv_color_hex(COL_RED), 0);
        lv_obj_set_style_text_color(lblCtrlBadge, lv_color_hex(COL_TEXT), 0);
    } else if (waitingForController || state == SYSTEM_WAITING_CONTROLLER) {
        setLabelIfChanged(lblCtrlBadge, "Waiting for Controller");
        lv_obj_set_style_bg_color(lblCtrlBadge, lv_color_hex(COL_AMBER), 0);
        lv_obj_set_style_text_color(lblCtrlBadge, lv_color_hex(COL_BG), 0);
    } else {
        setLabelIfChanged(lblCtrlBadge, "Controller OK");
        lv_obj_set_style_bg_color(lblCtrlBadge, lv_color_hex(COL_GREEN), 0);
        lv_obj_set_style_text_color(lblCtrlBadge, lv_color_hex(COL_BG), 0);
    }

    if (apActive) {
        snprintf(buf, sizeof(buf), "AP: %s", WIFI_AP_IP.toString().c_str());
    } else if (WiFi.status() == WL_CONNECTED) {
        snprintf(buf, sizeof(buf), "WiFi: %s", WiFi.localIP().toString().c_str());
    } else {
        snprintf(buf, sizeof(buf), "WiFi: --");
    }
    setLabelIfChanged(lblWifiBadge, buf);

    // Temperature
    const float tNow = controller->getCurrentTemp();
    const float tTarget = (mode == MODE_STEAM) ? controller->getTargetSteamTemp() : controller->getTargetTemp();
    if (tNow > 0.1f) {
        snprintf(buf, sizeof(buf), "%.1f °C", tNow);
    } else {
        snprintf(buf, sizeof(buf), "--.- °C");
    }
    setLabelIfChanged(lblTempValue, buf);

    snprintf(buf, sizeof(buf), "Target %.0f °C", tTarget);
    setLabelIfChanged(lblTargetTemp, buf);

    // Pressure
    const float pNow = controller->getCurrentPressure();
    const float pMax = controller->getSettings().getPressureScaling();
    snprintf(buf, sizeof(buf), "%.1f bar", pNow);
    setLabelIfChanged(lblPressureValue, buf);
    const int32_t barMax = static_cast<int32_t>(pMax * 10.0f);
    if (lv_bar_get_max_value(barPressure) != barMax) {
        lv_bar_set_range(barPressure, 0, barMax);
    }
    const int32_t barVal = static_cast<int32_t>(LV_CLAMP(0.0f, pNow * 10.0f, pMax * 10.0f));
    if (lv_bar_get_value(barPressure) != barVal) {
        lv_bar_set_value(barPressure, barVal, LV_ANIM_OFF);
    }

    // Shot timer & phase
    unsigned long elapsedMs = 0;
    String phaseLabel = "LIVE TELEMETRY";
    {
        std::lock_guard<std::recursive_mutex> lock(controller->getProcessLock());
        Process *proc = controller->getProcess();
        if (proc != nullptr && proc->getType() == MODE_BREW) {
            auto *bp = static_cast<BrewProcess *>(proc);
            const unsigned long endMs = bp->finished > 0 ? bp->finished : millis();
            elapsedMs = (endMs >= bp->processStarted) ? (endMs - bp->processStarted) : 0;
            phaseLabel = bp->currentPhase.name;
        }
    }
    const int mins = static_cast<int>(elapsedMs / 60000);
    const int secs = static_cast<int>((elapsedMs / 1000) % 60);
    snprintf(buf, sizeof(buf), "%d:%02d", mins, secs);
    setLabelIfChanged(lblShotTimer, buf);
    setLabelIfChanged(lblChartPhase, phaseLabel.c_str());

    snprintf(buf, sizeof(buf), "%.1f g", activeWeight);
    setLabelIfChanged(lblWeightValue, buf);

    // Profile label
    {
        std::lock_guard<std::mutex> lock(profilesMutex);
        if (!favoriteNames.empty() && currentProfileIdx < static_cast<int>(favoriteNames.size())) {
            setLabelIfChanged(lblProfileName, favoriteNames[currentProfileIdx].c_str());
        }
    }

    // Brew button state
    const bool active = controller->isActive();
    if (active && !wasBrewActive) {
        resetChart();
    }
    wasBrewActive = active;
    setLabelIfChanged(lblBrewBtn, active ? "STOP" : "START BREW");
    lv_obj_set_style_bg_color(btnBrew, lv_color_hex(active ? COL_RED : COL_ACCENT), 0);

    // Info view text
    if (infoViewActive) {
        auto &s = controller->getSettings();
        snprintf(buf, sizeof(buf),
                 "Firmware: %s\n"
                 "Panel: Waveshare 4.3B (800x480)\n"
                 "Controller: %s\n"
                 "WiFi AP: %s / %s\n"
                 "Web UI: http://%s/\n"
                 "Pressure Scale: %.0f bar",
                 BUILD_GIT_VERSION, controller->getSystemStateMessage().c_str(), WIFI_AP_SSID,
                 s.getWifiApPassword().c_str(),
                 (apActive ? WIFI_AP_IP.toString() : WiFi.localIP().toString()).c_str(), s.getPressureScaling());
        setLabelIfChanged(lblInfoText, buf);
    }

    // Brew confirm modal
    if (brewConfirmVisible) {
        lv_obj_clear_flag(confirmModal, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(confirmModal, LV_OBJ_FLAG_HIDDEN);
    }

    updateModeButtons();
}

void WidescreenUI::loop() {
    if (!uiBuilt) {
        buildLayout();
    }

    if (profilesDirty.load()) {
        reloadProfiles();
    }

    const unsigned long now = millis();
    const bool active = controller->isActive();
    if (active && (now - lastChartSampleMs >= CHART_SAMPLE_MS)) {
        lastChartSampleMs = now;
        sampleChart();
    }

    const unsigned long interval = active ? RERENDER_INTERVAL_MS : 1000;
    if (rerender.exchange(false) || (now - lastRenderMs >= interval)) {
        lastRenderMs = now;
        refreshUI();
    }

    lv_task_handler();
}

[[noreturn]] void WidescreenUI::loopTask(void *arg) {
    auto *ui = static_cast<WidescreenUI *>(arg);
    while (true) {
        ui->loop();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// Event callbacks
void WidescreenUI::onModeBtnClick(lv_event_t *e) {
    auto *ui = static_cast<WidescreenUI *>(lv_event_get_user_data(e));
    const int newMode = static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(lv_event_get_target(e))));
    ui->setInfoView(false);
    ui->mode = newMode;
    ui->controller->setMode(newMode);
    ui->rerender = true;
}

void WidescreenUI::onInfoBtnClick(lv_event_t *e) {
    auto *ui = static_cast<WidescreenUI *>(lv_event_get_user_data(e));
    ui->setInfoView(!ui->infoViewActive);
}

void WidescreenUI::onTempMinusClick(lv_event_t *e) {
    auto *ui = static_cast<WidescreenUI *>(lv_event_get_user_data(e));
    if (ui->mode == MODE_STEAM) {
        ui->controller->lowerSteamTemp();
    } else {
        ui->controller->lowerTemp();
    }
    ui->rerender = true;
}

void WidescreenUI::onTempPlusClick(lv_event_t *e) {
    auto *ui = static_cast<WidescreenUI *>(lv_event_get_user_data(e));
    if (ui->mode == MODE_STEAM) {
        ui->controller->raiseSteamTemp();
    } else {
        ui->controller->raiseTemp();
    }
    ui->rerender = true;
}

void WidescreenUI::onPrevProfileClick(lv_event_t *e) {
    static_cast<WidescreenUI *>(lv_event_get_user_data(e))->cycleProfile(-1);
}

void WidescreenUI::onNextProfileClick(lv_event_t *e) {
    static_cast<WidescreenUI *>(lv_event_get_user_data(e))->cycleProfile(1);
}

void WidescreenUI::onBrewBtnClick(lv_event_t *e) {
    auto *ui = static_cast<WidescreenUI *>(lv_event_get_user_data(e));
    if (ui->controller->isActive()) {
        ui->controller->deactivate();
        ui->controller->clear();
    } else {
        ui->controller->setMode(MODE_BREW);
        ui->controller->activate();
    }
    ui->rerender = true;
}

void WidescreenUI::onFlushBtnEvent(lv_event_t *e) {
    auto *ui = static_cast<WidescreenUI *>(lv_event_get_user_data(e));
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        ui->flushHeld = true;
        ui->controller->onFlush();
    } else if (ui->flushHeld) {
        ui->flushHeld = false;
        ui->controller->onFlushRelease();
    }
}

void WidescreenUI::onTareBtnClick(lv_event_t *e) {
    auto *ui = static_cast<WidescreenUI *>(lv_event_get_user_data(e));
    ui->pluginManager->trigger("scale:tare");
}

void WidescreenUI::onConfirmBrewYes(lv_event_t *e) {
    auto *ui = static_cast<WidescreenUI *>(lv_event_get_user_data(e));
    ui->brewConfirmVisible = false;
    ui->controller->activate(true);
    ui->rerender = true;
}

void WidescreenUI::onConfirmBrewNo(lv_event_t *e) {
    auto *ui = static_cast<WidescreenUI *>(lv_event_get_user_data(e));
    ui->brewConfirmVisible = false;
    ui->controller->cancelBrewConfirm();
    ui->rerender = true;
}

#endif // WAVESHARE_43B_WIDESCREEN
