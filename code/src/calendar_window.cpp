/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "calendar_window.h"
#include "new_event_dialog.h"
#include "edit_event_dialog.h"

#include <algorithm>
#include <gdk/gdkkeysyms.h>
#include <giomm.h>
#include <iostream>
#include <string>
#include <utility>
#include <filesystem>

#include <array>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

CalendarWindow::CalendarWindow(std::shared_ptr<IEventRepository> repository)
: repository_(std::move(repository)),
calendar(repository_),
monthGrid(calendar, [this](const std::string& date) {
    show_events_for_date(date);
})
{
    set_title("Calendar Events");
    set_default_size(720, 680);

    mainBox.set_margin(10);
    set_child(mainBox);
    signal_close_request().connect(
        [this]() -> bool {
            if (auto app = get_application())
                app->quit();

            return true; // Stop GTK's default close handling.
        },
        false
    );
    setup_menu();
    mainBox.append(monthGrid);
    auto* eventsHeader = Gtk::make_managed<Gtk::Label>("Events");
    mainBox.append(*eventsHeader);

    eventsDateLabel.set_xalign(0.0);
    mainBox.append(eventsDateLabel);

    eventList.set_selection_mode(Gtk::SelectionMode::SINGLE);
    eventList.set_show_separators(true);
    eventList.set_placeholder(
        *Gtk::make_managed<Gtk::Label>("No events for this date."));
    eventScroll.set_vexpand(true);
    eventScroll.set_child(eventList);
    mainBox.append(eventScroll);

    // Default colour, used if no saved setting exists.
    eventDayColor_.set_rgba(1.0, 0.8, 0.4, 1.0);

    // Make sure tables exist, then load saved settings.
    calendar.load();
    load_saved_settings();
    monthGrid.refresh();

    colorDialog_ = Gtk::ColorDialog::create();

    // Show events for the initially selected date.
    show_events_for_date(monthGrid.get_selected_date());

    auto keyController = Gtk::EventControllerKey::create();
    keyController->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);

    keyController->signal_key_pressed().connect(
        [this](guint keyval, guint, Gdk::ModifierType) -> bool {
            if (keyval == GDK_KEY_Delete)
            {
                delete_selected_event();
                return true;
            }
            if (keyval == GDK_KEY_Home)
            {
                monthGrid.go_to_today();
                return true;
            }
            if (keyval == GDK_KEY_space)
            {
                speak_events();
                return true;
            }
            if (keyval == GDK_KEY_t || keyval == GDK_KEY_T)
            {
                speak_time();
                return true;
            }
            return false;
        },
        false
    );
    add_controller(keyController); // Attach to the CalendarWindow
}

CalendarWindow::~CalendarWindow() = default;

void CalendarWindow::setup_menu()
{
    menuBar.set_spacing(8);
    menuBar.set_hexpand(false);
    // ------------------------------------------------------------------
    // File menu
    // ------------------------------------------------------------------
    fileMenu.set_label("File");
    auto* filePopover = Gtk::make_managed<Gtk::Popover>();
    auto* fileBox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL);
    fileBox->set_spacing(4);
    fileBox->set_margin_top(6);
    fileBox->set_margin_bottom(6);
    fileBox->set_margin_start(6);
    fileBox->set_margin_end(6);
    auto* quitButton = Gtk::make_managed<Gtk::Button>("Quit");
    quitButton->signal_clicked().connect([this] {
        if (auto app = this->get_application())
            app->quit();
    });

    fileBox->append(*quitButton);
    filePopover->set_child(*fileBox);
    fileMenu.set_popover(*filePopover);
    // ------------------------------------------------------------------
    // Event menu
    // ------------------------------------------------------------------
    eventMenu.set_label("Event");
    auto* eventPopover = Gtk::make_managed<Gtk::Popover>();
    auto* eventBox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL);
    eventBox->set_spacing(4);
    eventBox->set_margin_top(6);
    eventBox->set_margin_bottom(6);
    eventBox->set_margin_start(6);
    eventBox->set_margin_end(6);
    auto* newEventButton = Gtk::make_managed<Gtk::Button>("New Event");
    newEventButton->signal_clicked().connect([this] {
        show_new_event_dialog();
    });
    auto* editEventButton = Gtk::make_managed<Gtk::Button>("Edit Event");
    editEventButton->signal_clicked().connect([this] {
        edit_selected_event();
    });
    auto* deleteEventButton = Gtk::make_managed<Gtk::Button>("Delete Event");
    deleteEventButton->signal_clicked().connect([this] {
        delete_selected_event();
    });
    auto* speakButton = Gtk::make_managed<Gtk::Button>("Speak Events");
    speakButton->signal_clicked().connect([this] {
        speak_events();
    });

    eventBox->append(*newEventButton);
    eventBox->append(*editEventButton);
    eventBox->append(*deleteEventButton);
    eventBox->append(*speakButton);
    eventPopover->set_child(*eventBox);
    eventMenu.set_popover(*eventPopover);
    //---------------------------------------------
    //Calendar menu
    //---------------------------------------------
    calendarMenu.set_label("Calendar");
    auto* calendarPopover = Gtk::make_managed<Gtk::Popover>();
    auto* calendarBox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL);
    calendarBox->set_spacing(4);
    calendarBox->set_margin_top(6);
    calendarBox->set_margin_bottom(6);
    calendarBox->set_margin_start(6);
    calendarBox->set_margin_end(6);
    auto* homeButton = Gtk::make_managed<Gtk::Button>("Goto Today");
    homeButton->signal_clicked().connect([this] {
        monthGrid.go_to_today();
    });
    auto* eventColourButton = Gtk::make_managed<Gtk::Button>("Event Colour");
    eventColourButton->signal_clicked().connect([this] {
        choose_event_day_color();
    });
    auto* speakTimeButton = Gtk::make_managed<Gtk::Button>("Speak Time");
    speakTimeButton->signal_clicked().connect([this] {
        speak_time();
    });
    calendarBox->append(*homeButton);
    calendarBox->append(*eventColourButton);
    calendarBox->append(*speakTimeButton);
    calendarPopover->set_child(*calendarBox);
    calendarMenu.set_popover(*calendarPopover);
   //----------------------------------------------
    //Help menu
    //---------------------------------------------
    helpMenu.set_label("Help");
    auto* helpPopover = Gtk::make_managed<Gtk::Popover>();
    auto* helpBox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL);
    helpBox->set_spacing(4);
    helpBox->set_margin_top(6);
    helpBox->set_margin_bottom(6);
    helpBox->set_margin_start(6);
    helpBox->set_margin_end(6);
    auto* aboutButton = Gtk::make_managed<Gtk::Button>("About");
    aboutButton->signal_clicked().connect([this] {
        show_about_dialog();
    });
    helpBox->append(*aboutButton);
    helpPopover->set_child(*helpBox);
    helpMenu.set_popover(*helpPopover);
    menuBar.append(fileMenu);
    menuBar.append(eventMenu);
    menuBar.append(calendarMenu);
    menuBar.append(helpMenu);
    mainBox.append(menuBar);
}
void CalendarWindow::show_about_dialog()
{
    about_dialog_.set_transient_for(*this);
    about_dialog_.set_modal(true);
    about_dialog_.set_hide_on_close(true);
    about_dialog_.set_program_name("speakcalendar");
    about_dialog_.set_title("About");
    about_dialog_.set_version("1.0.0");
    about_dialog_.set_comments("Alan Crispin 2026");
    gtk_header_bar_set_title_widget(about_header_bar_.gobj(), nullptr);
    about_dialog_.set_titlebar(about_header_bar_);
    about_dialog_.set_title("About Speaking Calendar");

    try
    {
        //image located in current working directory
        const auto image_path = std::filesystem::current_path() / "calendar.png";
        auto texture = Gdk::Texture::create_from_filename(image_path.string());
        about_dialog_.set_logo(texture);
    }
    catch (const Glib::Error& error)
    {
        std::cerr << "Could not load About logo: "
        << error.what() << '\n';
    }
    about_dialog_.present();
}
void CalendarWindow::show_new_event_dialog()
{
    if (!newEventDialog)
    {
        newEventDialog = std::make_unique<NewEventDialog>(
            [this](const Event& event) {
                calendar.addEvent(event);
                monthGrid.refresh();
                show_events_for_date(event.date);
            },
            *this,
            selectedDate
        );
    }
    // Always reset before showing, even if the dialog already exists.
    newEventDialog->reset_for_new_event(selectedDate);
    newEventDialog->present();
}

void CalendarWindow::show_events_for_date(const std::string& date)
{
    eventList.remove_all(); // gtkmm 4.12+, including 4.18
    selectedDate = date;  // Remember the clicked date.
    currentEventsDate = date;
    displayedEvents = calendar.eventsForDate(date);
    // Sort by start time, then summary.
    std::sort(
        displayedEvents.begin(),
              displayedEvents.end(),
              [](const Event& a, const Event& b) {
                  if (a.start_time != b.start_time)
                      return a.start_time < b.start_time;

                  return a.summary < b.summary;
              }
    );
    eventsDateLabel.set_text(date);
    eventList.remove_all();
    for (const auto& event : displayedEvents)
    {
        std::string text = event.summary;
        if (!event.location.empty())
        {
            text += " @ ";
            text += event.location;
        }
        if (!event.start_time.empty())
        {
            text += " (";
            text += event.start_time;
            text += ")";
        }
        auto* label = Gtk::make_managed<Gtk::Label>(text);
        label->set_xalign(0.0);
        label->set_wrap(true);
        label->set_margin(8);
        auto* row = Gtk::make_managed<Gtk::ListBoxRow>();
        row->set_child(*label);
        row->set_activatable(false);
        eventList.append(*row);
    }
}
void CalendarWindow::edit_selected_event()
{
    auto* row = eventList.get_selected_row();
    if (!row)
        return;
    const int index = row->get_index();
    if (index < 0 ||
        static_cast<std::size_t>(index) >= displayedEvents.size())
    {
        return;
    }
    const Event original = displayedEvents[static_cast<std::size_t>(index)];

    if (!editEventDialog)
    {
        editEventDialog = std::make_unique<EditEventDialog>(
            [this](const Event& originalEvent, const Event& updatedEvent)
            {
                calendar.updateEvent(originalEvent, updatedEvent);

                monthGrid.refresh();
                show_events_for_date(updatedEvent.date);
            },
            *this,
            original
        );
    }
    else
    {
        editEventDialog->set_initial_event(original);
    }

    editEventDialog->present();
}
bool CalendarWindow::delete_selected_event()
{
    auto* row = eventList.get_selected_row();

    if (!row)
        return false;
    const int index = row->get_index();
    if (index < 0 ||
        static_cast<std::size_t>(index) >= displayedEvents.size())
    {
        return false;
    }
    const Event event = displayedEvents[static_cast<std::size_t>(index)];

    if (!calendar.removeEvent(event))
        return false;
    show_events_for_date(currentEventsDate);
    monthGrid.refresh();

    return true;
}

void CalendarWindow::choose_event_day_color()
{
    colorDialog_->choose_rgba(
        *this,
        eventDayColor_,
        [this](const Glib::RefPtr<Gio::AsyncResult>& result)
        {
            try
            {
                eventDayColor_ = colorDialog_->choose_rgba_finish(result);

                // Update the visible month grid immediately.
                monthGrid.set_event_day_color(eventDayColor_);

                // Persist the selected colour.
                const std::string colorString = eventDayColor_.to_string();

                if (repository_ &&
                    repository_->set_setting("event_colour", colorString))
                {
                    // Saved successfully.
                }
                else
                {
                    std::cerr << "Could not save event day color.\n";
                }
            }
            catch (const Gtk::DialogError&)
            {
                // The chooser was cancelled.
            }
            catch (const Glib::Error& error)
            {
                std::cerr << "Color selection failed: "
                << error.what() << '\n';
            }
        });
}

std::string CalendarWindow::spoken_date(const std::string& date)
{
    if (date.size() != 10 || date[4] != '-' || date[7] != '-')
    {
        return date;
    }
    try
    {
        const int year  = std::stoi(date.substr(0, 4));
        const int month = std::stoi(date.substr(5, 2));
        const int day   = std::stoi(date.substr(8, 2));

        if (month < 1 || month > 12 || day < 1 || day > 31)
        {
            return date;
        }
        const std::chrono::year_month_day ymd{
            std::chrono::year{year},
            std::chrono::month{static_cast<unsigned int>(month)},
            std::chrono::day{static_cast<unsigned int>(day)}
        };
        if (!ymd.ok())
        {
            return date;
        }
        static const std::array<const char*, 12> monthNames{
            "January",   "February",  "March",
            "April",     "May",       "June",
            "July",      "August",    "September",
            "October",   "November",  "December"
        };
        static const std::array<const char*, 32> dayOrdinals{
            "",                          // 0, unused for valid dates
            "first",                     // 1
            "second",                    // 2
            "third",                     // 3
            "fourth",                    // 4
            "fifth",                     // 5
            "sixth",                     // 6
            "seventh",                   // 7
            "eighth",                    // 8
            "ninth",                     // 9
            "tenth",                     // 10
            "eleventh",                  // 11
            "twelfth",                   // 12
            "thirteenth",                // 13
            "fourteenth",                // 14
            "fifteenth",                 // 15
            "sixteenth",                 // 16
            "seventeenth",               // 17
            "eighteenth",                // 18
            "nineteenth",                // 19
            "twentieth",                 // 20
            "twenty-first",              // 21
            "twenty-second",             // 22
            "twenty-third",              // 23
            "twenty-fourth",             // 24
            "twenty-fifth",              // 25
            "twenty-sixth",              // 26
            "twenty-seventh",            // 27
            "twenty-eighth",             // 28
            "twenty-ninth",              // 29
            "thirtieth",                 // 30
            "thirty-first"               // 31
        };

        // Day-first,  e.g. "twenty-ninth November 2026"
        return std::string(dayOrdinals[day]) + " " +
        monthNames[month - 1] + " " +
        std::to_string(year);
    }
    catch (...)
    {
        return date;
    }
}
void CalendarWindow::speak_events()
{
    std::string speech = spoken_date(currentEventsDate);

    for (const auto& event : displayedEvents)
    {
        if (event.summary.empty())
            continue;

        speech += ". " + event.summary;

        if (!event.all_day && !event.start_time.empty())
            speech += ", at " + event.start_time;

        if (!event.location.empty())
            speech += ", at " + event.location;
    }
    try
    {
        //auto process = Gio::Subprocess::create({"espeak", speech});
        auto process = Gio::Subprocess::create(
            {"espeak", "-s", "165", "-p", "20", "-k", "20", "-g", "4", speech});

    }
    catch (const Glib::Error& error)
    {
        std::cerr << "Could not start espeak: "
        << error.what() << '\n';
    }
}

void CalendarWindow::speak_time()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t time = std::chrono::system_clock::to_time_t(now);

    std::tm localTime{};
    if (localtime_r(&time, &localTime) == nullptr)
    {
        std::cerr << "Could not get the local time.\n";
        return;
    }

    int hour = localTime.tm_hour % 12;
    if (hour == 0)
        hour = 12;

    std::ostringstream speech;
    speech << "The time is " << hour << ':'
    << std::setfill('0') << std::setw(2) << localTime.tm_min
    << (localTime.tm_hour < 12 ? " AM." : " PM.");

    try
    {
        auto process = Gio::Subprocess::create(
            {"espeak", "-s", "165", "-p", "20", "-k", "20", "-g", "4",
                speech.str()});
    }
    catch (const Glib::Error& error)
    {
        std::cerr << "Could not start espeak: "
        << error.what() << '\n';
    }
}

//config settings
void CalendarWindow::load_saved_settings()
{
    if (!repository_)
        return;

    std::string storedColor;

    if (repository_->get_setting("event_colour", storedColor))
    {
        try
        {
            Gdk::RGBA savedColor;

            if (savedColor.set(storedColor))
            {
                eventDayColor_ = savedColor;
            }
            else
            {
                std::cerr << "Invalid saved event day color: "
                << storedColor << '\n';
            }
        }
        catch (const Glib::Error& error)
        {
            std::cerr << "Could not parse saved event day color: "
            << error.what() << '\n';
        }
    }

    // Apply either the saved colour or the default colour.
    monthGrid.set_event_day_color(eventDayColor_);
}


