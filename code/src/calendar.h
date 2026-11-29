/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include "event_repository.h"

#include <memory>
#include <string>
#include <vector>

class Calendar
{
public:
    explicit Calendar(std::shared_ptr<IEventRepository> repository);

    void load();
    void save() const;

    std::vector<Event> events() const;
    std::vector<Event> eventsForDate(const std::string& date) const;
    bool hasEventOnDate(const std::string& date) const;

    void addEvent(const Event& event);
    void updateEvent(const Event& original, const Event& updated);
    bool removeEvent(const Event& event);

    static bool isValidDate(const std::string& date);

private:
    std::shared_ptr<IEventRepository> repository;
};
