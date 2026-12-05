/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

/**
 * @file sql_event_repository.cpp
 * @brief SQLite-backed implementation of the event repository interface.
 * @details This file implements persistent storage and retrieval of calendar
 *          events using SQLite.
 *
 * The implementation provides:
 * - Database open/create handling
 * - Automatic schema creation
 * - Event querying by date
 * - Recurring event matching for yearly events
 * - Insert, update, and delete operations
 * - Prepared-statement based SQL execution
 *
 * @author Alan Crispin
 * @date 2026
 */

#include "sql_event_repository.h"
#include "date_utils.h"

#include <sqlite3.h>

#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>


/**
 * @brief Opens or creates the SQLite database and ensures the events schema exists.
 * @details Initialises the SQLite database connection, configures a busy
 *          timeout, and creates the events table and supporting indexes if
 *          they do not already exist.
 *
 * @param filename Path to the SQLite database file.
 *
 * @throws std::runtime_error If the database cannot be opened or the events
 *                            schema cannot be created.
 *
 * @see create_table()
 */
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

    sqlite3_busy_timeout(db, 3000);

    if (!create_table())
    {
        std::string message = sqlite3_errmsg(db);

        sqlite3_close(db);
        db = nullptr;

        throw std::runtime_error("Could not create events table: " + message);
    }
}

/**
 * @brief Destructor for the SqlEventRepository class.
 * @details Closes the SQLite database connection if it is still open.
 */
SqlEventRepository::~SqlEventRepository()
{
    if (db)
        sqlite3_close(db);

    db = nullptr;
}

/**
 * @brief Ensures the database connection and schema are available.
 * @details Verifies that the SQLite database is open and that the events
 *          table exists.
 *
 * @throws std::runtime_error If the database is unavailable or the schema
 *                            cannot be ensured.
 *
 * @see create_table()
 */
void SqlEventRepository::load()
{
    if (!db)
        throw std::runtime_error("SQLite database is not open.");

    if (!create_table())
        throw std::runtime_error("Could not ensure events schema exists.");
}

/**
 * @brief Saves repository state.
 * @details This method is intentionally a no-op because SQLite writes are
 *          committed immediately by default.
 *
 * @note This exists to satisfy the `IEventRepository` interface.
 */
void SqlEventRepository::save() const
{
    // SQLite writes are committed immediately by default.
    // This method exists to satisfy IEventRepository.
}

/**
 * @brief Returns events for a specific date.
 * @details Returns events that occur exactly on the supplied date, plus
 *          yearly recurring events that match the same month and day.
 *
 * Yearly recurrence is identified by:
 * - `recurrence_type == 1`
 * - The same `MM-DD` suffix
 * - An event date on or before the requested date
 *
 * @param date Calendar date in `YYYY-MM-DD` format.
 * @return A vector of matching events, or an empty vector if the date is
 *         invalid or no events match.
 *
 * @see has_event_on_date()
 * @see query()
 */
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

/**
 * @brief Returns events for a specific date.
 * @details Returns events that occur exactly on the supplied date, plus
 *          yearly recurring events that match the same month and day.
 *
 * Yearly recurrence is identified by:
 * - `recurrence_type == 1`
 * - The same `MM-DD` suffix
 * - An event date on or before the requested date
 *
 * @param date Calendar date in `YYYY-MM-DD` format.
 * @return A vector of matching events, or an empty vector if the date is
 *         invalid or no events match.
 *
 * @see has_event_on_date()
 * @see query()
 */
std::vector<Event> SqlEventRepository::events_for_date(
    const std::string& date) const
    {
        if (!date_utils::isValidDate(date))
            return {};

        // Your current gtkmm code uses:
        //   recurrence_type = 1 for yearly.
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

/**
* @brief Checks whether a date has at least one event.
* @details Determines whether any event occurs on the supplied date, including
*          yearly recurring events that match the same month and day.
*
* @param date Calendar date in `YYYY-MM-DD` format.
* @return `true` if at least one event is found, `false` otherwise.
*
* @note This method uses a `LIMIT 1` query for efficiency.
*
* @see events_for_date()
*/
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

/**
 * @brief Adds a new event to the database.
 * @details Inserts an event using a prepared SQL statement.
 *
 * If the event already has a non-zero database id, that id is inserted
 * explicitly. Otherwise, SQLite auto-generates a new row id.
 *
 * @param event The event to insert.
 *
 * @throws std::invalid_argument If the event summary is empty or the event
 *                               date is invalid.
 * @throws std::runtime_error If the database is unavailable or the insert
 *                            fails.
 *
 * @see bind_event_fields()
 */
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

/**
 * @brief Removes an event from the database.
 * @details Deletes an event using the database id when available.
 *
 * If the event has no database id, the method falls back to locating the
 * row by matching all event fields.
 *
 * @param event The event to delete.
 * @return `true` if an event was deleted, `false` otherwise.
 *
 * @see delete_by_fields()
 */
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

/**
* @brief Updates an existing event in the database.
* @details Applies updated event values using the database id when available.
*
* If neither the original nor updated event has a database id, the method
* falls back to locating the row by matching the original event fields.
*
* @param original The original event before modification.
* @param updated The event containing the updated values.
* @return `true` if an event was updated, `false` otherwise.
*
* @throws std::invalid_argument If the updated event summary is empty or the
*                               updated event date is invalid.
* @throws std::runtime_error If the update fails for database-related reasons.
*
* @see update_by_fields()
*/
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

/**
 * @brief Creates the events table and supporting indexes if they do not exist.
 * @details Ensures the SQLite schema for calendar events is present.
 *
 * The schema includes:
 * - The `events` table
 * - An index on `event_date`
 * - An index supporting recurrence queries
 *
 * @return `true` if schema creation succeeded, `false` otherwise.
 */
bool SqlEventRepository::create_table() const
{
if (!db)
    return false;

// Note:
// app_settings is now owned by SqlSettingsRepository.
// Both repositories can use the same SQLite file, but each is
// responsible for its own schema.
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
"ON events(recurrence_type, event_date);";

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

/**
 * @brief Executes a parameterized SQL query that returns events.
 * @details Prepares, binds, executes, and finalizes a SQLite statement.
 *
 * The expected result column order is:
 * 1. `id`
 * 2. `event_date`
 * 3. `summary`
 * 4. `description`
 * 5. `location`
 * 6. `start_time`
 * 7. `end_time`
 * 8. `all_day`
 * 9. `recurrence_type`
 *
 * @param sql SQL query string.
 * @param params Optional bind parameters.
 * @return A vector of events, or an empty vector if the query fails.
 *
 * @see event_from_statement()
 */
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

    int stepResult = 0;

    while ((stepResult = sqlite3_step(stmt)) == SQLITE_ROW)
    {
        events.push_back(event_from_statement(stmt));
    }

    if (stepResult != SQLITE_DONE)
    {
        std::cerr << "Query execution failed: "
        << sqlite3_errmsg(db) << '\n';
    }

    sqlite3_finalize(stmt);

    return events;
}

/**
 * @brief Deletes an event by matching all event fields.
 * @details Fallback deletion path used when an event does not have a database
 *          id.
 *
 * The method first locates the matching row by selecting its `rowid`, then
 * deletes using that `rowid`.
 *
 * @param event The event whose fields define the row to delete.
 * @return `true` if a row was deleted, `false` otherwise.
 *
 * @see remove_event()
 */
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

/**
 * @brief Updates an event by matching the original event fields.
 * @details Fallback update path used when an event does not have a database
 *          id.
 *
 * The method first locates the matching row using the original event fields,
 * then updates that row with the supplied updated values.
 *
 * @param original The original event used to locate the row.
 * @param updated The event containing the new values.
 * @return `true` if a row was updated, `false` otherwise.
 *
 * @see update_event()
 */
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


/**
 * @brief Binds a text value to a SQLite statement parameter.
 * @details Uses `SQLITE_TRANSIENT` so SQLite copies the text.
 *
 * @param stmt Prepared SQLite statement.
 * @param index 1-based parameter index.
 * @param value Text value to bind.
 * @return `true` if binding succeeded, `false` otherwise.
 */
bool SqlEventRepository::bind_text(
sqlite3_stmt* stmt,
int index,
const std::string& value) const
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

/**
 * @brief Binds an integer value to a SQLite statement parameter.
 * @param stmt Prepared SQLite statement.
 * @param index 1-based parameter index.
 * @param value Integer value to bind.
 * @return `true` if binding succeeded, `false` otherwise.
 */
bool SqlEventRepository::bind_int(
sqlite3_stmt* stmt,
int index,
int value) const
{
const int rc = sqlite3_bind_int(stmt, index, value);
return rc == SQLITE_OK;
}

/**
 * @brief Binds a 64-bit integer value to a SQLite statement parameter.
 * @param stmt Prepared SQLite statement.
 * @param index 1-based parameter index.
 * @param value 64-bit integer value to bind.
 * @return `true` if binding succeeded, `false` otherwise.
 */
bool SqlEventRepository::bind_int64(
sqlite3_stmt* stmt,
int index,
std::int64_t value) const
{
const int rc = sqlite3_bind_int64(stmt, index, value);
return rc == SQLITE_OK;
}

/**
 * @brief Binds the common event fields to a SQLite statement.
 * @details Binds the following event fields in order:
 * - Date
 * - Summary
 * - Description
 * - Location
 * - Start time
 * - End time
 * - All-day flag
 * - Recurrence type
 *
 * @param stmt Prepared SQLite statement.
 * @param index Input/output parameter index. Starts at the first field to bind
 *              and is incremented as fields are bound.
 * @param event The event whose fields should be bound.
 * @return `true` if all fields were bound successfully, `false` otherwise.
 *
 * @see bind_text()
 * @see bind_int()
 */
bool SqlEventRepository::bind_event_fields(
sqlite3_stmt* stmt,
int& index,
const Event& event) const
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

/**
 * @brief Reads a column value as text.
 * @details Converts a SQLite column value into a C++ string.
 *
 * @param stmt Executed SQLite statement.
 * @index 0-based column index.
 * @return Column text, or an empty string if the column is `NULL`.
 */
std::string SqlEventRepository::column_text(
sqlite3_stmt* stmt,
int index) const
{
    const unsigned char* text = sqlite3_column_text(stmt, index);

    if (!text)
        return {};

    return std::string(
        reinterpret_cast<const char*>(text),
                        sqlite3_column_bytes(stmt, index)
    );
}

/**
 * @brief Reads a column value as an integer.
 * @param stmt Executed SQLite statement.
 * @param index 0-based column index.
 * @return Integer column value.
 */
int SqlEventRepository::column_int(sqlite3_stmt* stmt, int index) const
{
    return sqlite3_column_int(stmt, index);
}

/**
 * @brief Converts a SQLite result row into an Event object.
 * @details Maps statement columns to event fields using the expected column
 *          order.
 *
 * Expected column order:
 * 1. `id`
 * 2. `event_date`
 * 3. `summary`
 * 4. `description`
 * 5. `location`
 * 6. `start_time`
 * 7. `end_time`
 * 8. `all_day`
 * 9. `recurrence_type`
 *
 * @param stmt Executed SQLite statement positioned on a result row.
 * @return The populated Event object.
 *
 * @see query()
 */
Event SqlEventRepository::event_from_statement(sqlite3_stmt* stmt) const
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
