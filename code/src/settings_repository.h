/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <cstddef>
#include <string>

class ISettingsRepository
{
public:
    virtual ~ISettingsRepository() = default;

    virtual bool get_setting(const std::string& key, std::string& value) const = 0;
    virtual bool set_setting(const std::string& key, const std::string& value) = 0;

    // Convenience helpers.
    // These keep the UI code simpler and reduce string-parsing logic in CalendarWindow.

    std::string get_string(
        const std::string& key,
        const std::string& defaultValue) const
        {
            std::string value;
            if (get_setting(key, value))
                return value;

            return defaultValue;
        }

        bool get_bool(const std::string& key, bool defaultValue) const
        {
            std::string value;
            if (!get_setting(key, value))
                return defaultValue;

            if (value == "true" || value == "1" || value == "yes")
                return true;

            if (value == "false" || value == "0" || value == "no")
                return false;

            return defaultValue;
        }

        int get_int(const std::string& key, int defaultValue) const
        {
            std::string value;
            if (!get_setting(key, value))
                return defaultValue;

            try
            {
                std::size_t parsed = 0;
                const int result = std::stoi(value, &parsed);

                if (parsed != value.size())
                    return defaultValue;

                return result;
            }
            catch (...)
            {
                return defaultValue;
            }
        }

        bool set_string(const std::string& key, const std::string& value)
        {
            return set_setting(key, value);
        }

        bool set_bool(const std::string& key, bool value)
        {
            return set_setting(key, value ? "true" : "false");
        }

        bool set_int(const std::string& key, int value)
        {
            return set_setting(key, std::to_string(value));
        }
};
