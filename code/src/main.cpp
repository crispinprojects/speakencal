/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <gtkmm.h>
#include <memory>
#include <utility>

#include "calendar_window.h"
#include "sql_event_repository.h"

int main(int argc, char* argv[])
{
    auto app = Gtk::Application::create("org.gtkmm.calendar");

    app->signal_activate().connect([&app]()
    {
        auto repository = std::make_shared<SqlEventRepository>("events.db");
        auto window = Gtk::make_managed<CalendarWindow>(repository);
        app->add_window(*window);
        window->present();
    });

    return app->run(argc, argv);
}
