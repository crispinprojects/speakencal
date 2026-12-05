/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once

#include <gtkmm.h>
#include <array>
#include <functional>
#include <string>

#include "calendar.h"

class MonthGrid : public Gtk::Box
{
public:
    using DateCallback = std::function<void(const std::string&)>;

    MonthGrid(Calendar& calendar, DateCallback onDateSelected);
    ~MonthGrid() override;

    void refresh();

    void goto_today();
    void goto_dmy(int day, int month, int year);

    void previous_month();
    void next_month();
    void previous_year();
    void next_year();

    int get_day() const;
    int get_month() const;
    int get_year() const;

    std::string get_selected_date() const;
    void go_to_today();

    void set_event_day_color(const Gdk::RGBA& color);

    void set_tooltips_enabled(bool enabled);
    bool tooltips_enabled() const;


private:
    void rebuild();
    void select_date(const std::string& date);
    void add_months(int delta);
    void add_years(int delta);

    static std::string make_date(int year, int month, int day);
    std::string make_tooltip_for_date(const std::string& date) const;

    Calendar& calendar;
    DateCallback dateSelected;

    Gtk::Box header{Gtk::Orientation::HORIZONTAL};

    Gtk::Button prevYearButton;
    Gtk::Button prevMonthButton;
    Gtk::Label monthLabel;
    Gtk::Button nextMonthButton;
    Gtk::Button nextYearButton;
    Gtk::Label yearLabel;

    Gtk::Box weekdayHeader{Gtk::Orientation::HORIZONTAL};
    Gtk::Grid grid;

    std::array<Gtk::Button*, 42> cells{};
    std::array<std::string, 42> cellDates{};

    int year = 0;
    int month = 0;
    int day = 0;

    bool tooltipsEnabled_ = true;


    Glib::RefPtr<Gtk::CssProvider> monthCss_;
    void load_css(const Gdk::RGBA& color);
};
