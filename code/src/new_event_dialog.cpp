/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "new_event_dialog.h"
#include "date_utils.h"

#include <stdexcept>
#include <string>
#include <utility>
#include <cctype>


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

NewEventDialog::~NewEventDialog() = default;

// void NewEventDialog::set_selected_date(const std::string& date)
// {
//     selectedDate = date;
//     dateLabel.set_text(selectedDate);
// }

void NewEventDialog::set_selected_date(const std::string& date)
{
    reset_for_new_event(date);
}



void NewEventDialog::present()
{
    set_visible(true);
    Gtk::Window::present();
}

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

    // Event event;
    // event.date = selectedDate;
    // event.summary = summary;
    // event.all_day = true;

/*
    Event event;
    event.date = selectedDate;
    event.summary = titleEntry.get_text();
    //event.description = descriptionView.get_buffer()->get_text();
    event.description =descriptionEntry.get_text(); //keep it simple entry for now
    event.location = locationEntry.get_text();
    event.start_time = startTimeEntry.get_text();
    event.end_time = endTimeEntry.get_text();
    event.all_day = allDayCheck.get_active();
    //event.recurrence_type = recurrenceCombo.get_active_row_number() == 1 ? 1 : 0;*/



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


