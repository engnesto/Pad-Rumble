// The settings window: an overall strength slider, then a checkbox and slider per effect.
#pragma once
#include "settings.h"
#include "XPLMDisplay.h"
#include "XPStandardWidgets.h"
#include "XPWidgets.h"

namespace padrumble {

class SettingsWindow {
public:
    // onChange runs after every edit.
    void show(Settings& settings, void (*onChange)()) {
        settings_ = &settings;
        onChange_ = onChange;
        if (!window_) create();
        refresh();
        XPShowWidget(window_);
        XPBringRootWidgetToFront(window_);
    }

    void destroy() {
        if (window_) XPDestroyWidget(window_, 1);
        window_ = nullptr;
    }

private:
    static constexpr int kWidth = 460, kRow = 26, kTop = 36;
    static constexpr int kHumAlways = kHumMax / kHumStep + 1;   // far right of the slider

    static SettingsWindow*& self() { static SettingsWindow* p = nullptr; return p; }

    void create() {
        self() = this;
        int sw = 0, sh = 0;
        XPLMGetScreenSize(&sw, &sh);
        const int height = kTop + kRow * (kFxCount + 4) + 44;
        left_ = (sw - kWidth) / 2;
        top_ = (sh + height) / 2;
        window_ = XPCreateWidget(left_, top_, left_ + kWidth, top_ - height, 0,
                                 "PadRumble settings", 1, nullptr, xpWidgetClass_MainWindow);
        XPSetWidgetProperty(window_, xpProperty_MainWindowHasCloseBoxes, 1);
        XPAddWidgetCallback(window_, handler);

        addRow(0, "Overall strength", masterSlider_, masterText_);
        for (int i = 0; i < kFxCount; ++i) {
            const int row = i + 1 + (i > kHum ? 2 : 0);      // two duration rows follow the hum
            const int y = rowTop(row);
            check_[i] = add(14, y, 30, "", xpWidgetClass_Button);
            XPSetWidgetProperty(check_[i], xpProperty_ButtonType, xpRadioButton);
            XPSetWidgetProperty(check_[i], xpProperty_ButtonBehavior, xpButtonBehaviorCheckBox);
            addRow(row, kFx[i].label, slider_[i], text_[i]);
        }
        addRow(kHum + 2, "    Hum after start", humSlider_, humText_);
        XPSetWidgetProperty(humSlider_, xpProperty_ScrollBarMin, 1);
        XPSetWidgetProperty(humSlider_, xpProperty_ScrollBarMax, kHumAlways);
        XPSetWidgetProperty(humSlider_, xpProperty_ScrollBarPageAmount, 3);
        addRow(kHum + 3, "    Hum after takeoff", takeoffSlider_, takeoffText_);
        XPSetWidgetProperty(takeoffSlider_, xpProperty_ScrollBarMax, kTakeoffMax / kTakeoffStep);
        XPSetWidgetProperty(takeoffSlider_, xpProperty_ScrollBarPageAmount, 1);
        addRow(kFxCount + 3, "Break every 15 s lasts", breakSlider_, breakText_);
        XPSetWidgetProperty(breakSlider_, xpProperty_ScrollBarMin, kBreakMin / kBreakStep);
        XPSetWidgetProperty(breakSlider_, xpProperty_ScrollBarMax, kBreakMax / kBreakStep);
        XPSetWidgetProperty(breakSlider_, xpProperty_ScrollBarPageAmount, 2);
        reset_ = add(kWidth / 2 - 70, rowTop(kFxCount + 4) - 6, kWidth / 2 + 70,
                     "Reset to defaults", xpWidgetClass_Button);
        XPSetWidgetProperty(reset_, xpProperty_ButtonType, xpPushButton);
        XPSetWidgetProperty(reset_, xpProperty_ButtonBehavior, xpButtonBehaviorPushButton);
    }

    int rowTop(int row) const { return top_ - kTop - row * kRow; }

    XPWidgetID add(int x1, int y, int x2, const char* text, XPWidgetClass cls) {
        return XPCreateWidget(left_ + x1, y, left_ + x2, y - 18, 1, text, 0, window_, cls);
    }

    void addRow(int row, const char* label, XPWidgetID& slider, XPWidgetID& text) {
        const int y = rowTop(row);
        add(36, y, 200, label, xpWidgetClass_Caption);
        slider = add(205, y, 395, "", xpWidgetClass_ScrollBar);
        XPSetWidgetProperty(slider, xpProperty_ScrollBarType, xpScrollBarTypeSlider);
        XPSetWidgetProperty(slider, xpProperty_ScrollBarMin, 0);
        XPSetWidgetProperty(slider, xpProperty_ScrollBarMax, kMaxPercent);
        XPSetWidgetProperty(slider, xpProperty_ScrollBarPageAmount, 10);
        text = add(402, y, 450, "", xpWidgetClass_Caption);
    }

    static void showPercent(XPWidgetID text, int percent) {
        char s[16];
        snprintf(s, sizeof s, "%d%%", percent);
        XPSetWidgetDescriptor(text, s);
    }

    void showTimes() {
        char s[16] = "Always";
        if (settings_->humSeconds > 0) snprintf(s, sizeof s, "%d s", settings_->humSeconds);
        XPSetWidgetDescriptor(humText_, s);
        snprintf(s, sizeof s, settings_->takeoffSeconds > 0 ? "%d s" : "Off", settings_->takeoffSeconds);
        XPSetWidgetDescriptor(takeoffText_, s);
        snprintf(s, sizeof s, "%.2f s", settings_->breakMs / 1000.0);
        XPSetWidgetDescriptor(breakText_, s);
    }

    void refresh() {
        XPSetWidgetProperty(humSlider_, xpProperty_ScrollBarSliderPosition,
                            settings_->humSeconds > 0 ? settings_->humSeconds / kHumStep : kHumAlways);
        XPSetWidgetProperty(takeoffSlider_, xpProperty_ScrollBarSliderPosition,
                            settings_->takeoffSeconds / kTakeoffStep);
        XPSetWidgetProperty(breakSlider_, xpProperty_ScrollBarSliderPosition, settings_->breakMs / kBreakStep);
        showTimes();
        XPSetWidgetProperty(masterSlider_, xpProperty_ScrollBarSliderPosition, settings_->master);
        showPercent(masterText_, settings_->master);
        for (int i = 0; i < kFxCount; ++i) {
            XPSetWidgetProperty(check_[i], xpProperty_ButtonState, settings_->on[i]);
            XPSetWidgetProperty(slider_[i], xpProperty_ScrollBarSliderPosition, settings_->percent[i]);
            showPercent(text_[i], settings_->percent[i]);
        }
    }

    bool handle(XPWidgetMessage msg, XPWidgetID source) {
        if (msg == xpMessage_CloseButtonPushed) {
            XPHideWidget(window_);
            return true;
        }
        if (msg == xpMsg_PushButtonPressed && source == reset_) {
            const bool enabled = settings_->enabled;
            *settings_ = Settings();
            settings_->enabled = enabled;
            refresh();
            onChange_();
            return true;
        }
        if (msg == xpMsg_ScrollBarSliderPositionChanged) {
            const int value = int(XPGetWidgetProperty(source, xpProperty_ScrollBarSliderPosition, nullptr));
            if (source == humSlider_) settings_->humSeconds = value >= kHumAlways ? 0 : value * kHumStep;
            if (source == takeoffSlider_) settings_->takeoffSeconds = value * kTakeoffStep;
            if (source == breakSlider_) settings_->breakMs = value * kBreakStep;
            showTimes();
            if (source == masterSlider_) { settings_->master = value; showPercent(masterText_, value); }
            for (int i = 0; i < kFxCount; ++i)
                if (source == slider_[i]) { settings_->percent[i] = value; showPercent(text_[i], value); }
            onChange_();
            return true;
        }
        if (msg == xpMsg_ButtonStateChanged) {
            for (int i = 0; i < kFxCount; ++i)
                if (source == check_[i])
                    settings_->on[i] = XPGetWidgetProperty(source, xpProperty_ButtonState, nullptr) != 0;
            onChange_();
            return true;
        }
        return false;
    }

    static int handler(XPWidgetMessage msg, XPWidgetID, intptr_t p1, intptr_t) {
        return self() && self()->handle(msg, reinterpret_cast<XPWidgetID>(p1)) ? 1 : 0;
    }

    Settings* settings_ = nullptr;
    void (*onChange_)() = nullptr;
    int left_ = 0, top_ = 0;
    XPWidgetID window_ = nullptr, reset_ = nullptr, masterSlider_ = nullptr, masterText_ = nullptr;
    XPWidgetID humSlider_ = nullptr, humText_ = nullptr, takeoffSlider_ = nullptr, takeoffText_ = nullptr;
    XPWidgetID breakSlider_ = nullptr, breakText_ = nullptr;
    XPWidgetID check_[kFxCount] = {}, slider_[kFxCount] = {}, text_[kFxCount] = {};
};

} // namespace padrumble
