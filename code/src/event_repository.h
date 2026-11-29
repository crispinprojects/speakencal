/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "event.h"
#include <memory>
#include <string>
#include <vector>
//interface
class IEventRepository
{
public:
    virtual ~IEventRepository() = default;

    virtual void load() = 0;
    virtual void save() const = 0;

    virtual std::vector<Event> all_events() const = 0;
    virtual std::vector<Event> events_for_date(const std::string& date) const = 0;
    virtual bool has_event_on_date(const std::string& date) const = 0;

    virtual void add_event(const Event& event) = 0;
    virtual bool update_event(const Event& original, const Event& updated) = 0;
    virtual bool remove_event(const Event& event) = 0;

    //config settings
    virtual bool get_setting(const std::string& key, std::string& value) const = 0;
    virtual bool set_setting(const std::string& key, const std::string& value) = 0;


};
