/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "event.h"
#include "event_repository.h"

struct sqlite3;
struct sqlite3_stmt;

class SqlEventRepository final : public IEventRepository
{
public:
    explicit SqlEventRepository(std::string filename);

    ~SqlEventRepository() override;

    SqlEventRepository(const SqlEventRepository&) = delete;
    SqlEventRepository& operator=(const SqlEventRepository&) = delete;

    void load() override;
    void save() const override;

    std::vector<Event> all_events() const override;
    std::vector<Event> events_for_date(const std::string& date) const override;
    bool has_event_on_date(const std::string& date) const override;

    void add_event(const Event& event) override;
    bool remove_event(const Event& event) override;
    bool update_event(const Event& original, const Event& updated) override;

    bool get_setting(const std::string& key, std::string& value) const override;
    bool set_setting(const std::string& key, const std::string& value) override;

private:
    bool create_table() const;

    std::vector<Event> query(
        const std::string& sql,
        const std::vector<std::string>& params) const;

    bool delete_by_fields(const Event& event) const;
    bool update_by_fields(const Event& original, const Event& updated) const;

    static bool bind_text(sqlite3_stmt* stmt, int index, const std::string& value);
    static bool bind_int(sqlite3_stmt* stmt, int index, int value);
    static bool bind_int64(sqlite3_stmt* stmt, int index, std::int64_t value);

    static bool bind_event_fields(
        sqlite3_stmt* stmt,
        int& index,
        const Event& event);

    static std::string column_text(sqlite3_stmt* stmt, int index);
    static int column_int(sqlite3_stmt* stmt, int index);

    static Event event_from_statement(sqlite3_stmt* stmt);

    sqlite3* db = nullptr;
};
