/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once

#include <gtkmm.h>
#include <functional>
#include <string>

#include "event.h"

class EditEventDialog : public Gtk::Dialog
{
public:
    // original = the event as it existed before editing
    // updated  = the event as modified in the dialog
    using SaveCallback = std::function<void(const Event& original, const Event& updated)>;

    EditEventDialog(
        SaveCallback onSave,
        Gtk::Window& parent,
        const Event& initialEvent);

    ~EditEventDialog() override;

    void present();

    void set_initial_event(const Event& event);

private:
    Event originalEvent;
    SaveCallback save_callback;

    Gtk::Box vbox{Gtk::Orientation::VERTICAL};

    Gtk::Entry dateEntry;
    Gtk::Entry titleEntry;
    Gtk::Entry descriptionEntry;
    Gtk::Entry locationEntry;
    Gtk::Entry startTimeEntry;
    Gtk::Entry endTimeEntry;

    Gtk::Label allDayCheckLabel;
    Gtk::CheckButton allDayCheck;

    Gtk::DropDown recurrenceDropDown;
    Glib::RefPtr<Gtk::StringList> recurrenceOptions;

    Gtk::Box allDayRow{Gtk::Orientation::HORIZONTAL};

    void handle_response(int response);
    bool is_valid_time(const std::string& time);
    void update_time_sensitivity();
    void populate_ui_from_event(const Event& event);
};
