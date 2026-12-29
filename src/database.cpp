#include "database.h"

#include "sqlite_utils.h"

#include <utility>

namespace asodu {

Database::Database(std::string path) : path_(std::move(path)) {}

Database::~Database() {
    close();
}

bool Database::open(std::string& error) {
    if (db_)
        return true;
    if (path_.empty()) {
        error = "SQLite path is empty";
        return false;
    }
    const int rc = sqlite3_open_v2(
        path_.c_str(), &db_,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
        nullptr);
    if (rc != SQLITE_OK) {
        error = sql::errorMessage(db_, "cannot open SQLite database");
        close();
        return false;
    }
    sqlite3_busy_timeout(db_, 3000);
    return exec("PRAGMA foreign_keys = ON", error);
}

void Database::close() {
    if (db_) {
        sqlite3_close_v2(db_);
        db_ = nullptr;
    }
}

bool Database::exec(const char* sqlText, std::string& error) {
    return sql::exec(db_, sqlText, error);
}

bool Database::ensureRuntimeSchema(std::string& error) {
    error.clear();
    int version = 0;
    {
        sql::Statement versionStatement;
        if (!sql::prepare(db_, "PRAGMA user_version", versionStatement, error))
            return false;
        const int versionRc = sqlite3_step(versionStatement.value);
        if (versionRc == SQLITE_ROW)
            version = sqlite3_column_int(versionStatement.value, 0);
        else if (versionRc != SQLITE_DONE) {
            error = sql::errorMessage(db_, "cannot read SQLite schema version");
            return false;
        }
    }
    if (version != 0 && version != 2) {
        error = "unsupported SQLite schema version " + std::to_string(version) +
                "; regenerate it with tools/migrate_btrieve.py";
        return false;
    }

    // The migrated database already contains these tables. IF NOT EXISTS also
    // lets a fresh demo DB start, while legacy catalog tables remain optional.
    if (!exec(R"SQL(
        CREATE TABLE IF NOT EXISTS tags (
            code TEXT PRIMARY KEY,
            name TEXT NOT NULL,
            legacy_key TEXT,
            low_limit REAL NOT NULL,
            high_limit REAL NOT NULL,
            discrete INTEGER NOT NULL DEFAULT 0,
            alarm_when_on INTEGER NOT NULL DEFAULT 0,
            map_source TEXT NOT NULL DEFAULT 'demo'
        );
        CREATE TABLE IF NOT EXISTS current_values (
            tag_code TEXT PRIMARY KEY REFERENCES tags(code) ON UPDATE CASCADE,
            value REAL NOT NULL,
            low_limit REAL NOT NULL,
            high_limit REAL NOT NULL,
            discrete INTEGER NOT NULL,
            alarm INTEGER NOT NULL,
            simulation_time REAL NOT NULL,
            sampled_at REAL NOT NULL
        );
        CREATE TABLE IF NOT EXISTS archive_values (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            tag_code TEXT NOT NULL REFERENCES tags(code) ON UPDATE CASCADE,
            value REAL NOT NULL,
            alarm INTEGER NOT NULL,
            simulation_time REAL NOT NULL,
            sampled_at REAL NOT NULL
        );
        CREATE INDEX IF NOT EXISTS archive_values_tag_time
            ON archive_values(tag_code, sampled_at, id);
    )SQL", error))
        return false;
    if (version == 0)
        return exec("PRAGMA user_version = 2", error);
    return true;
}

} // namespace asodu
