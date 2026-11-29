/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once

#include <string>


namespace date_utils
{

inline bool isAllDigits(const std::string& s)
{
    if (s.empty())
        return false;

    for (char c : s)
    {
        if (c < '0' || c > '9')
            return false;
    }

    return true;
}

inline bool isValidDate(const std::string& date)
{
    if (date.size() != 10 || date[4] != '-' || date[7] != '-')
        return false;

    if (!isAllDigits(date.substr(0, 4)))
        return false;

    if (!isAllDigits(date.substr(5, 2)))
        return false;

    if (!isAllDigits(date.substr(8, 2)))
        return false;

    int year  = std::stoi(date.substr(0, 4));
    int month = std::stoi(date.substr(5, 2));
    int day   = std::stoi(date.substr(8, 2));

    if (month < 1 || month > 12)
        return false;

    int daysInMonth[] = {
        0, 31, 28, 31, 30, 31, 30, 31,
        31, 30, 31, 30, 31
    };

    if (month == 2)
    {
        bool leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
        if (leap)
            daysInMonth[2] = 29;
    }

    return day >= 1 && day <= daysInMonth[month];
}






} // namespace date_utils
