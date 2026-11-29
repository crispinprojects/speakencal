/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once

#include <gtkmm.h>

#include <memory>
#include <string>
#include <vector>

#include "calendar.h"
#include "monthgrid.h"

class NewEventDialog;
class EditEventDialog;
class IEventRepository;

class CalendarWindow : public Gtk::Window
{
public:
    explicit CalendarWindow(std::shared_ptr<IEventRepository> repository);
    ~CalendarWindow() override;

private:
    void setup_menu();
    void show_new_event_dialog();
    void show_events_for_date(const std::string& date);
    void edit_selected_event();
    bool delete_selected_event();
    void speak_events();
    void speak_time();
    void show_about_dialog();
    void choose_event_day_color();

    void load_saved_settings();

    std::string selectedDate;
    std::string spoken_date(const std::string& date);

    // Keep a copy of the repository so the window can save/load settings.
    std::shared_ptr<IEventRepository> repository_;

    // ------------------------------------------------------------------
    // Model / widgets
    // ------------------------------------------------------------------

    Calendar calendar;
    MonthGrid monthGrid;

    // ------------------------------------------------------------------
    // Main window layout
    // ------------------------------------------------------------------

    Gtk::Box mainBox{Gtk::Orientation::VERTICAL};
    Gtk::Box menuBar{Gtk::Orientation::HORIZONTAL};

    Gtk::MenuButton fileMenu;
    Gtk::MenuButton eventMenu;
    Gtk::MenuButton calendarMenu;
    Gtk::MenuButton helpMenu;

    // ------------------------------------------------------------------
    // Event list
    // ------------------------------------------------------------------

    Gtk::Label eventsDateLabel;
    Gtk::ListBox eventList;
    Gtk::ScrolledWindow eventScroll;

    std::string currentEventsDate;
    std::vector<Event> displayedEvents;

    // ------------------------------------------------------------------
    // Dialogs
    // ------------------------------------------------------------------

    std::unique_ptr<NewEventDialog> newEventDialog;
    std::unique_ptr<EditEventDialog> editEventDialog;

    Gtk::AboutDialog about_dialog_;
    Gtk::HeaderBar about_header_bar_;
    Gtk::Label about_header_label_{"About"};

    Glib::RefPtr<Gtk::ColorDialog> colorDialog_;
    Gdk::RGBA eventDayColor_;
};



