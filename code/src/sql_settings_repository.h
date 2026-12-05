/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "settings_repository.h"

#include <string>

struct sqlite3;
struct sqlite3_stmt;

class SqlSettingsRepository : public ISettingsRepository
{
public:
    explicit SqlSettingsRepository(std::string filename);
    ~SqlSettingsRepository() override;

    bool get_setting(const std::string& key, std::string& value) const override;
    bool set_setting(const std::string& key, const std::string& value) override;

private:
    bool create_table() const;

    bool bind_text(
        sqlite3_stmt* stmt,
        int index,
        const std::string& value) const;

        std::string column_text(sqlite3_stmt* stmt, int index) const;

        sqlite3* db = nullptr;
};
