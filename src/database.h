#pragma once

#include <sqlite3.h>

#include <string>

namespace asodu {

// Owns only the SQLite connection and connection-level pragmas. Runtime and
// legacy queries live in their own repositories, not in this class.
class Database {
public:
    explicit Database(std::string path);
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    bool open(std::string& error);
    void close();
    bool isOpen() const { return db_ != nullptr; }
    const std::string& path() const { return path_; }

    // Internal persistence gateways use this handle; UI code never does.
    sqlite3* handle() const { return db_; }

    bool ensureRuntimeSchema(std::string& error);

    // Repositories can join an outer unit of work. Only the outermost scope
    // issues BEGIN/COMMIT/ROLLBACK; any failed inner scope marks rollback-only.
    bool beginTransaction(std::string& error);
    bool finishTransaction(bool ok, std::string& error);

private:
    bool exec(const char* sql, std::string& error);

    sqlite3* db_ = nullptr;
    std::string path_;
    unsigned transactionDepth_ = 0;
    bool transactionRollbackOnly_ = false;
};

} // namespace asodu
