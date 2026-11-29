/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "sql_event_repository.h"
#include "date_utils.h"

#include <sqlite3.h>

#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>


SqlEventRepository::SqlEventRepository(std::string filename)
{
    int rc = sqlite3_open_v2(
        filename.c_str(),
        &db,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
        nullptr
    );

    if (rc != SQLITE_OK || db == nullptr)
    {
        std::string message =
            (db != nullptr) ? sqlite3_errmsg(db) : "unknown error";

        if (db)
            sqlite3_close(db);

        db = nullptr;

        throw std::runtime_error("Could not open SQLite database: " + message);
    }

    if (!create_table())
    {
        std::string message = sqlite3_errmsg(db);
        sqlite3_close(db);
        db = nullptr;

        throw std::runtime_error("Could not create events table: " + message);
    }
}

SqlEventRepository::~SqlEventRepository()
{
    if (db)
        sqlite3_close(db);

    db = nullptr;
}


void SqlEventRepository::load()
{
    if (!db)
        throw std::runtime_error("SQLite database is not open.");

    // The SQLite database is persistent.
    // This just makes sure the schema exists.
    create_table();
}


void SqlEventRepository::save() const
{
    // SQLite writes are committed immediately by default.
    // This method exists to satisfy IEventRepository.
}


std::vector<Event> SqlEventRepository::all_events() const
{
    const std::string sql =
        "SELECT id, "
        "       event_date, "
        "       summary, "
        "       description, "
        "       location, "
        "       start_time, "
        "       end_time, "
        "       all_day, "
        "       recurrence_type "
        "FROM events "
        "ORDER BY "
        "    event_date ASC, "
        "    all_day DESC, "
        "    start_time ASC, "
        "    summary ASC;";

    return query(sql, {});
}


std::vector<Event> SqlEventRepository::events_for_date(const std::string& date) const
{
    if (!date_utils::isValidDate(date))
        return {};

    // Your current gtkmm code uses:
    //   recurrence_type = 1 for yearly.
    //
    // Your Qt example used 4.
    // If you want to use 4 instead, replace the 1 below with 4.
    const std::string sql =
        "SELECT id, "
        "       event_date, "
        "       summary, "
        "       description, "
        "       location, "
        "       start_time, "
        "       end_time, "
        "       all_day, "
        "       recurrence_type "
        "FROM events "
        "WHERE event_date = ? "
        "OR ("
        "    recurrence_type = 1 "
        "    AND event_date <= ? "
        "    AND substr(event_date, 6, 5) = ?"
        ") "
        "ORDER BY "
        "    all_day DESC, "
        "    start_time ASC, "
        "    summary ASC;";

    const std::string monthDay = date.substr(5, 5); // MM-DD

    return query(sql, { date, date, monthDay });
}


bool SqlEventRepository::has_event_on_date(const std::string& date) const
{
    if (!db)
        return false;

    if (!date_utils::isValidDate(date))
        return false;

    const std::string sql =
        "SELECT 1 "
        "FROM events "
        "WHERE event_date = ? "
        "OR ("
        "    recurrence_type = 1 "
        "    AND event_date <= ? "
        "    AND substr(event_date, 6, 5) = ?"
        ") "
        "LIMIT 1;";

    sqlite3_stmt* stmt = nullptr;

    int rc = sqlite3_prepare_v2(
        db,
        sql.c_str(),
        -1,
        &stmt,
        nullptr
    );

    if (rc != SQLITE_OK)
    {
        std::cerr << "Could not prepare has_event_on_date query: "
                  << sqlite3_errmsg(db) << '\n';
        return false;
    }

    const std::string monthDay = date.substr(5, 5); // MM-DD

    if (!bind_text(stmt, 1, date) ||
        !bind_text(stmt, 2, date) ||
        !bind_text(stmt, 3, monthDay))
    {
        std::cerr << "Could not bind has_event_on_date parameters: "
                  << sqlite3_errmsg(db) << '\n';
        sqlite3_finalize(stmt);
        return false;
    }

    bool found = false;

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        found = true;
        break;
    }

    sqlite3_finalize(stmt);

    return found;
}


void SqlEventRepository::add_event(const Event& event)
{
    if (!db)
        throw std::runtime_error("SQLite database is not open.");

    if (event.summary.empty())
        throw std::invalid_argument("Event summary must not be empty.");

    if (!date_utils::isValidDate(event.date))
        throw std::invalid_argument("Event date must be a valid YYYY-MM-DD date.");

    std::string sql;

    if (event.id != 0)
    {
        sql =
            "INSERT INTO events "
            "(id, "
            " event_date, "
            " summary, "
            " description, "
            " location, "
            " start_time, "
            " end_time, "
            " all_day, "
            " recurrence_type) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);";
    }
    else
    {
        sql =
            "INSERT INTO events "
            "(event_date, "
            " summary, "
            " description, "
            " location, "
            " start_time, "
            " end_time, "
            " all_day, "
            " recurrence_type) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?);";
    }

    sqlite3_stmt* stmt = nullptr;

    int rc = sqlite3_prepare_v2(
        db,
        sql.c_str(),
        -1,
        &stmt,
        nullptr
    );

    if (rc != SQLITE_OK)
    {
        std::string message = sqlite3_errmsg(db);
        throw std::runtime_error("Could not prepare insert query: " + message);
    }

    int index = 1;

    if (event.id != 0)
    {
        if (!bind_int64(stmt, index++, event.id))
        {
            std::string message = sqlite3_errmsg(db);
            sqlite3_finalize(stmt);
            throw std::runtime_error("Could not bind event id: " + message);
        }
    }

    if (!bind_event_fields(stmt, index, event))
    {
        std::string message = sqlite3_errmsg(db);
        sqlite3_finalize(stmt);
        throw std::runtime_error("Could not bind event fields: " + message);
    }

    rc = sqlite3_step(stmt);

    const bool ok = (rc == SQLITE_DONE);

    sqlite3_finalize(stmt);

    if (!ok)
    {
        std::string message = sqlite3_errmsg(db);
        throw std::runtime_error("Could not insert event: " + message);
    }
}


bool SqlEventRepository::remove_event(const Event& event)
{
    if (!db)
        return false;

    // Preferred path: delete by database id.
    if (event.id != 0)
    {
        const std::string sql =
            "DELETE FROM events WHERE id = ?;";

        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(
            db,
            sql.c_str(),
            -1,
            &stmt,
            nullptr
        );

        if (rc != SQLITE_OK)
        {
            std::cerr << "Could not prepare delete query: "
                      << sqlite3_errmsg(db) << '\n';
            return false;
        }

        if (!bind_int64(stmt, 1, event.id))
        {
            std::cerr << "Could not bind id for delete: "
                      << sqlite3_errmsg(db) << '\n';
            sqlite3_finalize(stmt);
            return false;
        }

        rc = sqlite3_step(stmt);

        const bool ok = (rc == SQLITE_DONE && sqlite3_changes(db) > 0);

        sqlite3_finalize(stmt);

        if (!ok)
        {
            std::cerr << "Could not delete event: "
                      << sqlite3_errmsg(db) << '\n';
        }

        return ok;
    }

    // Fallback for old data that does not have an id.
    return delete_by_fields(event);
}


bool SqlEventRepository::update_event(
    const Event& original,
    const Event& updated)
{
    if (!db)
        return false;

    if (updated.summary.empty())
        throw std::invalid_argument("Event summary must not be empty.");

    if (!date_utils::isValidDate(updated.date))
        throw std::invalid_argument("Event date must be a valid YYYY-MM-DD date.");

    const std::int64_t id =
        (original.id != 0) ? original.id : updated.id;

    // Preferred path: update by database id.
    if (id != 0)
    {
        Event newEvent = updated;
        newEvent.id = id;

        const std::string sql =
            "UPDATE events SET "
            "event_date = ?, "
            "summary = ?, "
            "description = ?, "
            "location = ?, "
            "start_time = ?, "
            "end_time = ?, "
            "all_day = ?, "
            "recurrence_type = ? "
            "WHERE id = ?;";

        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(
            db,
            sql.c_str(),
            -1,
            &stmt,
            nullptr
        );

        if (rc != SQLITE_OK)
        {
            std::string message = sqlite3_errmsg(db);
            throw std::runtime_error("Could not prepare update query: " + message);
        }

        int index = 1;

        if (!bind_event_fields(stmt, index, newEvent))
        {
            std::string message = sqlite3_errmsg(db);
            sqlite3_finalize(stmt);
            throw std::runtime_error("Could not bind updated event fields: " + message);
        }

        if (!bind_int64(stmt, index, id))
        {
            std::string message = sqlite3_errmsg(db);
            sqlite3_finalize(stmt);
            throw std::runtime_error("Could not bind id for update: " + message);
        }

        rc = sqlite3_step(stmt);

        const bool ok = (rc == SQLITE_DONE && sqlite3_changes(db) > 0);

        sqlite3_finalize(stmt);

        if (!ok)
        {
            std::cerr << "Could not update event: "
                      << sqlite3_errmsg(db) << '\n';
        }

        return ok;
    }

    // Fallback for old data that does not have an id.
    return update_by_fields(original, updated);
}


bool SqlEventRepository::create_table() const
{
    if (!db)
        return false;

    const char* sql =
    "CREATE TABLE IF NOT EXISTS events ("
    "id INTEGER PRIMARY KEY AUTOINCREMENT, "
    "event_date TEXT NOT NULL, "
    "summary TEXT NOT NULL, "
    "description TEXT, "
    "location TEXT, "
    "start_time TEXT, "
    "end_time TEXT, "
    "all_day INTEGER NOT NULL DEFAULT 0, "
    "recurrence_type INTEGER NOT NULL DEFAULT 0"
    ");"

    "CREATE INDEX IF NOT EXISTS idx_events_event_date "
    "ON events(event_date);"

    "CREATE INDEX IF NOT EXISTS idx_events_recurrence "
    "ON events(recurrence_type, event_date);"

    "CREATE TABLE IF NOT EXISTS app_settings ("
    " key TEXT PRIMARY KEY, "
    " value TEXT NOT NULL"
    ");";

    char* errorMessage = nullptr;

    int rc = sqlite3_exec(
        db,
        sql,
        nullptr,
        nullptr,
        &errorMessage
    );

    if (rc != SQLITE_OK)
    {
        std::cerr << "SQLite table creation failed: "
        << (errorMessage ? errorMessage : "unknown error")
        << '\n';

        if (errorMessage)
            sqlite3_free(errorMessage);

        return false;
    }

    return true;
}


std::vector<Event> SqlEventRepository::query(
    const std::string& sql,
    const std::vector<std::string>& params) const
{
    std::vector<Event> events;

    if (!db)
        return events;

    sqlite3_stmt* stmt = nullptr;

    int rc = sqlite3_prepare_v2(
        db,
        sql.c_str(),
        -1,
        &stmt,
        nullptr
    );

    if (rc != SQLITE_OK)
    {
        std::cerr << "Could not prepare query: "
                  << sqlite3_errmsg(db) << '\n';
        return events;
    }

    for (std::size_t i = 0; i < params.size(); ++i)
    {
        const int index = static_cast<int>(i + 1);

        if (!bind_text(stmt, index, params[i]))
        {
            std::cerr << "Could not bind query parameter "
                      << index << ": "
                      << sqlite3_errmsg(db) << '\n';

            sqlite3_finalize(stmt);
            return events;
        }
    }

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        events.push_back(event_from_statement(stmt));
    }

    sqlite3_finalize(stmt);

    return events;
}


bool SqlEventRepository::delete_by_fields(const Event& event) const
{
    if (!db)
        return false;

    const std::string selectSql =
        "SELECT rowid "
        "FROM events "
        "WHERE event_date = ? "
        "AND summary = ? "
        "AND description = ? "
        "AND location = ? "
        "AND start_time = ? "
        "AND end_time = ? "
        "AND all_day = ? "
        "AND recurrence_type = ? "
        "LIMIT 1;";

    sqlite3_stmt* stmt = nullptr;

    int rc = sqlite3_prepare_v2(
        db,
        selectSql.c_str(),
        -1,
        &stmt,
        nullptr
    );

    if (rc != SQLITE_OK)
    {
        std::cerr << "Could not prepare fallback delete select: "
                  << sqlite3_errmsg(db) << '\n';
        return false;
    }

    int index = 1;

    if (!bind_event_fields(stmt, index, event))
    {
        std::cerr << "Could not bind fallback delete select: "
                  << sqlite3_errmsg(db) << '\n';
        sqlite3_finalize(stmt);
        return false;
    }

    if (sqlite3_step(stmt) != SQLITE_ROW)
    {
        sqlite3_finalize(stmt);
        return false;
    }

    const std::int64_t rowid =
        static_cast<std::int64_t>(sqlite3_column_int64(stmt, 0));

    sqlite3_finalize(stmt);

    const std::string deleteSql =
        "DELETE FROM events WHERE rowid = ?;";

    rc = sqlite3_prepare_v2(
        db,
        deleteSql.c_str(),
        -1,
        &stmt,
        nullptr
    );

    if (rc != SQLITE_OK)
    {
        std::cerr << "Could not prepare fallback delete: "
                  << sqlite3_errmsg(db) << '\n';
        return false;
    }

    if (!bind_int64(stmt, 1, rowid))
    {
        std::cerr << "Could not bind rowid for fallback delete: "
                  << sqlite3_errmsg(db) << '\n';
        sqlite3_finalize(stmt);
        return false;
    }

    rc = sqlite3_step(stmt);

    const bool ok = (rc == SQLITE_DONE && sqlite3_changes(db) > 0);

    sqlite3_finalize(stmt);

    if (!ok)
    {
        std::cerr << "Fallback delete failed: "
                  << sqlite3_errmsg(db) << '\n';
    }

    return ok;
}


bool SqlEventRepository::update_by_fields(
    const Event& original,
    const Event& updated) const
{
    if (!db)
        return false;

    const std::string selectSql =
        "SELECT rowid "
        "FROM events "
        "WHERE event_date = ? "
        "AND summary = ? "
        "AND description = ? "
        "AND location = ? "
        "AND start_time = ? "
        "AND end_time = ? "
        "AND all_day = ? "
        "AND recurrence_type = ? "
        "LIMIT 1;";

    sqlite3_stmt* stmt = nullptr;

    int rc = sqlite3_prepare_v2(
        db,
        selectSql.c_str(),
        -1,
        &stmt,
        nullptr
    );

    if (rc != SQLITE_OK)
    {
        std::cerr << "Could not prepare fallback update select: "
                  << sqlite3_errmsg(db) << '\n';
        return false;
    }

    int index = 1;

    if (!bind_event_fields(stmt, index, original))
    {
        std::cerr << "Could not bind fallback update select: "
                  << sqlite3_errmsg(db) << '\n';
        sqlite3_finalize(stmt);
        return false;
    }

    if (sqlite3_step(stmt) != SQLITE_ROW)
    {
        sqlite3_finalize(stmt);
        return false;
    }

    const std::int64_t rowid =
        static_cast<std::int64_t>(sqlite3_column_int64(stmt, 0));

    sqlite3_finalize(stmt);

    Event newEvent = updated;

    if (newEvent.id == 0)
        newEvent.id = original.id;

    const std::string updateSql =
        "UPDATE events SET "
        "event_date = ?, "
        "summary = ?, "
        "description = ?, "
        "location = ?, "
        "start_time = ?, "
        "end_time = ?, "
        "all_day = ?, "
        "recurrence_type = ? "
        "WHERE rowid = ?;";

    rc = sqlite3_prepare_v2(
        db,
        updateSql.c_str(),
        -1,
        &stmt,
        nullptr
    );

    if (rc != SQLITE_OK)
    {
        std::cerr << "Could not prepare fallback update: "
                  << sqlite3_errmsg(db) << '\n';
        return false;
    }

    index = 1;

    if (!bind_event_fields(stmt, index, newEvent))
    {
        std::cerr << "Could not bind fallback update fields: "
                  << sqlite3_errmsg(db) << '\n';
        sqlite3_finalize(stmt);
        return false;
    }

    if (!bind_int64(stmt, index, rowid))
    {
        std::cerr << "Could not bind rowid for fallback update: "
                  << sqlite3_errmsg(db) << '\n';
        sqlite3_finalize(stmt);
        return false;
    }

    rc = sqlite3_step(stmt);

    const bool ok = (rc == SQLITE_DONE && sqlite3_changes(db) > 0);

    sqlite3_finalize(stmt);

    if (!ok)
    {
        std::cerr << "Fallback update failed: "
                  << sqlite3_errmsg(db) << '\n';
    }

    return ok;
}


bool SqlEventRepository::bind_text(
    sqlite3_stmt* stmt,
    int index,
    const std::string& value)
{
    const int rc = sqlite3_bind_text(
        stmt,
        index,
        value.c_str(),
        -1,
        SQLITE_TRANSIENT
    );

    return rc == SQLITE_OK;
}


bool SqlEventRepository::bind_int(sqlite3_stmt* stmt, int index, int value)
{
    const int rc = sqlite3_bind_int(stmt, index, value);
    return rc == SQLITE_OK;
}


bool SqlEventRepository::bind_int64(
    sqlite3_stmt* stmt,
    int index,
    std::int64_t value)
{
    const int rc = sqlite3_bind_int64(stmt, index, value);
    return rc == SQLITE_OK;
}


bool SqlEventRepository::bind_event_fields(
    sqlite3_stmt* stmt,
    int& index,
    const Event& event)
{
    if (!bind_text(stmt, index++, event.date))
        return false;

    if (!bind_text(stmt, index++, event.summary))
        return false;

    if (!bind_text(stmt, index++, event.description))
        return false;

    if (!bind_text(stmt, index++, event.location))
        return false;

    if (!bind_text(stmt, index++, event.start_time))
        return false;

    if (!bind_text(stmt, index++, event.end_time))
        return false;

    if (!bind_int(stmt, index++, event.all_day ? 1 : 0))
        return false;

    if (!bind_int(stmt, index++, event.recurrence_type))
        return false;

    return true;
}


std::string SqlEventRepository::column_text(sqlite3_stmt* stmt, int index)
{
    const unsigned char* text = sqlite3_column_text(stmt, index);

    if (!text)
        return {};

    return std::string(
        reinterpret_cast<const char*>(text),
        sqlite3_column_bytes(stmt, index)
    );
}


int SqlEventRepository::column_int(sqlite3_stmt* stmt, int index)
{
    return sqlite3_column_int(stmt, index);
}


Event SqlEventRepository::event_from_statement(sqlite3_stmt* stmt)
{
    Event event;

    event.id =
        static_cast<std::int64_t>(sqlite3_column_int64(stmt, 0));

    event.date = column_text(stmt, 1);
    event.summary = column_text(stmt, 2);
    event.description = column_text(stmt, 3);
    event.location = column_text(stmt, 4);
    event.start_time = column_text(stmt, 5);
    event.end_time = column_text(stmt, 6);

    event.all_day = (sqlite3_column_int(stmt, 7) != 0);
    event.recurrence_type = sqlite3_column_int(stmt, 8);

    return event;
}

bool SqlEventRepository::get_setting(const std::string& key, std::string& value) const
{
        if (!db)
            return false;

        const std::string sql =
        "SELECT value "
        "FROM app_settings "
        "WHERE key = ?;";

        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(
            db,
            sql.c_str(),
                                    -1,
                                    &stmt,
                                    nullptr
        );

        if (rc != SQLITE_OK)
        {
            std::cerr << "Could not prepare get_setting query: "
            << sqlite3_errmsg(db) << '\n';
            return false;
        }

        if (!bind_text(stmt, 1, key))
        {
            std::cerr << "Could not bind key for get_setting: "
            << sqlite3_errmsg(db) << '\n';
            sqlite3_finalize(stmt);
            return false;
        }

        if (sqlite3_step(stmt) != SQLITE_ROW)
        {
            sqlite3_finalize(stmt);
            return false;
        }

        value = column_text(stmt, 0);

        sqlite3_finalize(stmt);

        return true;
}


bool SqlEventRepository::set_setting(const std::string& key, const std::string& value)
{
        if (!db)
            return false;

        const std::string sql =
        "INSERT INTO app_settings (key, value) "
        "VALUES (?1, ?2) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value;";

        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(
            db,
            sql.c_str(),
                                    -1,
                                    &stmt,
                                    nullptr
        );

        if (rc != SQLITE_OK)
        {
            std::cerr << "Could not prepare set_setting query: "
            << sqlite3_errmsg(db) << '\n';
            return false;
        }

        if (!bind_text(stmt, 1, key) ||
            !bind_text(stmt, 2, value))
        {
            std::cerr << "Could not bind set_setting parameters: "
            << sqlite3_errmsg(db) << '\n';
            sqlite3_finalize(stmt);
            return false;
        }

        rc = sqlite3_step(stmt);

        const bool ok = (rc == SQLITE_DONE);

        sqlite3_finalize(stmt);

        if (!ok)
        {
            std::cerr << "Could not save setting: "
            << sqlite3_errmsg(db) << '\n';
        }

        return ok;
}

