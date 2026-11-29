/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "monthgrid.h"
#include "date_utils.h"

#include <chrono>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <iostream>
#include <string>

MonthGrid::MonthGrid(Calendar& calendar, DateCallback onDateSelected)
: Gtk::Box(Gtk::Orientation::VERTICAL),
calendar(calendar),
dateSelected(std::move(onDateSelected))
{
    add_css_class("monthgrid");

    monthCss_ = Gtk::CssProvider::create();
    monthCss_->load_from_string(R"(
        .monthgrid button.cal-cell {
            border: 1px solid rgba(0, 0, 0, 0.18);
            border-radius: 4px;
            margin: 1px;
        }
        .monthgrid button.out-of-month {
            opacity: 0.55;
        }
        .monthgrid button.event-day {
            background-image: none;
            background-color: #ffcc66;
            color: #202020;
            font-weight: bold;
            border: 2px solid #000000;
        }
        .monthgrid button.today {
            outline: 2px solid #2463eb;
            outline-offset: -2px;
        }
    )");

    if (auto display = Gdk::Display::get_default())
    {
        Gtk::StyleContext::add_provider_for_display(
            display,
            monthCss_,
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }

    // Navigation header
    header.set_spacing(6);
    prevYearButton.set_label("<<");
    prevMonthButton.set_label("<");
    nextMonthButton.set_label(">");
    nextYearButton.set_label(">>");

    prevYearButton.signal_clicked().connect([this] { previous_year(); });
    prevMonthButton.signal_clicked().connect([this] { previous_month(); });
    nextMonthButton.signal_clicked().connect([this] { next_month(); });
    nextYearButton.signal_clicked().connect([this] { next_year(); });

    prevYearButton.set_hexpand(false);
    prevMonthButton.set_hexpand(false);
    nextMonthButton.set_hexpand(false);
    nextYearButton.set_hexpand(false);
    monthLabel.set_hexpand(true);
    monthLabel.set_halign(Gtk::Align::CENTER);
    yearLabel.set_hexpand(true);
    yearLabel.set_halign(Gtk::Align::CENTER);

    header.append(prevYearButton);
    header.append(prevMonthButton);
    header.append(monthLabel);
    header.append(nextMonthButton);
    header.append(nextYearButton);
    header.append(yearLabel);
    append(header);

    // Weekday header
    static const char* weekdays[] = {
        "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"
    };

    for (auto weekday : weekdays)
    {
        auto* label = Gtk::make_managed<Gtk::Label>(weekday);
        label->set_hexpand(true);
        label->set_halign(Gtk::Align::CENTER);
        weekdayHeader.append(*label);
    }
    append(weekdayHeader);

    // Day grid
    grid.set_row_spacing(2);
    grid.set_column_spacing(2);
    grid.set_row_homogeneous(true);
    grid.set_column_homogeneous(true);
    grid.set_hexpand(true);
    grid.set_vexpand(true);
    append(grid);

    for (int i = 0; i < 42; ++i)
    {
        auto* button = Gtk::make_managed<Gtk::Button>("");
        button->add_css_class("cal-cell");
        button->set_hexpand(true);
        button->set_vexpand(true);

        const int row = i / 7;
        const int col = i % 7;
        grid.attach(*button, col, row, 1, 1);

        cells[i] = button;
        cellDates[i].clear();

        button->signal_clicked().connect([this, i] {
            select_date(cellDates[i]);
        });
    }

    // Start on today
    const auto today = std::chrono::year_month_day{
        std::chrono::floor<std::chrono::days>(
            std::chrono::system_clock::now())
    };

    year = static_cast<int>(today.year());
    month = static_cast<int>(static_cast<unsigned>(today.month()));
    day = static_cast<int>(static_cast<unsigned>(today.day()));

    rebuild();
}

MonthGrid::~MonthGrid() = default;
std::string MonthGrid::make_date(int year, int month, int day)
{
    const auto twoDigits = [](int value) {
        return value < 10 ? "0" + std::to_string(value)
        : std::to_string(value);
    };
    return std::to_string(year) + "-" +
    twoDigits(month) + "-" +
    twoDigits(day);
}
std::string MonthGrid::make_tooltip_for_date(const std::string& date) const
{
    auto events = calendar.eventsForDate(date);

    std::string tip;

    for (const auto& event : events)
    {
        if (!tip.empty())
            tip += "\n";

        tip += event.summary;

        if (!event.location.empty())
            tip += " @ " + event.location;

        if (!event.start_time.empty())
            tip += " (" + event.start_time + ")";
    }

    return tip;
}
void MonthGrid::refresh()
{
    rebuild();
}
void MonthGrid::goto_today()
{
    const auto today = std::chrono::year_month_day{
        std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now())
    };
    year  = static_cast<int>(today.year());
    month = static_cast<int>(static_cast<unsigned>(today.month()));
    day   = static_cast<int>(static_cast<unsigned>(today.day()));
    rebuild();
}
void MonthGrid::goto_dmy(int day, int month, int year)
{
    if (month < 1 || month > 12)
        return;
    if (day < 1)
        day = 1;
    const std::string date = make_date(year, month, day);
    if (!date_utils::isValidDate(date))
        return;
    this->year  = year;
    this->month = month;
    this->day   = day;
    rebuild();
}
void MonthGrid::previous_month()
{
    add_months(-1);
}
void MonthGrid::next_month()
{
    add_months(1);
}
void MonthGrid::previous_year()
{
    add_years(-1);
}
void MonthGrid::next_year()
{
    add_years(1);
}
void MonthGrid::add_months(int delta)
{
    // code that changes year/month/day.
    int m = month + delta;
    while (m < 1)
    {
        m += 12;
        --year;
    }
    while (m > 12)
    {
        m -= 12;
        ++year;
    }
    month = m;
    day = 1;
    rebuild();
    if (dateSelected)
        dateSelected(make_date(year, month, day));
}
void MonthGrid::add_years(int delta)
{
    year += delta;
    day = 1;

    rebuild();
}
int MonthGrid::get_day() const
{
    return day;
}
int MonthGrid::get_month() const
{
    return month;
}
int MonthGrid::get_year() const
{
    return year;
}
std::string MonthGrid::get_selected_date() const
{
    return make_date(year, month, day);
}
void MonthGrid::select_date(const std::string& date)
{
    if (!date_utils::isValidDate(date))
        return;
    year  = std::stoi(date.substr(0, 4));
    month = std::stoi(date.substr(5, 2));
    day   = std::stoi(date.substr(8, 2));
    rebuild();
    if (dateSelected)
        dateSelected(date);
}
void MonthGrid::rebuild()
{
    static const char* monthNames[] = {
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December"
    };
    const auto today = std::chrono::year_month_day{
        std::chrono::floor<std::chrono::days>(
            std::chrono::system_clock::now()
        )
    };
    const int todayYear  = static_cast<int>(today.year());
    const int todayMonth = static_cast<unsigned>(today.month());
    const int todayDay   = static_cast<unsigned>(today.day());
    const std::string todayDate = make_date(todayYear, todayMonth, todayDay);
    const std::chrono::year_month_day first{
        std::chrono::year{year},
        std::chrono::month{static_cast<unsigned>(month)},
        std::chrono::day{1}
    };
    // weekday encoding: Sunday = 0, Monday = 1, ..., Saturday = 6
    const int firstWeekday = static_cast<int>(
        std::chrono::weekday{
            std::chrono::sys_days{first}
        }.c_encoding()
    );
    // Convert to Monday-first offset: Monday = 0, ..., Sunday = 6.
    const int offset = (firstWeekday + 6) % 7;

    const std::chrono::year_month_day_last lastDay{
        first.year(),
        first.month() / std::chrono::last
    };
    const int daysInMonth = static_cast<unsigned>(lastDay.day());

    monthLabel.set_text(monthNames[month - 1]);
    yearLabel.set_text(std::to_string(year));
    int currentDay = 1 - offset;
    int i = 0;
    for (int row = 0; row < 6; ++row)
    {
        for (int col = 0; col < 7; ++col, ++i)
        {
            int actualDay = 0;
            int actualMonth = month;
            int actualYear = year;
            bool inCurrentMonth = true;
            if (currentDay <= 0)
            {
                // Previous month.
                inCurrentMonth = false;
                actualMonth = month - 1;
                actualYear = year;
                if (actualMonth < 1)
                {
                    actualMonth = 12;
                    --actualYear;
                }
                const std::chrono::year_month_day_last prevLastDay{
                    std::chrono::year{actualYear},
                    std::chrono::month{
                        static_cast<unsigned>(actualMonth)
                    } / std::chrono::last
                };
                const int daysInPrevMonth =
                static_cast<unsigned>(prevLastDay.day());
                actualDay = daysInPrevMonth + currentDay;
            }
            else if (currentDay > daysInMonth)
            {
                // Next month.
                inCurrentMonth = false;
                actualMonth = month + 1;
                actualYear = year;

                if (actualMonth > 12)
                {
                    actualMonth = 1;
                    ++actualYear;
                }
                actualDay = currentDay - daysInMonth;
            }
            else
            {
                actualDay = currentDay;
            }
            const std::string dateStr =
            make_date(actualYear, actualMonth, actualDay);
            cellDates[i] = dateStr;
            auto* button = cells[i];
            button->set_label(std::to_string(actualDay));
            button->remove_css_class("out-of-month");
            button->remove_css_class("today");
            button->remove_css_class("event-day");
            if (!inCurrentMonth)
                button->add_css_class("out-of-month");
            if (dateStr == todayDate)
                button->add_css_class("today");
            const bool hasEvent = calendar.hasEventOnDate(dateStr);
            if (hasEvent)
            {
                //std::cerr << "Event date matched: " << dateStr << '\n';
                button->add_css_class("event-day");
            }
            std::string tooltipText;
            if (hasEvent)
                tooltipText = make_tooltip_for_date(dateStr);
            button->set_tooltip_text(tooltipText);
            ++currentDay;
        }
    }
}
void MonthGrid::go_to_today()
{
    const auto today = std::chrono::year_month_day{
        std::chrono::floor<std::chrono::days>(
            std::chrono::system_clock::now()
        )
    };
    year  = static_cast<int>(today.year());
    month = static_cast<unsigned>(today.month());
    day   = static_cast<unsigned>(today.day());
    rebuild();
    if (dateSelected)
        dateSelected(make_date(year, month, day));
}

void MonthGrid::set_event_day_color(const Gdk::RGBA& color)
{
    load_css(color);
}

void MonthGrid::load_css(const Gdk::RGBA& color)
{
    const std::string css =
    ".monthgrid button.cal-cell {"
    " border: 1px solid rgba(0, 0, 0, 0.18);"
    " border-radius: 4px; margin: 1px;"
    "}"
    ".monthgrid button.out-of-month { opacity: 0.55; }"
    ".monthgrid button.event-day {"
    " background-image: none;"
    " background-color: " + color.to_string() + ";"
    " color: #202020; font-weight: bold;"
    " border: 2px solid #000000;"
    "}"
    ".monthgrid button.today {"
    " outline: 2px solid #2463eb; outline-offset: -2px;"
    "}";

    monthCss_->load_from_string(css);
}

