#pragma once

#include <sqlite3.h>

#include <string>

namespace asodu::sql {

struct Statement {
    sqlite3_stmt* value = nullptr;

    Statement() = default;
    ~Statement() { sqlite3_finalize(value); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
};

inline std::string errorMessage(sqlite3* db, const std::string& fallback) {
    return db ? sqlite3_errmsg(db) : fallback;
}

inline bool prepare(
    sqlite3* db, const char* sqlText, Statement& statement, std::string& error) {
    if (!db) {
        error = "SQLite database is not open";
        return false;
    }
    const int rc = sqlite3_prepare_v2(db, sqlText, -1, &statement.value, nullptr);
    if (rc != SQLITE_OK) {
        error = errorMessage(db, "cannot prepare SQLite statement");
        return false;
    }
    return true;
}

inline bool stepDone(sqlite3* db, sqlite3_stmt* statement, std::string& error) {
    const int rc = sqlite3_step(statement);
    if (rc != SQLITE_DONE) {
        error = errorMessage(db, "SQLite statement failed");
        return false;
    }
    return true;
}

inline void bindText(sqlite3_stmt* statement, int index, const std::string& value) {
    sqlite3_bind_text(statement, index, value.c_str(), -1, SQLITE_TRANSIENT);
}

inline std::string columnText(sqlite3_stmt* statement, int column) {
    const unsigned char* value = sqlite3_column_text(statement, column);
    return value ? reinterpret_cast<const char*>(value) : "";
}

inline void reset(Statement& statement) {
    sqlite3_reset(statement.value);
    sqlite3_clear_bindings(statement.value);
}

inline bool exec(sqlite3* db, const char* sqlText, std::string& error) {
    if (!db) {
        error = "SQLite database is not open";
        return false;
    }
    char* message = nullptr;
    const int rc = sqlite3_exec(db, sqlText, nullptr, nullptr, &message);
    if (rc != SQLITE_OK) {
        error = message ? message : errorMessage(db, "SQLite exec failed");
        sqlite3_free(message);
        return false;
    }
    return true;
}

} // namespace asodu::sql
