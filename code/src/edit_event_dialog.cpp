/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

/**
 * @file edit_event_dialog.cpp
 * @brief Implementation of the Edit Event dialog.
 * @details This file implements the modal dialog used to edit an existing
 *          calendar event.
 *
 * The dialog provides:
 * - Event date editing
 * - Event title editing
 * - Event description editing
 * - Event location editing
 * - Start and end time editing
 * - All-day event option
 * - Recurrence option
 * - Validation before saving
 *
 * @author Alan Crispin
 * @date 2026
 */
#include "edit_event_dialog.h"
#include "date_utils.h"

#include <cctype>
#include <exception>
#include <string>
#include <utility>
#include <vector>


/**
 * @brief Constructs the Edit Event dialog.
 * @details Creates a modal dialog for editing an existing calendar event.
 *
 * The constructor:
 * - Sets the dialog title and modal behaviour.
 * - Adds Cancel and Save buttons.
 * - Builds the form controls.
 * - Connects the all-day checkbox to time sensitivity updates.
 * - Connects the response signal to `handle_response()`.
 * - Populates the UI from the initial event.
 *
 * @param onSave Callback invoked when the user saves the updated event.
 * @param parent Parent window for the dialog.
 * @param initialEvent The event to edit.
 *
 * @see populate_ui_from_event()
 * @see handle_response()
 */
EditEventDialog::EditEventDialog(
    SaveCallback onSave,
    Gtk::Window& parent,
    const Event& initialEvent)
: originalEvent(initialEvent),
save_callback(std::move(onSave))
{
    set_title("Edit Event");
    set_transient_for(parent);
    set_modal(true);
    set_hide_on_close(true);
    set_default_size(380, 260);

    add_button("Cancel", Gtk::ResponseType::CANCEL);
    add_button("Save", Gtk::ResponseType::OK);
    set_default_response(Gtk::ResponseType::OK);

    vbox.set_margin(10);

    dateEntry.set_placeholder_text("YYYY-MM-DD");
    titleEntry.set_placeholder_text("Event Title");
    descriptionEntry.set_placeholder_text("Event Description");
    locationEntry.set_placeholder_text("Event Location");
    startTimeEntry.set_placeholder_text("Start Time HH:MM");
    endTimeEntry.set_placeholder_text("End Time HH:MM");

    allDayCheckLabel.set_text("All Day Event");

    recurrenceOptions = Gtk::StringList::create(
        std::vector<Glib::ustring>{ "None", "Yearly" }
    );

    recurrenceDropDown.set_model(recurrenceOptions);
    recurrenceDropDown.set_selected(0);

    allDayRow.append(allDayCheckLabel);
    allDayRow.append(allDayCheck);

    vbox.append(dateEntry);
    vbox.append(titleEntry);
    vbox.append(descriptionEntry);
    vbox.append(locationEntry);
    vbox.append(startTimeEntry);
    vbox.append(endTimeEntry);
    vbox.append(allDayRow);
    vbox.append(recurrenceDropDown);

    get_content_area()->append(vbox);

    allDayCheck.signal_toggled().connect(
        [this]
        {
            update_time_sensitivity();
        });

    signal_response().connect(
        sigc::mem_fun(*this, &EditEventDialog::handle_response));

    populate_ui_from_event(originalEvent);
}

/**
 * @brief Destructor for the EditEventDialog class.
 * @details Performs default destruction behavior.
 */
EditEventDialog::~EditEventDialog() = default;

/**
 * @brief Makes the Edit Event dialog visible.
 * @details Shows the dialog and requests that it be presented by the window
 *          manager.
 */
void EditEventDialog::present()
{
    set_visible(true);
    Gtk::Window::present();
}

/**
 * @brief Sets the event to be edited and refreshes the dialog contents.
 * @details Stores the supplied event as the original event and populates all
 *          dialog controls from it.
 *
 * @param event The event to load into the dialog.
 *
 * @see populate_ui_from_event()
 */
void EditEventDialog::set_initial_event(const Event& event)
{
    originalEvent = event;
    populate_ui_from_event(event);
}

/**
 * @brief Populates the dialog controls from an event.
 * @details Sets the UI values from the supplied event:
 * - Date
 * - Title
 * - Description
 * - Location
 * - Start and end time
 * - All-day state
 * - Recurrence type
 *
 * If the event is an all-day event, the time fields are cleared.
 *
 * @param event The event whose values should be displayed.
 *
 * @see update_time_sensitivity()
 */
void EditEventDialog::populate_ui_from_event(const Event& event)
{
    dateEntry.set_text(event.date);
    titleEntry.set_text(event.summary);
    descriptionEntry.set_text(event.description);
    locationEntry.set_text(event.location);

    if (event.all_day)
    {
        startTimeEntry.set_text("");
        endTimeEntry.set_text("");
    }
    else
    {
        startTimeEntry.set_text(event.start_time);
        endTimeEntry.set_text(event.end_time);
    }

    allDayCheck.set_active(event.all_day);

    recurrenceDropDown.set_selected(event.recurrence_type == 1 ? 1 : 0);

    update_time_sensitivity();
}

/**
 * @brief Updates the sensitivity of the time entry fields.
 * @details Enables the start and end time fields when the event is not an
 *          all-day event, and disables them when it is.
 *
 * @see allDayCheck
 * @see startTimeEntry
 * @see endTimeEntry
 */
void EditEventDialog::update_time_sensitivity()
{
    const bool timesEnabled = !allDayCheck.get_active();

    startTimeEntry.set_sensitive(timesEnabled);
    endTimeEntry.set_sensitive(timesEnabled);
}

/**
 * @brief Validates a time string in `HH:MM` format.
 * @details Checks that the supplied string has exactly the form `HH:MM` and
 *          that the hour and minute values are within range.
 *
 * @param time Time string to validate.
 * @return `true` if the time is valid, `false` otherwise.
 */
bool EditEventDialog::is_valid_time(const std::string& time)
{
    if (time.size() != 5 || time[2] != ':')
        return false;

    if (!std::isdigit(static_cast<unsigned char>(time[0])) ||
        !std::isdigit(static_cast<unsigned char>(time[1])) ||
        !std::isdigit(static_cast<unsigned char>(time[3])) ||
        !std::isdigit(static_cast<unsigned char>(time[4])))
    {
        return false;
    }

    const int hour = std::stoi(time.substr(0, 2));
    const int minute = std::stoi(time.substr(3, 2));

    return hour >= 0 && hour <= 23 &&
    minute >= 0 && minute <= 59;
}

/**
 * @brief Handles the dialog response.
 * @details Processes the user response from the dialog buttons.
 *
 * If the response is not `OK`, the dialog is hidden.
 *
 * If the response is `OK`:
 * - The save callback is checked.
 * - The updated event is constructed from the UI values.
 * - The original event id is preserved.
 * - All-day events clear the start and end times.
 * - Timed events validate the start and end times.
 * - The title and date are validated.
 * - The recurrence type is read from the dropdown.
 * - The save callback is invoked with the original and updated events.
 * - If saving succeeds, the dialog is hidden.
 *
 * @param response GTK response type.
 *
 * @see is_valid_time()
 * @see save_callback
 */
void EditEventDialog::handle_response(int response)
{
    if (response != Gtk::ResponseType::OK)
    {
        hide();
        return;
    }

    if (!save_callback)
    {
        auto alert = Gtk::AlertDialog::create();
        alert->set_message("No save callback");
        alert->set_detail("The edit dialog has no save handler.");
        alert->set_buttons({ "OK" });
        alert->set_default_button(0);
        alert->show(*this);
        return;
    }

    Event updated = originalEvent;

    // Preserve the id.
    // This is important for the later SQLite stage.
    updated.id = originalEvent.id;

    updated.date = dateEntry.get_text();
    updated.summary = titleEntry.get_text();
    updated.description = descriptionEntry.get_text();
    updated.location = locationEntry.get_text();
    updated.all_day = allDayCheck.get_active();

    if (updated.all_day)
    {
        updated.start_time = "";
        updated.end_time = "";
    }
    else
    {
        updated.start_time = startTimeEntry.get_text();
        updated.end_time = endTimeEntry.get_text();
    }

    updated.recurrence_type =
    (recurrenceDropDown.get_selected() == 1) ? 1 : 0;


    // ------------------------------------------------------------------
    // Validation
    // ------------------------------------------------------------------

    if (updated.summary.empty())
    {
        auto alert = Gtk::AlertDialog::create();
        alert->set_message("Invalid event");
        alert->set_detail("Enter a title.");
        alert->set_buttons({ "OK" });
        alert->set_default_button(0);
        alert->show(*this);
        return;
    }

    if (!date_utils::isValidDate(updated.date))
    {
        auto alert = Gtk::AlertDialog::create();
        alert->set_message("Invalid date");
        alert->set_detail("Use YYYY-MM-DD, for example 2026-01-31.");
        alert->set_buttons({ "OK" });
        alert->set_default_button(0);
        alert->show(*this);
        return;
    }

    if (!updated.all_day &&
        (!is_valid_time(updated.start_time) ||
        !is_valid_time(updated.end_time)))
    {
        auto alert = Gtk::AlertDialog::create();
        alert->set_message("Invalid time");
        alert->set_detail("Use HH:MM for both start and end time.");
        alert->set_buttons({ "OK" });
        alert->set_default_button(0);
        alert->show(*this);
        return;
    }


    // ------------------------------------------------------------------
    // Save
    // ------------------------------------------------------------------

    try
    {
        save_callback(originalEvent, updated);
        hide();
    }
    catch (const std::exception& ex)
    {
        auto alert = Gtk::AlertDialog::create();
        alert->set_message("Could not edit event");
        alert->set_detail(ex.what());
        alert->set_buttons({ "OK" });
        alert->set_default_button(0);
        alert->show(*this);
    }
}
