/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <gtkmm.h>
#include <functional>
#include <cctype>

#include "event.h"

class NewEventDialog : public Gtk::Dialog
{
public:
    using SaveCallback = std::function<void(const Event&)>;

    //NewEventDialog(SaveCallback onSave, Gtk::Window& parent);

    //constructor
    NewEventDialog(SaveCallback onSave,
                   Gtk::Window& parent,
                   std::string selectedDate);

    ~NewEventDialog() override;

    void present();
    void set_selected_date(const std::string& date);

    void reset_for_new_event(const std::string& date);

private:
    std::string selectedDate;
    Gtk::Label dateLabel;
    void handle_response(int response);
    SaveCallback save_callback;
    Gtk::Box vbox{Gtk::Orientation::VERTICAL};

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

    bool is_valid_time(const std::string& time);




};
