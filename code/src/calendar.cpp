/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "calendar.h"
#include "date_utils.h"

#include <stdexcept>
#include <utility>
#include <iostream>



Calendar::Calendar(std::shared_ptr<IEventRepository> repo)
: repository(std::move(repo))
{
    if (!repository)
        throw std::invalid_argument("Calendar repository must not be null.");
}

void Calendar::load()
{
    repository->load();
}

void Calendar::save() const
{
    repository->save();
}

std::vector<Event> Calendar::events() const
{
    return repository->all_events();
}

// std::vector<Event> Calendar::eventsForDate(const std::string& date) const
// {
//     return repository->events_for_date(date);
// }
//
// bool Calendar::hasEventOnDate(const std::string& date) const
// {
//
//     //std::cerr << "DEBUG Calendar::hasEventOnDate: Grid date: [" << date << "]\n";
//     return repository->has_event_on_date(date);
// }

std::vector<Event> Calendar::eventsForDate(const std::string& date) const
{
    if (!date_utils::isValidDate(date))
        return {};

    std::vector<Event> matches;
    const std::string requestedMonthDay = date.substr(5, 5);

    for (const Event& event : repository->all_events())
    {
        const bool exactDate = event.date == date;

        const bool yearlyOccurrence =
        event.recurrence_type == 1 &&
        date_utils::isValidDate(event.date) &&
        event.date.substr(5, 5) == requestedMonthDay &&
        event.date <= date;

        if (exactDate || yearlyOccurrence)
            matches.push_back(event);
    }

    return matches;
}

bool Calendar::hasEventOnDate(const std::string& date) const
{
    return !eventsForDate(date).empty();
}


void Calendar::addEvent(const Event& event)
{
    // At the start of Calendar::addEvent:
    std::cerr << "Calendar::addEvent: "
    << event.date << " | " << event.summary << '\n';

    if (event.summary.empty())
        throw std::invalid_argument("Event title must not be empty.");

    if (!date_utils::isValidDate(event.date))
        throw std::invalid_argument("Event date must be a valid YYYY-MM-DD date.");

    repository->add_event(event);
}


void Calendar::updateEvent(const Event& original, const Event& updated)
{
    if (updated.summary.empty())
        throw std::invalid_argument("Event title must not be empty.");

    if (!date_utils::isValidDate(updated.date))
        throw std::invalid_argument("Event date must be a valid YYYY-MM-DD date.");

    if (!repository->update_event(original, updated))
        throw std::runtime_error("The selected event could not be found for editing.");
}


bool Calendar::removeEvent(const Event& event)
{
    return repository->remove_event(event);
}


bool Calendar::isValidDate(const std::string& date)
{
    return date_utils::isValidDate(date);
}
