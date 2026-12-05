/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

/**
 * @file new_event_dialog.cpp
 * @brief Implementation of the New Event dialog.
 * @details This file implements the modal dialog used to create a new
 *          calendar event.
 *
 * The dialog provides:
 * - Event title
 * - Event description
 * - Event location
 * - Start and end time
 * - All-day event option
 * - Recurrence option
 * - Validation before saving
 *
 * @author Alan Crispin
 * @date 2026
 */
#include "new_event_dialog.h"
#include "date_utils.h"

#include <stdexcept>
#include <string>
#include <utility>
#include <cctype>

/**
 * @brief Constructs the New Event dialog.
 * @details Creates a modal dialog for adding a new calendar event.
 *
 * The constructor:
 * - Sets the dialog title and modal behaviour.
 * - Adds Cancel and Add buttons.
 * - Builds the form controls.
 * - Connects the response signal to `handle_response()`.
 * - Resets the dialog for the initially selected date.
 *
 * @param onSave Callback invoked when the user confirms creation of the event.
 * @param parent Parent window for the dialog.
 * @param selectedDate Initial date for the new event, in `YYYY-MM-DD` format.
 *
 * @see reset_for_new_event()
 * @see handle_response()
 */
NewEventDialog::NewEventDialog(
    SaveCallback onSave,
    Gtk::Window& parent,
    std::string selectedDate)
: selectedDate(std::move(selectedDate)),
save_callback(std::move(onSave))
{
    set_title("New Event");
    set_transient_for(parent);
    set_modal(true);
    set_hide_on_close(true);
    set_default_size(360, 180);

    add_button("Cancel", Gtk::ResponseType::CANCEL);
    add_button("Add", Gtk::ResponseType::OK);
    set_default_response(Gtk::ResponseType::OK);

    vbox.set_margin(10);
    dateLabel.set_text(this->selectedDate);
    titleEntry.set_placeholder_text("Event Title");

    descriptionEntry.set_placeholder_text("Event Description");
    locationEntry.set_placeholder_text("Event Location");

    startTimeEntry.set_placeholder_text("Start Time HH:MM");
    endTimeEntry.set_placeholder_text("End Time HH:MM");

    allDayCheckLabel.set_text("All Day Event");

    recurrenceOptions = Gtk::StringList::create(
        std::vector<Glib::ustring>{"None", "Yearly"}
    );
    recurrenceDropDown.set_model(recurrenceOptions);
    recurrenceDropDown.set_selected(0);

    allDayRow.append(allDayCheckLabel);
    allDayRow.append(allDayCheck);

    vbox.append(dateLabel);
    vbox.append(titleEntry);
    vbox.append(descriptionEntry);
    vbox.append(locationEntry);
    vbox.append(startTimeEntry);
    vbox.append(endTimeEntry);
    vbox.append(allDayRow);
    vbox.append(recurrenceDropDown);

    get_content_area()->append(vbox);

    signal_response().connect(
        sigc::mem_fun(*this, &NewEventDialog::handle_response));

    reset_for_new_event(selectedDate);
}

/**
 * @brief Destructor for the NewEventDialog class.
 * @details Performs default destruction behavior.
 */
NewEventDialog::~NewEventDialog() = default;

/**
 * @brief Sets the selected date and resets the dialog for a new event.
 * @details Updates the selected date and clears all event fields so the dialog
 *          is ready for entering a new event.
 *
 * @param date Calendar date in `YYYY-MM-DD` format.
 *
 * @see reset_for_new_event()
 */
void NewEventDialog::set_selected_date(const std::string& date)
{
    reset_for_new_event(date);
}


/**
 * @brief Makes the New Event dialog visible.
 * @details Shows the dialog and requests that it be presented by the window
 *          manager.
 */
void NewEventDialog::present()
{
    set_visible(true);
    Gtk::Window::present();
}

/**
 * @brief Validates a time string in `HH:MM` format.
 * @details Checks that the supplied string has exactly the form `HH:MM` and
 *          that the hour and minute values are within range.
 *
 * @param time Time string to validate.
 * @return `true` if the time is valid, `false` otherwise.
 */
bool NewEventDialog::is_valid_time(const std::string& time)
{
    if (time.size() != 5 || time[2] != ':')
        return false;

    if (!std::isdigit(static_cast<unsigned char>(time[0])) ||
        !std::isdigit(static_cast<unsigned char>(time[1])) ||
        !std::isdigit(static_cast<unsigned char>(time[3])) ||
        !std::isdigit(static_cast<unsigned char>(time[4])))
        return false;

    const int hour = std::stoi(time.substr(0, 2));
    const int minute = std::stoi(time.substr(3, 2));

    return hour >= 0 && hour <= 23 &&
    minute >= 0 && minute <= 59;
}

/**
 * @brief Resets the dialog contents for a new event.
 * @details Clears all input fields and restores the default state:
 * - Selected date is updated.
 * - Title, description, and location are cleared.
 * - Start and end times are cleared.
 * - All-day option is disabled.
 * - Recurrence is set to `None`.
 *
 * @param date Calendar date in `YYYY-MM-DD` format.
 */
void NewEventDialog::reset_for_new_event(const std::string& date)
{
    selectedDate = date;
    dateLabel.set_text(selectedDate);

    titleEntry.set_text("");
    descriptionEntry.set_text("");
    locationEntry.set_text("");
    startTimeEntry.set_text("");
    endTimeEntry.set_text("");

    // Choose your default.
    // false = timed event by default
    // true  = all-day event by default
    allDayCheck.set_active(false);

    recurrenceDropDown.set_selected(0);
}

/**
 * @brief Handles the dialog response.
 * @details Processes the user response from the dialog buttons.
 *
 * If the response is not `OK`, the dialog is hidden.
 *
 * If the response is `OK`:
 * - The event title is validated.
 * - For timed events, the start and end times are validated.
 * - The recurrence type is read from the dropdown.
 * - The save callback is invoked with the newly created event.
 * - If saving succeeds, the dialog is hidden.
 *
 * @param response GTK response type.
 *
 * @see is_valid_time()
 * @see save_callback
 */
void NewEventDialog::handle_response(int response)
{
    if (response != Gtk::ResponseType::OK)
    {
        hide();
        return;
    }

    const std::string summary = titleEntry.get_text();
    //const std::string date = dateEntry.get_text();

    if (summary.empty())
    {
        auto alert = Gtk::AlertDialog::create();
        alert->set_message("Invalid event");
        alert->set_detail("Enter a title.");
        alert->set_buttons({"OK"});
        alert->set_default_button(0);
        alert->show(*this);
        return;
    }

    Event event;
    event.date = selectedDate;
    event.summary = titleEntry.get_text();
    event.description = descriptionEntry.get_text();
    event.location = locationEntry.get_text();
    event.all_day = allDayCheck.get_active();

    if (!event.all_day)
    {
        event.start_time = startTimeEntry.get_text();
        event.end_time = endTimeEntry.get_text();


        if (!is_valid_time(event.start_time) ||
            !is_valid_time(event.end_time))
        {
            // Show your validation alert and return.
            return;
        }
    }

    const auto selectedRecurrence = recurrenceDropDown.get_selected();
    event.recurrence_type = (selectedRecurrence == 1) ? 1 : 0;

    try
    {
        save_callback(event);
    }
    catch (const std::exception& ex)
    {
        auto alert = Gtk::AlertDialog::create();
        alert->set_message("Could not add event");
        alert->set_detail(ex.what());
        alert->set_buttons({"OK"});
        alert->set_default_button(0);
        alert->show(*this);
        return;
    }
    hide();
}

