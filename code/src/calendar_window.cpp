/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

/**
 * @file calendar_window.cpp
 * @brief Implementation of the main SpeakenCal calendar window.
 * @details This file implements the primary GTK window for SpeakenCal, including
 *          calendar display, event list management, iCalendar import/export,
 *          preferences handling, keyboard shortcuts, and speech synthesis.
 * @author Alan Crispin
 * @date 2026
 */

#include "calendar_window.h"
#include "new_event_dialog.h"
#include "edit_event_dialog.h"
#include "settings_repository.h"
#include "preferences_dialog.h"
#include "information_dialog.h"

#include <gdk/gdkkeysyms.h>
#include <giomm.h>
#include <iostream>
#include <string>
#include <filesystem>
#include <array>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <locale>
#include <cctype>
#include <memory>

/**
 * @brief Constructs the main SpeakenCal calendar window.
 * @details Creates the window layout, attaches the month grid, event list,
 *          menu bar, speech engine, keyboard controller, and initial settings.
 *
 * The constructor performs the following high-level steps:
 * - Sets the window title and default size.
 * - Initialises the speech synthesizer and voice dictionary.
 * - Builds the main UI container and month grid.
 * - Connects the close request signal to application shutdown.
 * - Builds the menu bar.
 * - Configures the event list and scrollable area.
 * - Loads persisted settings.
 * - Refreshes the month grid and initially visible event list.
 * - Installs global keyboard shortcuts.
 * - Optionally speaks events at startup if enabled.
 *
 * @param repository Shared pointer to the event repository used for calendar
 *                   event persistence and queries.
 * @param settingsRepository Shared pointer to the settings repository used for
 *                           persisting and retrieving user preferences.
 *
 * @see setup_menu()
 * @see load_settings()
 * @see show_events_for_date()
 */
CalendarWindow::CalendarWindow(
    std::shared_ptr<IEventRepository> repository,
    std::shared_ptr<ISettingsRepository> settingsRepository)
: repository_(std::move(repository)),
settingsRepository_(std::move(settingsRepository)),
calendar(repository_),
monthGrid(calendar, [this](const std::string& date) {
    show_events_for_date(date);
})
{
    set_title("SpeakenCal");
    set_default_size(800, 600);

    // Setup synthesizer
    m_engine = new Synthesizer();
    m_voiceDict = new Dictionary();
    //speechTempo=1.7f;
    speechTempo=17;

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
    eventDayColor.set_rgba(1.0, 0.8, 0.4, 1.0);

    // Make sure tables exist, then load saved settings.
    calendar.load();
    load_settings();
    monthGrid.refresh();

    colorDialog = Gtk::ColorDialog::create();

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

   //speechTempo =17;


    if (talkAtStartup){
        //std::cout<<"talk at startup called"<<std::endl;
        speak_events();
    }

}

/**
 * @brief Destructor for the CalendarWindow class.
 * @details Releases owned speech synthesis resources.
 *
 * @note This destructor deletes the speech engine and voice dictionary
 *       allocated in the constructor.
 */
CalendarWindow::~CalendarWindow()  // = default;
{
    delete m_engine;
    delete m_voiceDict;
}

/**
 * @brief Builds and populates the application menu bar.
 * @details Creates the File, Event, Calendar, and Help menus using GTK4
 *          popover menus.
 *
 * The menu bar is appended to the main window layout.
 *
 * Menu contents:
 * - File:
 *   - Export iCalendar
 *   - Import iCalendar
 *   - Quit
 * - Event:
 *   - New Event
 *   - Edit Event
 *   - Delete Event
 * - Calendar:
 *   - Goto Today
 *   - Speak Events
 *   - Speak Time
 *   - Preferences
 * - Help:
 *   - About
 *
 * @see export_ical()
 * @see import_ical()
 * @see show_new_event_dialog()
 * @see edit_selected_event()
 * @see delete_selected_event()
 * @see speak_events()
 * @see speak_time()
 * @see preferences()
 * @see show_about_dialog()
 */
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

    auto* exportIcalButton = Gtk::make_managed<Gtk::Button>("Export ical");
    exportIcalButton->signal_clicked().connect([this] {
        export_ical();
    });

    auto* importIcalButton = Gtk::make_managed<Gtk::Button>("Import ical");
    importIcalButton->signal_clicked().connect([this] {
        import_ical();
    });

    fileBox->append(*exportIcalButton);
    fileBox->append(*importIcalButton);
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

    eventBox->append(*newEventButton);
    eventBox->append(*editEventButton);
    eventBox->append(*deleteEventButton);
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
    auto* speakEventsButton = Gtk::make_managed<Gtk::Button>("Speak Events");
    speakEventsButton->signal_clicked().connect([this] {
        speak_events();
    });
    auto* speakTimeButton = Gtk::make_managed<Gtk::Button>("Speak Time");
    speakTimeButton->signal_clicked().connect([this] {
        speak_time();
    });

    auto* preferencesButton = Gtk::make_managed<Gtk::Button>("Preferences");
    preferencesButton->signal_clicked().connect([this] {
        preferences();
    });

    calendarBox->append(*homeButton);
    calendarBox->append(*speakEventsButton);
    calendarBox->append(*speakTimeButton);
    calendarBox->append(*preferencesButton);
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
    auto* infoButton = Gtk::make_managed<Gtk::Button>("Information");
    infoButton->signal_clicked().connect([this] {
        show_info_dialog();
    });
    auto* aboutButton = Gtk::make_managed<Gtk::Button>("About");
    aboutButton->signal_clicked().connect([this] {
        show_about_dialog();
    });
    helpBox->append(*infoButton);
    helpBox->append(*aboutButton);
    helpPopover->set_child(*helpBox);
    helpMenu.set_popover(*helpPopover);


    menuBar.append(fileMenu);
    menuBar.append(eventMenu);
    menuBar.append(calendarMenu);
    menuBar.append(helpMenu);
    mainBox.append(menuBar);
}

/**
 * @brief Displays the About dialog.
 * @details Presents a modal About dialog for SpeakenCal and attempts to load
 *          an application logo from the current working directory.
 *
 * The dialog shows the program name, version, author comment, and logo image
 * when available.
 *
 * @note The current implementation also speaks a short test string before
 *       presenting the dialog.
 *
 * @see speak_events()
 * @see speak_time()
 */
void CalendarWindow::show_about_dialog()
{
    std::string speakTestStr="speakencal";
    m_engine->speak(speakTestStr,m_voiceDict,static_cast<float>(speechTempo) / 10.0f);

    about_dialog.set_transient_for(*this);
    about_dialog.set_modal(true);
    about_dialog.set_hide_on_close(true);
    about_dialog.set_program_name("speakencal");
    about_dialog.set_comments("SpeakenCal is a GTK4 desktop speaking calendar.\nAlan Crispin 2026");
    gtk_header_bar_set_title_widget(about_header_bar.gobj(), nullptr);
    about_dialog.set_titlebar(about_header_bar);
    about_dialog.set_title("About SpeakenCal");

    try
    {
        //image located in current working directory
        const auto image_path = std::filesystem::current_path() / "speakencal.png";
        auto texture = Gdk::Texture::create_from_filename(image_path.string());
        about_dialog.set_logo(texture);
    }
    catch (const Glib::Error& error)
    {
        std::cerr << "Could not load About logo: "
        << error.what() << '\n';
    }
    about_dialog.present();
}

/**
 * @brief Opens the New Event dialog.
 * @details Creates the NewEventDialog on first use and reuses it on subsequent
 *          calls. The dialog is reset for the currently selected date before
 *          being presented.
 *
 * When the user confirms a new event:
 * - The event is added to the calendar.
 * - The month grid is refreshed.
 * - The event list is updated for the event date.
 *
 * @see show_events_for_date()
 */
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

/**
 * @brief Populates the event list for a specific calendar date.
 * @details Clears the current event list, loads events for the supplied date,
 *          sorts them, and renders them into the list box.
 *
 * Event display is affected by user preferences:
 * - Description may be included if enabled.
 * - End time may be included if enabled.
 * - Location is appended when present.
 *
 * Events are sorted by:
 * 1. Start time
 * 2. Summary text
 *
 * @param date Calendar date in `YYYY-MM-DD` format.
 *
 * @see displayedEvents
 * @see speak_events()
 */
void CalendarWindow::show_events_for_date(const std::string& date)
{
    eventList.remove_all();

    selectedDate = date;
    currentEventsDate = date;

    //std::cout<<"date = "<<date<<std::endl;

    std::string displayDate = date;

    if (date.size() == 10 && date[4] == '-' && date[7] == '-')
    {
        displayDate = date.substr(8, 2) + "-" +
        date.substr(5, 2) + "-" +
        date.substr(0, 4);
    }

    eventsDateLabel.set_text(displayDate);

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

    //eventsDateLabel.set_text(date);

    for (const auto& event : displayedEvents)
    {
        std::string text = event.summary;

        // Optional description.
        if (displayDescription_ && !event.description.empty())
        {
            text += ", ";
            text += event.description;
        }

        // Location.
        if (!event.location.empty())
        {
            text += " @ ";
            text += event.location;
        }

        // Time.
        std::string timePart;

        if (!event.start_time.empty())
            timePart = event.start_time;

        if (displayEndTime && !event.end_time.empty())
        {
            if (timePart.empty())
                timePart = event.end_time;
            else
                timePart += "-" + event.end_time;
        }

        if (!timePart.empty())
        {
            text += " (";
            text += timePart;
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

/**
 * @brief Opens the Edit Event dialog for the currently selected event.
 * @details Retrieves the selected row from the event list, maps it back to
 *          the corresponding event in `displayedEvents`, and presents the
 *          EditEventDialog.
 *
 * The dialog is created on first use and reused thereafter.
 *
 * When the user confirms changes:
 * - The event is updated in the calendar.
 * - The month grid is refreshed.
 * - The event list is updated for the updated event date.
 *
 * @note If no event is selected, or the selected row is out of range,
 *       this function returns without action.
 *
 * @see editEventDialog
 * @see displayedEvents
 */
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

/**
 * @brief Deletes the currently selected event.
 * @details Retrieves the selected event from the event list and removes it
 *          from the calendar repository.
 *
 * On success:
 * - The event list is refreshed for the current date.
 * - The month grid is refreshed.
 *
 * @return `true` if a selected event was successfully deleted, `false` otherwise.
 *
 * @note The function returns `false` if no event is selected or if the
 *       selected row does not map to a valid event index.
 *
 * @see calendar.removeEvent()
 * @see show_events_for_date()
 */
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

/**
 * @brief Presents a color chooser to select the event day highlight color.
 * @details Allows the user to choose a color for days that contain events.
 *
 * On successful selection:
 * - The month grid color is updated immediately.
 * - The selected color is persisted via the settings repository.
 *
 * @note This method uses the `colorDialog` member and is typically intended
 *       for interactive color selection.
 *
 * @see monthGrid.set_event_day_color()
 * @see settingsRepository_
 */
void CalendarWindow::choose_event_day_color()
{
    colorDialog->choose_rgba(
        *this,
        eventDayColor,
        [this](const Glib::RefPtr<Gio::AsyncResult>& result)
        {
            try
            {
                eventDayColor = colorDialog->choose_rgba_finish(result);

                // Update the visible month grid immediately.
                monthGrid.set_event_day_color(eventDayColor);

                // Persist the selected colour.
                if (!settingsRepository_ ||
                    !settingsRepository_->set_string(
                        "event_colour",
                        eventDayColor.to_string()))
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



/**
 * @brief Entry point for opening the Preferences dialog.
 * @details This method is used by the menu system to show the application
 *          preferences window.
 *
 * @see show_preferences_dialog()
 */
void CalendarWindow::preferences()
{
    show_preferences_dialog();
}

/**
 * @brief Loads persisted application settings.
 * @details Applies default settings first, then overwrites them with values
 *          read from the settings repository when available.
 *
 * Settings loaded include:
 * - Event day color
 * - 24-hour speech mode
 * - Speech speed
 * - Talk at startup
 * - Display description
 * - Display end time
 * - Tooltips enabled
 *
 * The loaded settings are applied to the month grid and related UI state.
 *
 * @see apply_preferences()
 * @see show_preferences_dialog()
 */
void CalendarWindow::load_settings()
{
    // Defaults.
    eventDayColor.set_rgba(1.0, 0.8, 0.4, 1.0);

    use24HourSpeech = false;
    //speechTempo = 165;
    talkAtStartup = false;

    displayDescription_ = false;
    displayEndTime = false;

    tooltipsEnabled = true;

    if (!settingsRepository_)
    {
        monthGrid.set_tooltips_enabled(tooltipsEnabled);
        monthGrid.set_event_day_color(eventDayColor);
        return;
    }

    std::string storedColor;

    if (settingsRepository_->get_setting("event_colour", storedColor))
    {
        Gdk::RGBA savedColor;

        if (savedColor.set(storedColor))
        {
            eventDayColor = savedColor;
        }
        else
        {
            std::cerr << "Invalid saved event day color: "
            << storedColor << '\n';
        }
    }

    use24HourSpeech =
    settingsRepository_->get_bool("use_24_hour_speech", false);

    speechTempo =settingsRepository_->get_int("speech_speed", 17);

    talkAtStartup = settingsRepository_->get_bool("talk_at_startup", false);

    displayDescription_ =
    settingsRepository_->get_bool("display_description", false);

    displayEndTime = settingsRepository_->get_bool("display_end_time", false);

    tooltipsEnabled = settingsRepository_->get_bool("tooltips_enabled", true);

    // Apply settings to the UI.
    monthGrid.set_event_day_color(eventDayColor);
    monthGrid.set_tooltips_enabled(tooltipsEnabled);
}

/**
 * @brief Shows the Preferences dialog.
 * @details Creates the PreferencesDialog on first use and reuses it on
 *          subsequent calls.
 *
 * The dialog is populated with the current in-memory preferences before
 * being shown.
 *
 * @see apply_preferences()
 * @see preferences()
 */
void CalendarWindow::show_preferences_dialog()
{
    AppPreferences current;

    current.event_colour = eventDayColor.to_string();

    current.use_24_hour_speech = use24HourSpeech;
    current.speech_speed = speechTempo;
    current.talk_at_startup = talkAtStartup;

    current.display_description = displayDescription_;
    current.display_end_time = displayEndTime;

    current.tooltips_enabled = tooltipsEnabled;

    if (!preferencesDialog)
    {
        preferencesDialog = std::make_unique<PreferencesDialog>(
            *this,
            current,
            [this](const AppPreferences& preferences)
            {
                apply_preferences(preferences);
            });
    }
    else
    {
        preferencesDialog->set_values(current);
    }

    preferencesDialog->present();
}

/**
 * @brief Applies and persists a new set of application preferences.
 * @details Updates the in-memory application state, applies changes to the UI,
 *          and saves the values through the settings repository.
 *
 * The speech speed is clamped to the range `5` through `25`.
 *
 * After applying preferences:
 * - The month grid color and tooltip state are updated.
 * - The month grid is refreshed.
 * - The event list is refreshed for the current date.
 *
 * @param preferences The new preference values to apply and store.
 *
 * @note If the settings repository is unavailable, or if any save operation
 *       fails, an error is written to standard error.
 *
 * @see load_settings()
 * @see show_preferences_dialog()
 */
void CalendarWindow::apply_preferences(const AppPreferences& preferences)
{
    bool ok = true;

    Gdk::RGBA color;

    if (color.set(preferences.event_colour))
    {
        eventDayColor = color;
    }
    else
    {
        std::cerr << "Invalid event colour from preferences.\n";
        ok = false;
    }

    int speed = preferences.speech_speed;

    if (speed < 5)
        speed = 5;

    if (speed > 25)
        speed = 25;

    use24HourSpeech = preferences.use_24_hour_speech;
    speechTempo = speed;

    std::cout<<"apply_preferences: speed = "<< speechTempo<<std::endl;

    talkAtStartup = preferences.talk_at_startup;

    displayDescription_ = preferences.display_description;
    displayEndTime = preferences.display_end_time;

    tooltipsEnabled = preferences.tooltips_enabled;

    // Apply immediately.
    monthGrid.set_event_day_color(eventDayColor);
    monthGrid.set_tooltips_enabled(tooltipsEnabled);

    if (!settingsRepository_)
    {
        std::cerr << "No settings repository available.\n";
        ok = false;
    }
    else
    {
        if (!settingsRepository_->set_string(
            "event_colour",
            eventDayColor.to_string()))
        {
            ok = false;
        }

        if (!settingsRepository_->set_bool(
            "use_24_hour_speech",
            use24HourSpeech))
        {
            ok = false;
        }

        if (!settingsRepository_->set_int("speech_speed", speechTempo))
        {
            ok = false;
        }

        if (!settingsRepository_->set_bool(
            "talk_at_startup",
            talkAtStartup))
        {
            ok = false;
        }

        if (!settingsRepository_->set_bool(
            "display_description",
            displayDescription_))
        {
            ok = false;
        }

        if (!settingsRepository_->set_bool(
            "display_end_time",
            displayEndTime))
        {
            ok = false;
        }

        if (!settingsRepository_->set_bool(
            "tooltips_enabled",
            tooltipsEnabled))
        {
            ok = false;
        }
    }

    // Refresh UI parts that depend on these settings.
    monthGrid.refresh();
    show_events_for_date(currentEventsDate);

    if (!ok)
    {
        std::cerr << "Some settings could not be saved.\n";
    }
}


/**
 * @brief Displays a modal message dialog.
 * @details Presents a simple OK-only message box to the user.
 *
 * @param parent Parent window for the dialog.
 * @param title Window title for the message dialog.
 * @param message Text content to display.
 * @param type GTK message type, such as info or warning.
 *
 * @see Gtk::MessageDialog
 */
void CalendarWindow::show_message(
    Gtk::Window& parent,
    const std::string& title,
    const std::string& message,
    Gtk::MessageType type)
{
    Gtk::MessageDialog dialog(
        parent,
        Glib::ustring(message),
                              false,             // use_markup
                              type,              // message type
                              Gtk::ButtonsType::OK,
                              true               // modal
    );

    dialog.set_title(Glib::ustring(title));
    dialog.present();
}

/**
 * @brief Exports calendar events to an iCalendar file.
 * @details Opens a GTK save file dialog and exports all events from the
 *          repository to a `.ics` or `.ical` file.
 *
 * The export process:
 * - Validates repository availability.
 * - Lets the user choose a save location.
 * - Appends `.ics` if the chosen filename has no iCalendar extension.
 * - Writes a VCALENDAR object containing VEVENT entries.
 * - Escapes text values.
 * - Folds long lines according to iCalendar conventions.
 * - Uses UTC for `DTSTAMP`.
 *
 * @note This function is asynchronous because it relies on the GTK file
 *       dialog and completion callback.
 *
 * @see repository_
 * @see escape_ical_value()
 * @see fold_ical_line()
 */
void CalendarWindow::export_ical()
{
    if (!repository_)
    {
        show_message(
            *this,
            "Export iCalendar",
            "No event repository is available.",
            Gtk::MessageType::WARNING
        );
        return;
    }

    auto dialog = Gtk::FileDialog::create();
    dialog->set_title("Export iCalendar");
    dialog->set_accept_label("Save");

    auto filter = Gtk::FileFilter::create();
    filter->set_name("iCalendar files");
    filter->add_pattern("*.ics");
    filter->add_pattern("*.ical");

    auto filters = Gio::ListStore<Gtk::FileFilter>::create();
    filters->append(filter);
    dialog->set_filters(filters);
    dialog->set_default_filter(filter);

    dialog->save(
        *this,
        [this, dialog](const Glib::RefPtr<Gio::AsyncResult>& result)
        {
            try
            {
                auto file = dialog->save_finish(result);
                if (!file)
                    return;

                const std::string filename = file->get_path();
                if (filename.empty())
                {
                    show_message(
                        *this,
                        "Export iCalendar",
                        "Could not determine the save location.",
                        Gtk::MessageType::WARNING
                    );
                    return;
                }

                // Small local helpers keep this function independent of
                // undeclared project-specific iCalendar helpers.
                auto escape_value = [](const std::string& value)
                {
                    std::string escaped;
                    escaped.reserve(value.size());

                    for (char ch : value)
                    {
                        switch (ch)
                        {
                            case '\\': escaped += "\\\\"; break;
                            case ';':  escaped += "\\;";  break;
                            case ',':  escaped += "\\,";  break;
                            case '\n': escaped += "\\n";  break;
                            case '\r': break;
                            default:   escaped += ch;     break;
                        }
                    }
                    return escaped;
                };

                // RFC 5545 line folding: continuation lines begin with a
                // single space. This counts bytes, which is suitable for
                // ASCII text; non-ASCII UTF-8 folding needs byte-aware care.
                auto write_property = [](std::ostream& out,
                                         const std::string& line)
                {
                    constexpr std::size_t limit = 75;
                    std::size_t pos = 0;
                    bool continuation = false;

                    while (pos < line.size())
                    {
                        const std::size_t room = continuation
                        ? limit - 1
                        : limit;
                        const std::size_t count =
                        std::min(room, line.size() - pos);

                        if (continuation)
                            out << ' ';

                        out.write(line.data() + pos,
                                  static_cast<std::streamsize>(count));
                        out << "\r\n";
                        pos += count;
                        continuation = true;
                    }

                    if (line.empty())
                        out << "\r\n";
                };

                auto parse_date = [](const std::string& text,
                                     int& year, int& month, int& day)
                {
                    if (text.size() != 10 ||
                        text[4] != '-' || text[7] != '-')
                        return false;

                    try
                    {
                        year = std::stoi(text.substr(0, 4));
                        month = std::stoi(text.substr(5, 2));
                        day = std::stoi(text.substr(8, 2));
                    }
                    catch (...)
                    {
                        return false;
                    }

                    return month >= 1 && month <= 12 &&
                    day >= 1 && day <= 31;
                };

                auto parse_time = [](const std::string& text,
                                     int& hour, int& minute)
                {
                    if (text.size() != 5 || text[2] != ':')
                        return false;

                    try
                    {
                        hour = std::stoi(text.substr(0, 2));
                        minute = std::stoi(text.substr(3, 2));
                    }
                    catch (...)
                    {
                        return false;
                    }

                    return hour >= 0 && hour <= 23 &&
                    minute >= 0 && minute <= 59;
                };

                auto format_date = [](int year, int month, int day)
                {
                    std::ostringstream out;
                    out.imbue(std::locale::classic());
                    out << std::setfill('0')
                    << std::setw(4) << year
                    << std::setw(2) << month
                    << std::setw(2) << day;
                    return out.str();
                };

                auto format_datetime =
                [&format_date](int year, int month, int day,
                               int hour, int minute)
                {
                    std::ostringstream out;
                    out << format_date(year, month, day)
                    << 'T'
    << std::setfill('0')
    << std::setw(2) << hour
    << std::setw(2) << minute
    << "00";
    return out.str();
                };

                std::time_t now = std::time(nullptr);
                std::tm utc_tm{};
                #ifdef _WIN32
                gmtime_s(&utc_tm, &now);
                #else
                gmtime_r(&now, &utc_tm);
                #endif

                std::ostringstream stamp_stream;
                stamp_stream << std::put_time(&utc_tm, "%Y%m%dT%H%M%SZ");
                const std::string dtstamp = stamp_stream.str();

                repository_->load();
                const auto events = repository_->all_events();

                // Add the extension if the chosen filename has neither.
                std::string output_filename = filename;
                auto ends_with = [](const std::string& value,
                                    const std::string& suffix)
                {
                    return value.size() >= suffix.size() &&
                    value.compare(value.size() - suffix.size(),
                                  suffix.size(), suffix) == 0;
                };

                if (!ends_with(output_filename, ".ics") &&
                    !ends_with(output_filename, ".ical"))
                {
                    output_filename += ".ics";
                }

                std::ofstream out(
                    output_filename,
                    std::ios::binary | std::ios::trunc
                );

                if (!out)
                {
                    show_message(
                        *this,
                        "Export iCalendar",
                        "Could not open the file for writing.",
                        Gtk::MessageType::WARNING
                    );
                    return;
                }

                out << "BEGIN:VCALENDAR\r\n"
                << "VERSION:2.0\r\n"
                << "PRODID:-//SpeakenCal//gtkmm 4.18//EN\r\n"
                << "CALSCALE:GREGORIAN\r\n";

                for (std::size_t i = 0; i < events.size(); ++i)
                {
                    const Event& event = events[i];

                    int year = 0;
                    int month = 0;
                    int day = 0;
                    if (!parse_date(event.date, year, month, day))
                        continue;

                    out << "BEGIN:VEVENT\r\n";

                    std::string uid =
                    (event.id != 0)
                    ? std::to_string(event.id)
                    : "auto";
                    uid += "-" + event.date + "-" + std::to_string(i);
                    write_property(out, "UID:" + escape_value(uid));
                    write_property(out, "DTSTAMP:" + dtstamp);

                    write_property(
                        out,
                        "SUMMARY:" + escape_value(
                            event.summary.empty()
                            ? "Untitled event"
                            : event.summary
                        )
                    );

                    if (event.all_day)
                    {
                        write_property(
                            out,
                            "DTSTART;VALUE=DATE:" +
                            format_date(year, month, day)
                        );
                    }
                    else
                    {
                        int hour = 0;
                        int minute = 0;

                        if (!event.start_time.empty() &&
                            !parse_time(event.start_time, hour, minute))
                        {
                            hour = 0;
                            minute = 0;
                        }

                        write_property(
                            out,
                            "DTSTART:" +
                            format_datetime(year, month, day, hour, minute)
                        );

                        int end_hour = 0;
                        int end_minute = 0;
                        if (!event.end_time.empty() &&
                            parse_time(event.end_time, end_hour, end_minute))
                        {
                            write_property(
                                out,
                                "DTEND:" +
                                format_datetime(
                                    year, month, day, end_hour, end_minute
                                )
                            );
                        }
                    }

                    if (!event.location.empty())
                    {
                        write_property(
                            out,
                            "LOCATION:" + escape_value(event.location)
                        );
                    }

                    if (!event.description.empty())
                    {
                        write_property(
                            out,
                            "DESCRIPTION:" + escape_value(event.description)
                        );
                    }

                    if (event.recurrence_type == 1)
                        write_property(out, "RRULE:FREQ=YEARLY");
                    else if (event.recurrence_type == 2)
                        write_property(out, "RRULE:FREQ=MONTHLY");
                    else if (event.recurrence_type == 3)
                        write_property(out, "RRULE:FREQ=WEEKLY");

                    out << "END:VEVENT\r\n";
                }

                out << "END:VCALENDAR\r\n";
                out.close();

                if (!out)
                {
                    show_message(
                        *this,
                        "Export iCalendar",
                        "Failed while writing the iCalendar file.",
                        Gtk::MessageType::WARNING
                    );
                    return;
                }

                show_message(
                    *this,
                    "Export iCalendar",
                    "Calendar exported successfully.",
                    Gtk::MessageType::INFO
                );
            }
            catch (const Gtk::DialogError&)
            {
                // The user cancelled or closed the chooser.
            }
            catch (const Glib::Error& error)
            {
                show_message(
                    *this,
                    "Export iCalendar",
                    std::string("Could not export iCalendar file: ") +
                    error.what(),
                             Gtk::MessageType::WARNING
                );
            }
            catch (const std::exception& error)
            {
                show_message(
                    *this,
                    "Export iCalendar",
                    std::string("Export failed: ") + error.what(),
                             Gtk::MessageType::WARNING
                );
            }
        }
    );
}


/**
 * @brief Removes leading and trailing whitespace from a string.
 * @details Trims characters considered whitespace by `std::isspace`.
 *
 * @param text Input string to trim.
 * @return A new string with leading and trailing whitespace removed.
 */
std::string CalendarWindow::trim(const std::string& text)
{
    std::size_t begin = 0;
    while (begin < text.size() &&
        std::isspace(static_cast<unsigned char>(text[begin])))
    {
        ++begin;
    }

    std::size_t end = text.size();
    while (end > begin &&
        std::isspace(static_cast<unsigned char>(text[end - 1])))
    {
        --end;
    }

    return text.substr(begin, end - begin);
}

/**
 * @brief Converts a string to uppercase.
 * @details Uses `std::toupper` on each character.
 *
 * @param text Input string to convert.
 * @return A new string with characters converted to uppercase where possible.
 *
 * @note Behavior may be locale-dependent depending on the active C/C++ locale.
 */
std::string CalendarWindow::to_upper(std::string text)
{
    for (char& c : text)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));

    return text;
}

/**
 * @brief Checks whether a string ends with a given suffix.
 * @param value The string to inspect.
 * @param suffix The suffix to search for at the end of `value`.
 * @return `true` if `value` ends with `suffix`, otherwise `false`.
 */
bool CalendarWindow::ends_with(const std::string& value, const std::string& suffix)
{
    if (suffix.size() > value.size())
        return false;

    return value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
}

/**
 * @brief Parses an integer from a string.
 * @details Attempts to parse the entire string as a base-10 integer.
 *
 * @param text String containing the integer value.
 * @param result Output parameter receiving the parsed integer.
 * @return `true` if the entire string was parsed successfully, `false` otherwise.
 */
bool CalendarWindow::parse_int(const std::string& text, int& result)
{
    if (text.empty())
        return false;

    try
    {
        std::size_t pos = 0;
        result = std::stoi(text, &pos);
        return pos == text.size();
    }
    catch (...)
    {
        return false;
    }
}

/**
 * @brief Splits a string into parts using a delimiter character.
 * @details Splits on every occurrence of the delimiter.
 *
 * @param text Input string to split.
 * @param delimiter Character used as the split point.
 * @return Vector of string fragments in the order they appear.
 *
 * @note Empty segments are preserved. For example, splitting `"a,,b"` on `','`
 *       yields `["a", "", "b"]`.
 */
std::vector<std::string> CalendarWindow::split(const std::string& text, char delimiter)
{
    std::vector<std::string> parts;
    std::string current;

    for (char c : text)
    {
        if (c == delimiter)
        {
            parts.push_back(current);
            current.clear();
        }
        else
        {
            current.push_back(c);
        }
    }

    parts.push_back(current);
    return parts;
}

/**
 * @brief Replaces all occurrences of one substring with another.
 * @details Performs global replacement within a string.
 *
 * @param text Input string to modify.
 * @param from Substring to search for.
 * @param to Substring to insert in place of `from`.
 * @return A new string with all replacements applied.
 *
 * @note If `from` is empty, the original string is returned unchanged.
 */
std::string CalendarWindow::replace_all(
    std::string text,
    const std::string& from,
    const std::string& to)
{
    if (from.empty())
        return text;

    std::size_t pos = 0;
    while ((pos = text.find(from, pos)) != std::string::npos)
    {
        text.replace(pos, from.size(), to);
        pos += to.size();
    }

    return text;
}

/**
 * @brief Escapes a text value for use in an iCalendar property value.
 * @details Escapes the following characters according to iCalendar text
 *          escaping rules:
 * - Backslash
 * - Semicolon
 * - Comma
 * - Line feed
 *
 * @param input Raw text value.
 * @return Escaped iCalendar text value.
 *
 * @see unescape_ical_value()
 */
std::string CalendarWindow::escape_ical_value(const std::string& input)
{
    std::string text = replace_all(input, "\r\n", "\n");
    text = replace_all(text, "\r", "\n");

    text = replace_all(text, "\\", "\\\\");
    text = replace_all(text, ";", "\\;");
    text = replace_all(text, ",", "\\,");
    text = replace_all(text, "\n", "\\n");

    return text;
}

/**
 * @brief Unescapes an iCalendar text property value.
 * @details Converts escaped sequences back into their literal forms:
 * - `\\n` and `\\N` to newline
 * - `\\\\` to backslash
 * - `\\;` to semicolon
 * - `\\,` to comma
 *
 * @param input Escaped iCalendar text value.
 * @return Unescaped text value.
 *
 * @see escape_ical_value()
 */
std::string CalendarWindow::unescape_ical_value(const std::string& input)
{
    std::string out;
    out.reserve(input.size());

    for (std::size_t i = 0; i < input.size(); ++i)
    {
        const char c = input[i];

        if (c == '\\' && i + 1 < input.size())
        {
            const char next = input[i + 1];

            if (next == 'n' || next == 'N')
                out += '\n';
            else if (next == '\\')
                out += '\\';
            else if (next == ';')
                out += ';';
            else if (next == ',')
                out += ',';
            else
                out += c;

            ++i;
        }
        else
        {
            out += c;
        }
    }

    return out;
}

/**
 * @brief Unfolds iCalendar content lines.
 * @details Reads the input text line by line and joins continuation lines
 *          that begin with a space or tab character.
 *
 * @param text Raw iCalendar file content.
 * @return Vector of unfolded content lines.
 *
 * @note Carriage return characters at line ends are removed before processing.
 */
std::vector<std::string> CalendarWindow::unfold_ical_lines(const std::string& text)
{
    std::istringstream iss(text);
    std::string line;
    std::vector<std::string> unfolded;

    while (std::getline(iss, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        if (!line.empty() &&
            (line[0] == ' ' || line[0] == '\t') &&
            !unfolded.empty())
        {
            line = line.substr(1);
            unfolded.back() += line;
        }
        else if (!line.empty())
        {
            unfolded.push_back(line);
        }
    }

    return unfolded;
}

/**
 * @brief Parses a time string in `HH:MM` or `HHMM` format.
 * @details Accepts times with or without the colon separator.
 *
 * @param raw Raw time string.
 * @param hour Output parameter receiving the parsed hour.
 * @param minute Output parameter receiving the parsed minute.
 * @return `true` if parsing succeeded and values are in range, `false` otherwise.
 *
 * @note Valid hour range is `0` to `23`; valid minute range is `0` to `59`.
 */
bool CalendarWindow::parse_hhmm(const std::string& raw, int& hour, int& minute)
{
    const std::string text = trim(raw);
    hour = 0;
    minute = 0;

    if (text.empty())
        return false;

    if (text.size() == 5 && text[2] == ':')
    {
        if (!parse_int(text.substr(0, 2), hour) ||
            !parse_int(text.substr(3, 2), minute))
        {
            return false;
        }
    }
    else if (text.size() == 4)
    {
        if (!parse_int(text.substr(0, 2), hour) ||
            !parse_int(text.substr(2, 2), minute))
        {
            return false;
        }
    }
    else
    {
        return false;
    }

    if (hour < 0 || hour > 23 || minute < 0 || minute > 59)
        return false;

    return true;
}

/**
 * @brief Parses an iCalendar DATE or DATE-TIME value.
 * @details Supports:
 * - `YYYYMMDD`
 * - `YYYY-MM-DD`
 * - local DATE-TIME values
 * - UTC DATE-TIME values ending in `Z`
 *
 * The parsed value is validated against the calendar system using
 * `std::chrono::year_month_day`.
 *
 * @param raw Raw iCalendar date or date-time string.
 * @param result Output parameter receiving the parsed date/time components.
 * @return `true` if parsing succeeded and the date is valid, `false` otherwise.
 *
 * @note If a time component is present, `result.has_time` is set to `true`.
 */
bool CalendarWindow::parse_ical_date(const std::string& raw, ICalDate& result)
{
    result = ICalDate();

    std::string text = trim(raw);
    if (text.empty())
        return false;

    if (text.back() == 'Z' || text.back() == 'z')
        text.pop_back();

    const auto tpos = text.find('T');
    const std::string datePart =
    (tpos == std::string::npos) ? text : text.substr(0, tpos);

    if (datePart.find('-') != std::string::npos)
    {
        const auto parts = split(datePart, '-');
        if (parts.size() != 3)
            return false;

        if (!parse_int(parts[0], result.year) ||
            !parse_int(parts[1], result.month) ||
            !parse_int(parts[2], result.day))
        {
            return false;
        }
    }
    else
    {
        if (datePart.size() != 8)
            return false;

        if (!parse_int(datePart.substr(0, 4), result.year) ||
            !parse_int(datePart.substr(4, 2), result.month) ||
            !parse_int(datePart.substr(6, 2), result.day))
        {
            return false;
        }
    }

    if (tpos != std::string::npos)
    {
        result.has_time = true;

        std::string timePart = text.substr(tpos + 1);

        const auto dotPos = timePart.find('.');
        if (dotPos != std::string::npos)
            timePart = timePart.substr(0, dotPos);

        while (!timePart.empty() &&
            (timePart.back() == 'Z' || timePart.back() == 'z'))
        {
            timePart.pop_back();
        }

        const auto offsetPos = timePart.find_first_of("+-");
        if (offsetPos != std::string::npos)
            timePart = timePart.substr(0, offsetPos);

        if (timePart.find(':') != std::string::npos)
        {
            const auto parts = split(timePart, ':');
            if (parts.size() < 2)
                return false;

            if (!parse_int(parts[0], result.hour) ||
                !parse_int(parts[1], result.minute))
            {
                return false;
            }
        }
        else
        {
            if (timePart.size() < 4)
                return false;

            if (!parse_int(timePart.substr(0, 2), result.hour) ||
                !parse_int(timePart.substr(2, 2), result.minute))
            {
                return false;
            }
        }
    }

    try
    {
        const std::chrono::year_month_day ymd{
            std::chrono::year{result.year},
            std::chrono::month{static_cast<unsigned int>(result.month)},
            std::chrono::day{static_cast<unsigned int>(result.day)}
        };

        if (!ymd.ok())
            return false;

        if (result.has_time &&
            (result.hour < 0 || result.hour > 23 ||
            result.minute < 0 || result.minute > 59))
        {
            return false;
        }
    }
    catch (...)
    {
        return false;
    }

    result.valid = true;
    return true;
}

/**
 * @brief Formats a date as `YYYY-MM-DD`.
 * @param year Calendar year.
 * @param month Calendar month, 1 through 12.
 * @param day Calendar day, 1 through 31.
 * @return Date string in ISO-like `YYYY-MM-DD` format.
 */
std::string CalendarWindow::make_date_string(int year, int month, int day)
{
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d", year, month, day);
    return buffer;
}

/**
 * @brief Formats a time as `HH:MM`.
 * @param hour Hour in 24-hour format, 0 through 23.
 * @param minute Minute, 0 through 59.
 * @return Time string in `HH:MM` format.
 */
std::string CalendarWindow::make_time_string(int hour, int minute)
{
    char buffer[8];
    std::snprintf(buffer, sizeof(buffer), "%02d:%02d", hour, minute);
    return buffer;
}

/**
 * @brief Formats a date-only iCalendar value.
 * @details Produces the `YYYYMMDD` form used for all-day events.
 *
 * @param year Calendar year.
 * @param month Calendar month, 1 through 12.
 * @param day Calendar day, 1 through 31.
 * @return iCalendar DATE value.
 */
std::string CalendarWindow::ical_date_only(int year, int month, int day)
{
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%04d%02d%02d", year, month, day);
    return buffer;
}

/**
 * @brief Formats a local iCalendar DATE-TIME value.
 * @details Produces the `YYYYMMDDTHHMMSS` form without a timezone suffix.
 *
 * @param year Calendar year.
 * @param month Calendar month, 1 through 12.
 * @param day Calendar day, 1 through 31.
 * @param hour Hour in 24-hour format, 0 through 23.
 * @param minute Minute, 0 through 59.
 * @return iCalendar local DATE-TIME value.
 */
std::string CalendarWindow::ical_datetime(int year, int month, int day, int hour, int minute)
{
    char buffer[24];
    std::snprintf(buffer, sizeof(buffer), "%04d%02d%02dT%02d%02d00",
                  year, month, day, hour, minute);
    return buffer;
}

/**
 * @brief Formats a UTC DTSTAMP value for iCalendar output.
 * @details Produces a UTC timestamp in `YYYYMMDDTHHMMSSZ` format.
 *
 * @return UTC DTSTAMP string.
 *
 * @note If the system time cannot be formatted, a fallback value is returned.
 */
std::string CalendarWindow::ical_dtstamp()
{
    const std::time_t now = std::time(nullptr);
    const std::tm* tm = std::gmtime(&now);

    if (!tm)
        return "19700101T000000Z";

    char buffer[32];
    if (std::strftime(buffer, sizeof(buffer), "%Y%m%dT%H%M%SZ", tm) == 0)
        return "19700101T000000Z";

    return buffer;
}

/**
 * @brief Folds a long iCalendar line to the standard line length limit.
 * @details Inserts CRLF followed by a space to continue long lines.
 *
 * The implementation attempts to avoid splitting in the middle of a
 * UTF-8 multi-byte sequence.
 *
 * @param line Input line to fold.
 * @return Folded line string suitable for iCalendar output.
 *
 * @note Folding is byte-oriented, with an additional guard against splitting
 *       UTF-8 continuation bytes.
 */
std::string CalendarWindow::fold_ical_line(const std::string& line)
{
    const std::size_t maxLine = 75;

    if (line.size() <= maxLine)
        return line;

    std::string out;
    std::size_t pos = 0;

    while (pos < line.size())
    {
        const std::size_t take = std::min(maxLine, line.size() - pos);
        std::size_t cut = pos + take;

        // Do not split in the middle of a UTF-8 sequence.
        while (cut < line.size() &&
            (static_cast<unsigned char>(line[cut]) & 0xC0) == 0x80)
        {
            --cut;
        }

        if (cut == pos)
            cut = pos + take;

        out.append(line, pos, cut - pos);

        if (cut >= line.size())
            break;

        out += "\r\n ";
        pos = cut;
    }

    return out;
}

/**
 * @brief Imports events from an iCalendar file.
 * @details Opens a GTK file dialog, reads the selected `.ics` or `.ical`
 *          file, parses VEVENT blocks, and adds valid events to the
 *          repository.
 *
 * Recognized VEVENT properties include:
 * - SUMMARY
 * - DTSTART
 * - DTEND
 * - DESCRIPTION
 * - LOCATION
 * - RRULE
 *
 * @note Only yearly, monthly, and weekly recurrence frequencies are mapped
 *       to the application's recurrence types.
 *
 * @note This function is asynchronous because it relies on the GTK file
 *       dialog and completion callback.
 *
 * @see repository_
 * @see unfold_ical_lines()
 * @see parse_ical_date()
 */
void CalendarWindow::import_ical()
{
    if (!repository_)
    {
        show_message(
            *this,
            "Import iCalendar",
            "No event repository is available.",
            Gtk::MessageType::WARNING
        );
        return;
    }

    auto dialog = Gtk::FileDialog::create();
    dialog->set_title("Import iCalendar");
    dialog->set_accept_label("Open");

    auto filter = Gtk::FileFilter::create();
    filter->set_name("iCalendar files");
    filter->add_pattern("*.ics");
    filter->add_pattern("*.ical");

    auto filters = Gio::ListStore<Gtk::FileFilter>::create();
    filters->append(filter);
    dialog->set_filters(filters);
    dialog->set_default_filter(filter);

    dialog->open(
        *this,
        [this, dialog](const Glib::RefPtr<Gio::AsyncResult>& result)
        {
            try
            {
                auto file = dialog->open_finish(result);
                if (!file)
                    return;

                const std::string path = file->get_path();
                if (path.empty())
                {
                    show_message(
                        *this,
                        "Import iCalendar",
                        "Could not determine the file path.",
                        Gtk::MessageType::WARNING
                    );
                    return;
                }

                std::ifstream in(path, std::ios::binary);
                if (!in)
                {
                    show_message(
                        *this,
                        "Import iCalendar",
                        "Could not open the file for reading.",
                        Gtk::MessageType::WARNING
                    );
                    return;
                }

                try
                {
                    repository_->load();
                }
                catch (const std::exception& error)
                {
                    show_message(
                        *this,
                        "Import iCalendar",
                        std::string("Could not load event repository: ") +
                        error.what(),
                                 Gtk::MessageType::WARNING
                    );
                    return;
                }

                std::ostringstream buffer;
                buffer << in.rdbuf();

                if (in.bad())
                {
                    show_message(
                        *this,
                        "Import iCalendar",
                        "Could not read the iCalendar file.",
                        Gtk::MessageType::WARNING
                    );
                    return;
                }

                const auto lines = unfold_ical_lines(buffer.str());

                bool in_event = false;
                std::string summary;
                std::string dt_start;
                std::string dt_end;
                std::string description;
                std::string location;
                int recurrence_type = 0;
                int imported_count = 0;
                int skipped_count = 0;

                //std::cerr << "Selected file: " << path << '\n';


                for (const auto& line : lines)
                {
                    const std::string trimmed_line = trim(line);

                    if (trimmed_line.empty())
                        continue;

                    if (trimmed_line == "BEGIN:VEVENT")
                    {
                        //std::cerr << "Found BEGIN:VEVENT\n";
                        in_event = true;
                        summary.clear();
                        dt_start.clear();
                        dt_end.clear();
                        description.clear();
                        location.clear();
                        recurrence_type = 0;
                        continue;
                    }

                    if (trimmed_line == "END:VEVENT")
                    {
                        //std::cerr << "Found END:VEVENT; DTSTART=" << dt_start << '\n';
                        if (!in_event)
                            continue;

                        in_event = false;

                        ICalDate start;
                        if (!parse_ical_date(dt_start, start))
                        {
                           std::cerr << "Skipping invalid DTSTART: [" << dt_start << "]\n";
                            ++skipped_count;
                            continue;
                        }

                        ICalDate end;
                        if (!dt_end.empty())
                        {
                            if (!parse_ical_date(dt_end, end))
                            {
                                ++skipped_count;
                                continue;
                            }
                        }
                        else
                        {
                            end = start;
                        }

                        const bool all_day = !start.has_time;

                        Event event;
                        event.id = 0;
                        event.date =
                        make_date_string(start.year, start.month, start.day);
                        event.summary =
                        summary.empty() ? "Imported event" : summary;
                        event.description = description;
                        event.location = location;
                        event.start_time = all_day
                        ? ""
                        : make_time_string(start.hour, start.minute);
                        event.end_time = (all_day || !end.has_time)
                        ? ""
                        : make_time_string(end.hour, end.minute);
                        event.all_day = all_day;
                        event.recurrence_type = recurrence_type;

                        try
                        {
                            // std::cerr << "About to add event: date=" << event.date
                            // << ", summary=" << event.summary << '\n';
                            repository_->add_event(event);
                            //std::cerr << "add_event returned\n";
                            ++imported_count;


                        }
                        catch (const std::exception& error)
                        {
                            std::cerr << "Could not import event: "
                            << error.what() << '\n';
                        ++skipped_count;
                        }

                        continue;
                    }

                    if (!in_event)
                        continue;

                    const auto colon = trimmed_line.find(':');
                    if (colon == std::string::npos)
                        continue;

                    const std::string property_part =
                    trimmed_line.substr(0, colon);
                    std::string value = trimmed_line.substr(colon + 1);

                    const auto semicolon = property_part.find(';');
                    std::string property =
                    (semicolon == std::string::npos)
                    ? property_part
                    : property_part.substr(0, semicolon);

                    property = to_upper(trim(property));
                    value = unescape_ical_value(trim(value));

                    if (property == "SUMMARY")
                    {
                        summary = value;
                    }
                    else if (property == "DTSTART")
                    {
                        dt_start = value;
                    }
                    else if (property == "DTEND")
                    {
                        dt_end = value;
                    }
                    else if (property == "DESCRIPTION")
                    {
                        description = value;
                    }
                    else if (property == "LOCATION")
                    {
                        location = value;
                    }
                    else if (property == "RRULE")
                    {
                        const std::string rule = to_upper(value);

                        if (rule.find("FREQ=YEARLY") != std::string::npos)
                            recurrence_type = 1;
                        else if (rule.find("FREQ=MONTHLY") != std::string::npos)
                            recurrence_type = 2;
                        else if (rule.find("FREQ=WEEKLY") != std::string::npos)
                            recurrence_type = 3;
                        else
                            recurrence_type = 0;
                    }
                }

                monthGrid.refresh();

                if (!currentEventsDate.empty())
                {
                    show_events_for_date(currentEventsDate);
                }
                else if (!selectedDate.empty())
                {
                    show_events_for_date(selectedDate);
                }
                else
                {
                    monthGrid.go_to_today();
                    show_events_for_date(monthGrid.get_selected_date());
                }

                std::string message =
                "Imported " + std::to_string(imported_count) +
                " event(s).";

                if (skipped_count > 0)
                {
                    message += " Skipped " +
                    std::to_string(skipped_count) + " event(s).";
                }

                show_message(
                    *this,
                    "Import iCalendar",
                    message,
                    imported_count > 0
                    ? Gtk::MessageType::INFO
                    : Gtk::MessageType::WARNING
                );
            }
            catch (const Gtk::DialogError&)
            {
                // The user cancelled or closed the file chooser.
            }
            catch (const Glib::Error& error)
            {
                show_message(
                    *this,
                    "Import iCalendar",
                    std::string("Could not import iCalendar file: ") +
                    error.what(),
                             Gtk::MessageType::WARNING
                );
            }
            catch (const std::exception& error)
            {
                show_message(
                    *this,
                    "Import iCalendar",
                    std::string("Import failed: ") + error.what(),
                             Gtk::MessageType::WARNING
                );
            }
        }
    );
}


//----------------------------------------------------------------
// Speaking
//-----------------------------------------------------------------

/**
 * @brief Returns the ordinal word form of a calendar day.
 * @details Maps days `1` through `31` to spoken ordinals such as
 *          `first`, `second`, and `thirty first`.
 *
 * @param day Calendar day value.
 * @return Ordinal string for the day, or an empty string if invalid.
 *
 * @see get_spoken_date()
 */
std::string CalendarWindow::getOrdinalStr(int day) const
{
    static const std::array<std::string, 32> ordinals = {
        "", // 0 (ignored)
        "first", "second", "third", "fourth", "fifth",
        "sixth", "seventh", "eighth", "ninth", "tenth",
        "eleventh", "twelfth", "thirteenth", "fourteenth", "fifteenth",
        "sixteenth", "seventeenth", "eighteenth", "nineteenth", "twentieth",
        "twenty first", "twenty second", "twenty third", "twenty fourth",
        "twenty fifth", "twenty sixth", "twenty seventh", "twenty eighth",
        "twenty ninth", "thirtieth", "thirty first"
    };

    if (day >= 1 && day <= 31)
        return ordinals[static_cast<std::size_t>(day)];

    return {};
}


/**
 * @brief Returns the cardinal word form of a small integer.
 * @details Maps numbers `1` through `59` to spoken cardinal forms such as
 *          `one`, `twenty`, and `fifty nine`.
 *
 * @param number Integer value to convert.
 * @return Cardinal number word, or an empty string if invalid.
 *
 * @see get_spoken_event_time()
 * @see speak_time()
 */
std::string CalendarWindow::getCardinalStr(int number) const
{
    static const std::array<std::string, 60> cardinals = {
        "", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten",
        "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen",
        "eighteen", "nineteen", "twenty", "twenty one", "twenty two", "twenty three",
        "twenty four", "twenty five", "twenty six", "twenty seven", "twenty eight",
        "twenty nine", "thirty", "thirty one", "thirty two", "thirty three",
        "thirty four", "thirty five", "thirty six", "thirty seven", "thirty eight",
        "thirty nine", "forty", "forty one", "forty two", "forty three", "forty four",
        "forty five", "forty six", "forty seven", "forty eight", "forty nine", "fifty",
        "fifty one", "fifty two", "fifty three", "fifty four", "fifty five",
        "fifty six", "fifty seven", "fifty eight", "fifty nine"
    };

    if (number >= 1 && number <= 59)
        return cardinals[static_cast<std::size_t>(number)];

    return {};
}

/**
 * @brief Converts an `HH:MM` time string into a spoken-time representation.
 * @details Produces natural spoken time strings such as:
 * - `midnight`
 * - `noon`
 * - `seven zero four amtime`
 * - `nineteen zero four`
 *
 * If the input is not a valid `HH:MM` time, the original string is returned
 * unchanged.
 *
 * @param time Time string in `HH:MM` format.
 * @param use24Hour If `true`, use 24-hour speech; otherwise use 12-hour speech.
 * @return Spoken time string.
 *
 * @note The 12-hour suffixes are emitted as `amtime` and `pmtime`.
 */
std::string CalendarWindow::get_spoken_event_time(
    const std::string& time,
    bool use24Hour) const
    {
        if (time.size() != 5 || time[2] != ':' ||
            !std::isdigit(static_cast<unsigned char>(time[0])) ||
            !std::isdigit(static_cast<unsigned char>(time[1])) ||
            !std::isdigit(static_cast<unsigned char>(time[3])) ||
            !std::isdigit(static_cast<unsigned char>(time[4])))
        {
            return time;
        }

        const int hour = std::stoi(time.substr(0, 2));
        const int minute = std::stoi(time.substr(3, 2));

        if (hour > 23 || minute > 59)
            return time;

        if (hour == 0 && minute == 0)
            return "midnight";

        if (!use24Hour && hour == 12 && minute == 0)
            return "noon";

        auto digit_word = [](int digit) -> std::string
        {
            static const char* words[] = {
                "zero", "one", "two", "three", "four",
                "five", "six", "seven", "eight", "nine"
            };
            return words[digit];
        };

        auto number_word = [this, &digit_word](int number) -> std::string
        {
            if (number < 10)
                return digit_word(number);

            return getCardinalStr(number);
        };

        const int spokenHour = use24Hour
        ? hour
        : (hour % 12 == 0 ? 12 : hour % 12);

        std::string result;

        if (use24Hour && spokenHour < 10)
            result = "zero ";

        result += number_word(spokenHour);

        if (minute == 0)
        {
            //result += " o clock";
            result += " ";
        }
        else if (use24Hour && spokenHour >= 10 && minute < 10)
        {
            // For example, 19:04 -> "nineteen zero four".
            result += " zero " + digit_word(minute);
        }
        else if (minute < 10)
        {
            // For example, 19:04 in 12-hour mode -> "seven zero four".
            result += " zero " + digit_word(minute);
        }
        else
        {
            result += " " + number_word(minute);
        }

        if (!use24Hour)
            result += hour < 12 ? " amtime" : " pmtime";

        return result;
}

/**
 * @brief Converts a `YYYY-MM-DD` date string into a spoken date.
 * @details Produces a natural spoken date such as:
 * - `Monday fifteenth January`
 * - `Sunday first March`
 *
 * If the input is not a valid date string, the original string is returned
 * unchanged.
 *
 * @param date Date string in `YYYY-MM-DD` format.
 * @return Spoken date string.
 *
 * @see getOrdinalStr()
 * @see speak_events()
 */
std::string CalendarWindow::get_spoken_date(const std::string& date) const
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

        static const std::array<const char*, 7> weekdayNames{
            "Sunday",
            "Monday",
            "Tuesday",
            "Wednesday",
            "Thursday",
            "Friday",
            "Saturday"
        };

        static const std::array<const char*, 12> monthNames{
            "January",   "February",  "March",
            "April",     "May",       "June",
            "July",      "August",    "September",
            "October",   "November",  "December"
        };

        const std::chrono::sys_days datePoint{ymd};
        const auto weekdayIndex = std::chrono::weekday{datePoint}.c_encoding();

        return std::string(weekdayNames[weekdayIndex]) + " " +
        getOrdinalStr(day) + " " +
        monthNames[month - 1];

    }
    catch (...)
    {
        return date;
    }
}



/**
 * @brief Preprocesses text for speech synthesis.
 * @details Normalizes the input by:
 * - Keeping alphanumeric characters
 * - Keeping whitespace
 * - Converting letters to lowercase
 * - Replacing all other characters with spaces
 *
 * @param input Raw text to process.
 * @return Processed text suitable for the speech engine.
 *
 * @note This helper is intended to reduce punctuation and symbol noise
 *       before speech synthesis.
 */
std::string CalendarWindow::preprocess_text(const std::string& input)
{
    std::string result;
    result.reserve(input.size());

    for (unsigned char ch : input)
    {
        if (std::isalnum(ch) || std::isspace(ch))
            result += static_cast<char>(std::tolower(ch));
        else
            result += ' ';
    }

    return result;
}

/**
 * @brief Speaks the currently selected date and its events.
 * @details Builds a speech string from:
 * - The current event date
 * - Each event summary
 * - Each non-all-day event start time
 *
 * The final string is preprocessed and sent to the speech engine using the
 * configured speech speed.
 *
 * @note This method relies on `currentEventsDate` and `displayedEvents`.
 *
 * @see get_spoken_date()
 * @see get_spoken_event_time()
 * @see preprocess_text()
 */

void CalendarWindow::speak_events()
{

    std::string speakStr= get_spoken_date(currentEventsDate);
    //std::cout<<"speakStr  = "<<speakStr<<std::endl;

    for (const auto& event : displayedEvents)
    {
        if (event.summary.empty())
            continue;

        speakStr += " " + event.summary;

        if (!event.all_day && !event.start_time.empty())
        {
            speakStr += " at ";
            speakStr += get_spoken_event_time(event.start_time, use24HourSpeech);
        }
    }


   std::string speakStrProcessed = preprocess_text(speakStr);
  //DEBUG
  //std::cout<<"speakStrProcessed  = "<<speakStrProcessed<<std::endl;
  //std::cout<<"apply_preferences: Tempo= "<< speechTempo<<std::endl;

  m_engine->speak(speakStrProcessed,m_voiceDict,static_cast<float>(speechTempo) / 10.0f);
}

/**
 * @brief Speaks the current local time.
 * @details Retrieves the current local system time and converts it into a
 *          spoken 12-hour time string.
 *
 * The spoken output includes:
 * - The hour
 * - The minute
 * - `amtime` or `pmtime`
 *
 * @note Minutes less than ten are spoken with a leading zero, for example
 *       `zero four`.
 *
 * @see getCardinalStr()
 * @see preprocess_text()
 */
void CalendarWindow::speak_time()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t time =
    std::chrono::system_clock::to_time_t(now);

    std::tm localTime{};
    if (localtime_r(&time, &localTime) == nullptr)
    {
        std::cerr << "Could not get the local time.\n";
        return;
    }

    int hour = localTime.tm_hour % 12;
    if (hour == 0)
        hour = 12;

    std::string spoken = "The time is " + getCardinalStr(hour);

    if (localTime.tm_min == 0)
    {
        spoken += " ";
    }
    else if (localTime.tm_min < 10)
    {
        // Preserve the leading zero: 04 -> "zero four".
        spoken += " zero " + getCardinalStr(localTime.tm_min);
    }
    else
    {
        spoken += " " + getCardinalStr(localTime.tm_min);
    }

    spoken += localTime.tm_hour < 12 ? " amtime" : " pmtime";

    const std::string speakStrProcessed = preprocess_text(spoken);

    if (m_engine)
        m_engine->speak(
            speakStrProcessed,
            m_voiceDict,
            static_cast<float>(speechTempo) / 10.0f
        );
}

/**
 * @brief Displays the Information dialog.
 * @details Presents a modal information dialog for SpeakenCal.
 *
 * The dialog shows the program version and if Pipewire is installed.
 *
 */
void CalendarWindow::show_info_dialog()
{
    if (!informationDialog)
        informationDialog = std::make_unique<InformationDialog>(*this);
    informationDialog->present();
}



