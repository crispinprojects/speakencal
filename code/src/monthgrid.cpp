/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

/**
 * @file monthgrid.cpp
 * @brief Implementation of the MonthGrid calendar widget.
 * @details This file implements the monthly calendar grid used by SpeakenCal.
 *
 * The widget provides:
 * - Month and year navigation
 * - A 6x7 calendar grid
 * - Visual highlighting for:
 *   - Today
 *   - Days containing events
 *   - Out-of-month days
 * - Optional tooltips showing event details for a given date
 * - CSS-driven event-day coloring
 *
 * @author Alan Crispin
 * @date 2026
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


/**
 * @brief Constructs the MonthGrid widget.
 * @details Initialises the vertical box layout, CSS provider, navigation
 *          header, weekday header, and the 42-button day grid.
 *
 * The constructor:
 * - Adds the `monthgrid` CSS class.
 * - Creates and registers a GTK CSS provider.
 * - Loads the default event-day CSS color.
 * - Builds the navigation header with previous/next year and month controls.
 * - Builds the weekday header.
 * - Creates 42 calendar day buttons and attaches them to the grid.
 * - Sets the initial displayed date to today.
 * - Performs the initial grid rebuild.
 *
 * @param calendar Reference to the Calendar object used to query event data.
 * @param onDateSelected Callback invoked when a date is selected by the user.
 *
 * @see rebuild()
 * @see select_date()
 */
MonthGrid::MonthGrid(Calendar& calendar, DateCallback onDateSelected)
: Gtk::Box(Gtk::Orientation::VERTICAL),
calendar(calendar),
dateSelected(std::move(onDateSelected))
{
    add_css_class("monthgrid");

    monthCss_ = Gtk::CssProvider::create();

    if (auto display = Gdk::Display::get_default())
    {
        Gtk::StyleContext::add_provider_for_display(
            display,
            monthCss_,
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
        );
    }

    Gdk::RGBA defaultColor;
    defaultColor.set_rgba(1.0, 0.8, 0.4, 1.0);
    load_css(defaultColor);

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

/**
 * @brief Destructor for the MonthGrid class.
 * @details Performs default destruction behavior.
 */
MonthGrid::~MonthGrid() = default;

/**
 * @brief Formats a date as a `YYYY-MM-DD` string.
 * @details Builds a normalized date string from separate year, month, and day
 *          values.
 *
 * @param year Calendar year.
 * @param month Calendar month, 1 through 12.
 * @param day Calendar day, 1 through 31.
 * @return Date string in `YYYY-MM-DD` format.
 */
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

/**
 * @brief Builds tooltip text for a given date.
 * @details Queries the calendar for events on the supplied date and constructs
 *          a multi-line tooltip string.
 *
 * For each event, the tooltip includes:
 * - Event summary
 * - Location, if present
 * - Start time, if present
 *
 * @param date Calendar date in `YYYY-MM-DD` format.
 * @return Tooltip text, or an empty string if no events are present.
 *
 * @see calendar.eventsForDate()
 */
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

/**
 * @brief Refreshes the month grid.
 * @details Rebuilds the current month display using the currently stored
 *          year, month, and day values.
 *
 * @see rebuild()
 */
void MonthGrid::refresh()
{
    rebuild();
}

/**
 * @brief Navigates the grid to today's date.
 * @details Sets the internal year, month, and day values to the current local
 *          date and rebuilds the grid.
 *
 * @note This method does **not** invoke the date-selected callback.
 *
 * @see go_to_today()
 * @see rebuild()
 */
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

/**
 * @brief Navigates the grid to an explicit day, month, and year.
 * @details Validates the supplied date and, if valid, updates the internal
 *          date and rebuilds the grid.
 *
 * @param day Calendar day, 1 through 31.
 * @param month Calendar month, 1 through 12.
 * @param year Calendar year.
 *
 * @note This method does **not** invoke the date-selected callback.
 *
 * @see rebuild()
 */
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

/**
 * @brief Moves the displayed month back by one month.
 * @details Delegates to `add_months(-1)`.
 *
 * @see add_months()
 */
void MonthGrid::previous_month()
{
    add_months(-1);
}

/**
 * @brief Moves the displayed month forward by one month.
 * @details Delegates to `add_months(1)`.
 *
 * @see add_months()
 */
void MonthGrid::next_month()
{
    add_months(1);
}

/**
 * @brief Moves the displayed year back by one year.
 * @details Delegates to `add_years(-1)`.
 *
 * @see add_years()
 */
void MonthGrid::previous_year()
{
    add_years(-1);
}

/**
 * @brief Moves the displayed year forward by one year.
 * @details Delegates to `add_years(1)`.
 *
 * @see add_years()
 */
void MonthGrid::next_year()
{
    add_years(1);
}

/**
 * @brief Adds a delta to the current month.
 * @details Adjusts the current month by the supplied number of months,
 *          normalizing the result across year boundaries.
 *
 * After changing the month:
 * - The day is reset to `1`.
 * - The grid is rebuilt.
 * - The date-selected callback is invoked with the new date.
 *
 * @param delta Number of months to add. Use negative values to go backwards.
 *
 * @see rebuild()
 * @see dateSelected
 */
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

/**
 * @brief Adds a delta to the current year.
 * @details Adjusts the current year by the supplied number of years.
 *
 * After changing the year:
 * - The day is reset to `1`.
 * - The grid is rebuilt.
 *
 * @param delta Number of years to add. Use negative values to go backwards.
 *
 * @see rebuild()
 */
void MonthGrid::add_years(int delta)
{
    year += delta;
    day = 1;

    rebuild();
}

/**
 * @brief Returns the currently selected day.
 * @return Current day value.
 */
int MonthGrid::get_day() const
{
    return day;
}

/**
 * @brief Returns the currently selected month.
 * @return Current month value, 1 through 12.
 */
int MonthGrid::get_month() const
{
    return month;
}

/**
 * @brief Returns the currently selected year.
 * @return Current year value.
 */
int MonthGrid::get_year() const
{
    return year;
}

/**
 * @brief Returns the currently selected date.
 * @details Formats the internal year, month, and day values into a date string.
 *
 * @return Date string in `YYYY-MM-DD` format.
 *
 * @see make_date()
 */
std::string MonthGrid::get_selected_date() const
{
    return make_date(year, month, day);
}

/**
 * @brief Selects a date from a date string.
 * @details Validates the supplied `YYYY-MM-DD` date, updates the internal
 *          year/month/day state, rebuilds the grid, and notifies the
 *          date-selected callback.
 *
 * @param date Date string in `YYYY-MM-DD` format.
 *
 * @note If the date is invalid, the function returns without changing state.
 *
 * @see rebuild()
 * @see dateSelected
 */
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

/**
 * @brief Rebuilds the calendar grid for the current month.
 * @details Recalculates the 6x7 grid layout and updates each day button.
 *
 * The rebuild process:
 * - Sets the month and year labels.
 * - Computes the weekday offset for the first day of the month.
 * - Fills leading cells from the previous month.
 * - Fills trailing cells from the next month.
 * - Applies CSS classes for:
 *   - `out-of-month`
 *   - `today`
 *   - `event-day`
 * - Sets or clears tooltips for event days, based on the tooltip-enabled state.
 *
 * @see calendar.eventsForDate()
 * @see calendar.hasEventOnDate()
 * @see make_tooltip_for_date()
 */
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

            if (tooltipsEnabled_ && hasEvent)
            {
                button->set_tooltip_text(make_tooltip_for_date(dateStr));
            }
            else
            {
                button->set_tooltip_text("");
            }

            ++currentDay;
        }
    }
}

/**
 * @brief Navigates to today and notifies the selected-date callback.
 * @details Sets the internal date to today, rebuilds the grid, and invokes
 *          the date-selected callback.
 *
 * @see goto_today()
 * @see rebuild()
 * @see dateSelected
 */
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

/**
 * @brief Enables or disables event tooltips.
 * @param enabled `true` to enable tooltips, `false` to disable them.
 *
 * @see tooltips_enabled()
 * @see rebuild()
 */
void MonthGrid::set_tooltips_enabled(bool enabled)
{
    tooltipsEnabled_ = enabled;
}

/**
 * @brief Returns the current tooltip-enabled state.
 * @return `true` if tooltips are enabled, `false` otherwise.
 *
 * @see set_tooltips_enabled()
 */
bool MonthGrid::tooltips_enabled() const
{
    return tooltipsEnabled_;
}

/**
 * @brief Sets the highlight color for days containing events.
 * @details Updates the event-day color and reloads the widget CSS.
 *
 * @param color RGBA color to use for event-day highlighting.
 *
 * @see load_css()
 */
void MonthGrid::set_event_day_color(const Gdk::RGBA& color)
{
    load_css(color);
}

/**
 * @brief Loads the CSS styling for the month grid.
 * @details Generates and applies CSS rules for:
 * - Base calendar cell appearance
 * - Out-of-month cells
 * - Event-day cells, using the supplied color
 * - Today indicator outline
 *
 * @param color RGBA color used for the event-day background.
 *
 * @see set_event_day_color()
 */
void MonthGrid::load_css(const Gdk::RGBA& color)
{
    const std::string css =
    ".monthgrid button.cal-cell {"
    " border: none;"
    " border-radius: 0;"
    " margin: 1px;"
    " box-shadow: none;"
    " background-image: none;"
    "}"
    ".monthgrid button.out-of-month { opacity: 0.55; }"
    ".monthgrid button.event-day {"
    " background-image: none;"
    " background-color: " + color.to_string() + ";"
    " color: @theme_fg_color;"
    " font-weight: bold;"
    "}"
    ".monthgrid button.today {"
    " outline: 3px solid @theme_fg_color;"
    " outline-offset: -3px;"
    "}";

    monthCss_->load_from_string(css);
}

