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
    transactionDepth_ = 0;
    transactionRollbackOnly_ = false;
}

bool Database::exec(const char* sqlText, std::string& error) {
    return sql::exec(db_, sqlText, error);
}

bool Database::beginTransaction(std::string& error) {
    error.clear();
    if (!db_) {
        error = "SQLite database is not open";
        return false;
    }
    if (transactionDepth_ == 0) {
        transactionRollbackOnly_ = false;
        if (!exec("BEGIN IMMEDIATE", error))
            return false;
    }
    ++transactionDepth_;
    return true;
}

bool Database::finishTransaction(bool ok, std::string& error) {
    if (transactionDepth_ == 0) {
        error = "no active SQLite transaction";
        return false;
    }
    if (!ok)
        transactionRollbackOnly_ = true;
    --transactionDepth_;
    if (transactionDepth_ > 0)
        return ok;

    const bool rollback = transactionRollbackOnly_ || !ok;
    transactionRollbackOnly_ = false;
    if (rollback) {
        std::string ignored;
        exec("ROLLBACK", ignored);
        if (error.empty())
            error = "SQLite transaction rolled back after an earlier error";
        return false;
    }
    if (exec("COMMIT", error))
        return true;
    std::string ignored;
    exec("ROLLBACK", ignored);
    return false;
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
    if (version != 0 && version != 2 && version != 3) {
        error = "unsupported SQLite schema version " + std::to_string(version) +
                "; regenerate it with tools/migrate_btrieve.py";
        return false;
    }

    // The migrated database already contains these tables. IF NOT EXISTS also
    // lets a fresh demo DB start, while legacy catalog tables remain optional.
    // DDL and user_version commit or roll back as one schema unit.
    if (!beginTransaction(error))
        return false;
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
        CREATE TABLE IF NOT EXISTS processing_profiles (
            tag_code TEXT PRIMARY KEY REFERENCES tags(code) ON UPDATE CASCADE ON DELETE CASCADE,
            legacy_key TEXT NOT NULL,
            enabled INTEGER NOT NULL DEFAULT 1,
            lbk REAL NOT NULL, hbk REAL NOT NULL,
            lbe REAL NOT NULL, hbe REAL NOT NULL,
            bkb REAL NOT NULL, bkc REAL NOT NULL, bkd REAL NOT NULL, bke REAL NOT NULL,
            k_ftr REAL NOT NULL,
            validity_low REAL, validity_high REAL,
            regulation_low REAL, regulation_high REAL,
            rate_low REAL, rate_high REAL,
            legacy_lbc REAL, legacy_hbc REAL, legacy_lrb REAL, legacy_hrb REAL,
            legacy_lsb REAL, legacy_hsb REAL,
            legacy_lbc_configured INTEGER NOT NULL DEFAULT 0,
            legacy_hbc_configured INTEGER NOT NULL DEFAULT 0,
            legacy_lrb_configured INTEGER NOT NULL DEFAULT 0,
            legacy_hrb_configured INTEGER NOT NULL DEFAULT 0,
            legacy_lsb_configured INTEGER NOT NULL DEFAULT 0,
            legacy_hsb_configured INTEGER NOT NULL DEFAULT 0,
            setpoint_source TEXT NOT NULL DEFAULT 'demo'
        );
        CREATE TABLE IF NOT EXISTS computed_profiles (
            report_code TEXT PRIMARY KEY,
            legacy_key TEXT NOT NULL UNIQUE,
            base_tag_code TEXT NOT NULL REFERENCES tags(code) ON UPDATE CASCADE,
            mode TEXT NOT NULL CHECK (mode IN ('average', 'integral')),
            legacy_flags INTEGER NOT NULL,
            enabled INTEGER NOT NULL DEFAULT 1,
            archive_enabled INTEGER NOT NULL DEFAULT 0,
            count_max INTEGER NOT NULL DEFAULT 1,
            archive_max INTEGER NOT NULL DEFAULT 1,
            archive_depth INTEGER NOT NULL DEFAULT 0,
            regulation_low REAL,
            regulation_high REAL
        );
        CREATE TABLE IF NOT EXISTS processing_samples (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            tag_code TEXT NOT NULL REFERENCES tags(code) ON UPDATE CASCADE ON DELETE CASCADE,
            raw_value REAL NOT NULL,
            filtered_value REAL NOT NULL,
            value REAL NOT NULL,
            simulation_time REAL NOT NULL,
            sampled_at REAL NOT NULL,
            processing_valid INTEGER NOT NULL,
            validity_alarm INTEGER NOT NULL,
            regulation_alarm INTEGER NOT NULL,
            rate_alarm INTEGER NOT NULL,
            error TEXT NOT NULL DEFAULT ''
        );
        CREATE INDEX IF NOT EXISTS processing_samples_tag_time
            ON processing_samples(tag_code, sampled_at, id);
        CREATE TABLE IF NOT EXISTS shift_schedule (
            slot INTEGER PRIMARY KEY CHECK (slot > 0),
            start_minute INTEGER NOT NULL,
            end_minute INTEGER NOT NULL
        );
        CREATE TABLE IF NOT EXISTS processing_settings (
            key TEXT PRIMARY KEY,
            value TEXT NOT NULL
        );
        CREATE TABLE IF NOT EXISTS shift_reports (
            report_code TEXT NOT NULL REFERENCES computed_profiles(report_code) ON UPDATE CASCADE,
            legacy_key TEXT NOT NULL,
            year INTEGER NOT NULL,
            month INTEGER NOT NULL,
            day INTEGER NOT NULL,
            shift INTEGER NOT NULL,
            start_minute INTEGER NOT NULL,
            end_minute INTEGER NOT NULL,
            value REAL NOT NULL,
            sample_count INTEGER NOT NULL,
            period_start INTEGER NOT NULL,
            period_end INTEGER NOT NULL,
            PRIMARY KEY (report_code, year, month, day, shift)
        );
        CREATE INDEX IF NOT EXISTS shift_reports_period
            ON shift_reports(period_end, report_code);
    )SQL", error)) {
        finishTransaction(false, error);
        return false;
    }
    if (version != 3 && !exec("PRAGMA user_version = 3", error)) {
        finishTransaction(false, error);
        return false;
    }
    return finishTransaction(true, error);
}

} // namespace asodu
