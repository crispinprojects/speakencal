/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <utility>

#include "calendar_window.h"
#include "sql_event_repository.h"
#include "sql_settings_repository.h"

int main(int argc, char* argv[])
{
    auto app = Gtk::Application::create("org.gtkmm.calendar");

    app->signal_activate().connect(
        [&app]()
        {
            // Using the same database file for events and settings.
            const char* const kDatabaseFilename = "calendar.db";
            auto eventRepository = std::make_shared<SqlEventRepository>(kDatabaseFilename);
            auto settingsRepository = std::make_shared<SqlSettingsRepository>(kDatabaseFilename);
            auto window = Gtk::make_managed<CalendarWindow>(eventRepository,settingsRepository);

            app->add_window(*window);
            window->present();
        });

    return app->run(argc, argv);
}

