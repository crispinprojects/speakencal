/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <cstdint>
#include <string>
#include <utility>

struct Event
{
    std::int64_t id = 0; // Useful later for SQLite/database-backed events.

    std::string date;     // YYYY-MM-DD
    std::string summary;  // Event title
    std::string description;
    std::string location;
    std::string start_time; // HH:MM or empty
    std::string end_time;   // HH:MM or empty

    bool all_day = true;

    // Example values:
    // 0 = none
    // 1 = yearly
    int recurrence_type = 0;

    Event() = default;

    Event(std::string date_, std::string summary_)
        : date(std::move(date_)), summary(std::move(summary_))
    {
    }
};
