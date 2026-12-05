/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "event_repository.h"

#include <string>
#include <vector>

struct sqlite3;
struct sqlite3_stmt;

class SqlEventRepository : public IEventRepository
{
public:
    explicit SqlEventRepository(std::string filename);
    ~SqlEventRepository() override;

    void load() override;
    void save() const override;

    std::vector<Event> all_events() const override;
    std::vector<Event> events_for_date(const std::string& date) const override;
    bool has_event_on_date(const std::string& date) const override;

    void add_event(const Event& event) override;
    bool update_event(const Event& original, const Event& updated) override;
    bool remove_event(const Event& event) override;

private:
    bool create_table() const;

    std::vector<Event> query(
        const std::string& sql,
        const std::vector<std::string>& params) const;

        bool delete_by_fields(const Event& event) const;
        bool update_by_fields(const Event& original, const Event& updated) const;

        bool bind_text(
            sqlite3_stmt* stmt,
            int index,
            const std::string& value) const;

            bool bind_int(sqlite3_stmt* stmt, int index, int value) const;

            bool bind_int64(
                sqlite3_stmt* stmt,
                int index,
                std::int64_t value) const;

                bool bind_event_fields(
                    sqlite3_stmt* stmt,
                    int& index,
                    const Event& event) const;

                    std::string column_text(sqlite3_stmt* stmt, int index) const;
                    int column_int(sqlite3_stmt* stmt, int index) const;

                    Event event_from_statement(sqlite3_stmt* stmt) const;

                    sqlite3* db = nullptr;
};
