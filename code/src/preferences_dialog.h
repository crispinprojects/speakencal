/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <functional>
#include <gtkmm.h>
#include <string>

struct AppPreferences
{
    std::string event_colour;

    bool use_24_hour_speech = false;
    int speech_speed = 17;
    bool talk_at_startup = false;

    // New display preferences.
    bool display_description = false;
    bool display_end_time = false;

    // Tooltip preference.
    bool tooltips_enabled = true;

    static AppPreferences defaults();
};

class PreferencesDialog : public Gtk::Window
{
public:
    using Callback = std::function<void(const AppPreferences&)>;

    explicit PreferencesDialog(
        Gtk::Window& parent,
        const AppPreferences& initial,
        Callback onApplied);

    void set_values(const AppPreferences& theValues);

private:
    void setup_controls();
    void on_apply();
    void on_cancel();
    void on_choose_colour();
    void on_reset_all_toggled();
    void update_colour_display();

    AppPreferences values;
    Gdk::RGBA colour;
    Callback onApplied;

    Gtk::Box contentBox;
    Gtk::Box colourBox;
    Gtk::Box speedBox;
    Gtk::Box buttonBox;

    Gtk::Button colourButton;
    Gtk::Label colourLabel;

    Gtk::CheckButton use24Check;
    Gtk::CheckButton displayDescCheck;
    Gtk::CheckButton displayEndCheck;
    Gtk::CheckButton tooltipCheck;

    Gtk::SpinButton speedSpin;

    Gtk::CheckButton startupCheck;
    Gtk::Button resetAllButton;

    Gtk::Button applyButton;
    Gtk::Button cancelButton;

    Glib::RefPtr<Gtk::ColorDialog> colorDialog;

    bool resetGuard_ = false;
};
