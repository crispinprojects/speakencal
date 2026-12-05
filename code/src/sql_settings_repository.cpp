/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

/**
 * @file sql_settings_repository.cpp
 * @brief SQLite-backed implementation of the settings repository interface.
 * @details This file implements persistent storage and retrieval of application
 *          settings using SQLite.
 *
 * The implementation provides:
 * - Database open/create handling
 * - Automatic settings schema creation
 * - Key/value setting retrieval
 * - Key/value setting persistence using an upsert query
 *
 * @author Alan Crispin
 * @date 2026
 */

#include "sql_settings_repository.h"

#include <sqlite3.h>

#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

/**
 * @brief Opens or creates the SQLite settings database.
 * @details Initialises the SQLite database connection, configures a busy
 *          timeout, and ensures the settings table exists.
 *
 * @param filename Path to the SQLite database file.
 *
 * @throws std::runtime_error If the database cannot be opened or the settings
 *                            table cannot be created.
 *
 * @see create_table()
 */
SqlSettingsRepository::SqlSettingsRepository(std::string filename)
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

        throw std::runtime_error("Could not open settings database: " + message);
    }

    sqlite3_busy_timeout(db, 3000);

    if (!create_table())
    {
        std::string message = sqlite3_errmsg(db);

        sqlite3_close(db);
        db = nullptr;

        throw std::runtime_error("Could not create settings table: " + message);
    }
}

/**
 * @brief Destructor for the SqlSettingsRepository class.
 * @details Closes the SQLite database connection if it is still open.
 */
SqlSettingsRepository::~SqlSettingsRepository()
{
    if (db)
        sqlite3_close(db);

    db = nullptr;
}

/**
 * @brief Creates the settings table if it does not already exist.
 * @details Ensures the `app_settings` table is available for key/value storage.
 *
 * The table schema is:
 * - `key TEXT PRIMARY KEY`
 * - `value TEXT NOT NULL`
 *
 * @return `true` if table creation succeeded, `false` otherwise.
 */
bool SqlSettingsRepository::create_table() const
{
    if (!db)
        return false;

    const char* sql =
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
        std::cerr << "Settings table creation failed: "
        << (errorMessage ? errorMessage : "unknown error")
        << '\n';

        if (errorMessage)
            sqlite3_free(errorMessage);

        return false;
    }

    return true;
}

/**
 * @brief Retrieves a setting value by key.
 * @details Queries the settings table for the supplied key and stores the
 *          matching value in the output parameter.
 *
 * @param key Setting key to look up.
 * @param value Output parameter receiving the setting value if found.
 * @return `true` if the setting was found and copied into `value`,
 *         `false` otherwise.
 */
bool SqlSettingsRepository::get_setting(
    const std::string& key,
    std::string& value) const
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

/**
* @brief Stores a setting value by key.
* @details Inserts a new setting or updates the existing value if the key is
*          already present.
*
* The implementation uses an SQL upsert:
* - `INSERT ... ON CONFLICT(key) DO UPDATE`
*
* @param key Setting key to store.
* @param value Setting value to store.
* @return `true` if the setting was saved successfully, `false` otherwise.
*/
bool SqlSettingsRepository::set_setting(
    const std::string& key,
    const std::string& value)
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

/**
 * @brief Binds a text value to a SQLite statement parameter.
 * @details Uses `SQLITE_TRANSIENT` so SQLite copies the text.
 *
 * @param stmt Prepared SQLite statement.
 * @param index 1-based parameter index.
 * @param value Text value to bind.
 * @return `true` if binding succeeded, `false` otherwise.
 */
bool SqlSettingsRepository::bind_text(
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
 * @brief Reads a column value as text.
 * @details Converts a SQLite column value into a C++ string.
 *
 * @param stmt Executed SQLite statement.
 * @param index 0-based column index.
 * @return Column text, or an empty string if the column is `NULL`.
 */
std::string SqlSettingsRepository::column_text(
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
