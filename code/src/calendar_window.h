/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <gtkmm.h>
//#include <giomm.h>
#include <memory>
#include <string>
#include <vector>


#include "calendar.h"
#include "monthgrid.h"
#include "synthesizer.h"
#include "dictionary.h"

#include "event_repository.h"
#include "settings_repository.h"
#include "preferences_dialog.h"
#include "information_dialog.h"


//forward declarations
class NewEventDialog;
class EditEventDialog;
class Calendar;
class MonthGrid;

class CalendarWindow : public Gtk::ApplicationWindow
{
public:
    explicit CalendarWindow(
        std::shared_ptr<IEventRepository> repository,
        std::shared_ptr<ISettingsRepository> settingsRepository);

    ~CalendarWindow() override;

    // Keep your existing public API if needed.
    void show_events_for_date(const std::string& date);

private:
    void setup_menu();
    void show_about_dialog();
    void show_info_dialog();
    void show_new_event_dialog();
    void edit_selected_event();
    bool delete_selected_event();
    void choose_event_day_color();

    void preferences();
    void show_preferences_dialog();
    void apply_preferences(const AppPreferences& preferences);

    void speak_events();
    void speak_time();

    void export_ical();
    void import_ical();
    void show_message(Gtk::Window& parent,const std::string& title, const std::string& message, Gtk::MessageType type);

    std::string spoken_date(const std::string& date);
    std::string spoken_event_time(const std::string& time, bool use24Hour) const;

    void load_settings();

    std::shared_ptr<IEventRepository> repository_;
    std::shared_ptr<ISettingsRepository> settingsRepository_;

    std::unique_ptr<InformationDialog> informationDialog;

    Calendar calendar;
    MonthGrid monthGrid;

    Gtk::Box mainBox{Gtk::Orientation::VERTICAL};
    Gtk::Box menuBar{Gtk::Orientation::HORIZONTAL};

    Gtk::MenuButton fileMenu;
    Gtk::MenuButton eventMenu;
    Gtk::MenuButton calendarMenu;
    Gtk::MenuButton helpMenu;

    Gtk::Label eventsDateLabel;
    Gtk::ListBox eventList;
    Gtk::ScrolledWindow eventScroll;

    std::vector<Event> displayedEvents;
    std::string selectedDate;
    std::string currentEventsDate;

    Gdk::RGBA eventDayColor;

    Glib::RefPtr<Gtk::ColorDialog> colorDialog;

    std::unique_ptr<NewEventDialog> newEventDialog;
    std::unique_ptr<EditEventDialog> editEventDialog;

    Gtk::AboutDialog about_dialog;
    Gtk::HeaderBar about_header_bar;

    // Preferences / speech settings.
    std::unique_ptr<PreferencesDialog> preferencesDialog;

    bool use24HourSpeech = false;
    int speechTempo = 17;
    bool talkAtStartup = false;


    bool displayDescription_ = false;
    bool displayEndTime = false;
    bool tooltipsEnabled = true;


    std::string getOrdinalStr(int day) const;
    std::string getCardinalStr(int number) const;
    std::string preprocess_text(const std::string& input);


    //std::string get_spoken_date(const std::string& date);
    std::string get_spoken_date(const std::string& date) const;
    std::string get_spoken_event_time(const std::string& time, bool use24Hour) const;

    //ical parser
    struct ICalDate
    {
        int year = 0;
        int month = 0;
        int day = 0;
        int hour = 0;
        int minute = 0;

        bool has_time = false;
        bool valid = false;
    };

    std::string trim(const std::string& text);
    std::string to_upper(std::string text);
    bool ends_with(const std::string& value, const std::string& suffix);
    bool parse_int(const std::string& text, int& result);
    std::vector<std::string> split(const std::string& text, char delimiter);
    std::string replace_all(std::string text,const std::string& from, const std::string& to);
    std::string escape_ical_value(const std::string& input);
    std::string unescape_ical_value(const std::string& input);
    std::vector<std::string> unfold_ical_lines(const std::string& text);
    bool parse_hhmm(const std::string& raw, int& hour, int& minute);
    bool parse_ical_date(const std::string& raw, ICalDate& result);
    std::string make_date_string(int year, int month, int day);
    std::string make_time_string(int hour, int minute);
    std::string ical_date_only(int year, int month, int day);
    std::string ical_datetime(int year, int month, int day, int hour, int minute);
    std::string ical_dtstamp();
    std::string fold_ical_line(const std::string& line);

    Dictionary* m_voiceDict;
    Synthesizer* m_engine;

};



