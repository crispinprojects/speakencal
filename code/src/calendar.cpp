/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */

#include "calendar.h"
#include "date_utils.h"

#include <stdexcept>
#include <utility>
#include <iostream>

/**
 * @brief Constructs a Calendar facade over an event repository.
 * @details Provides a higher-level calendar interface for querying and
 *          modifying calendar events.
 *
 * @param repository Shared pointer to the underlying event repository.
 */
Calendar::Calendar(std::shared_ptr<IEventRepository> repo)
: repository(std::move(repo))
{
    if (!repository)
        throw std::invalid_argument("Calendar repository must not be null.");
}

/**
 * @brief Loads calendar data from the underlying repository.
 * @details Ensures the repository-backed calendar data is available for
 *          subsequent queries.
 */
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

/**
 * @brief Returns all events for a specific date.
 * @details Queries the calendar for events associated with the supplied date.
 *
 * @param date Calendar date in `YYYY-MM-DD` format.
 * @return A list of events occurring on the given date.
 */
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

/**
 * @brief Checks whether a date contains at least one event.
 * @details Used for visual highlighting of event days in the calendar grid.
 *
 * @param date Calendar date in `YYYY-MM-DD` format.
 * @return `true` if the date has at least one event, `false` otherwise.
 */
bool Calendar::hasEventOnDate(const std::string& date) const
{
    return !eventsForDate(date).empty();
}

/**
 * @brief Adds a new event to the calendar.
 * @details Stores a new event through the underlying repository or calendar
 *          storage layer.
 *
 * @param event The event to add.
 */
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

/**
 * @brief Updates an existing calendar event.
 * @details Applies changes from an updated event back onto the original event
 *          and persists the result.
 *
 * @param originalEvent The original event before modification.
 * @param updatedEvent The event containing the updated values.
 */
void Calendar::updateEvent(const Event& original, const Event& updated)
{
    if (updated.summary.empty())
        throw std::invalid_argument("Event title must not be empty.");

    if (!date_utils::isValidDate(updated.date))
        throw std::invalid_argument("Event date must be a valid YYYY-MM-DD date.");

    if (!repository->update_event(original, updated))
        throw std::runtime_error("The selected event could not be found for editing.");
}

/**
 * @brief Removes an event from the calendar.
 * @details Deletes the supplied event from the calendar data.
 *
 * @param event The event to remove.
 * @return `true` if the event was successfully removed, `false` otherwise.
 */
bool Calendar::removeEvent(const Event& event)
{
    return repository->remove_event(event);
}


bool Calendar::isValidDate(const std::string& date)
{
    return date_utils::isValidDate(date);
}
