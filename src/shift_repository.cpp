#include "shift_repository.h"

#include "sqlite_utils.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace asodu {
namespace {

sqlite3* db(Database& database) {
    return database.handle();
}

bool begin(Database& database, std::string& error) {
    return database.beginTransaction(error);
}

bool finish(Database& database, bool ok, std::string& error) {
    return database.finishTransaction(ok, error);
}

} // namespace

bool ShiftReportRepository::saveReports(
    const std::vector<ShiftReport>& reports, std::string& error) {
    error.clear();
    if (reports.empty())
        return true;
    sql::Statement statement;
    if (!sql::prepare(db(database_), R"SQL(
        INSERT INTO shift_reports
            (report_code,legacy_key,year,month,day,shift,start_minute,end_minute,
             value,sample_count,period_start,period_end)
        VALUES (?,?,?,?,?,?,?,?,?,?,?,?)
        ON CONFLICT(report_code,year,month,day,shift) DO UPDATE SET
            legacy_key=excluded.legacy_key,
            start_minute=excluded.start_minute,
            end_minute=excluded.end_minute,
            value=excluded.value,
            sample_count=excluded.sample_count,
            period_start=excluded.period_start,
            period_end=excluded.period_end
    )SQL", statement, error))
        return false;
    if (!begin(database_, error))
        return false;
    bool ok = true;
    for (const auto& report : reports) {
        if (!std::isfinite(report.value) || report.sampleCount >
                static_cast<std::uint64_t>(std::numeric_limits<sqlite3_int64>::max())) {
            error = "invalid shift report value or sample count";
            ok = false;
            break;
        }
        sql::reset(statement);
        sql::bindText(statement.value, 1, report.reportCode);
        sql::bindText(statement.value, 2, report.legacyKey);
        sqlite3_bind_int(statement.value, 3, report.shift.year);
        sqlite3_bind_int(statement.value, 4, report.shift.month);
        sqlite3_bind_int(statement.value, 5, report.shift.day);
        sqlite3_bind_int(statement.value, 6, report.shift.shift);
        sqlite3_bind_int(statement.value, 7, report.shift.startMinute);
        sqlite3_bind_int(statement.value, 8, report.shift.endMinute);
        sqlite3_bind_double(statement.value, 9, report.value);
        sqlite3_bind_int64(statement.value, 10,
                           static_cast<sqlite3_int64>(report.sampleCount));
        sqlite3_bind_int64(statement.value, 11, report.periodStart);
        sqlite3_bind_int64(statement.value, 12, report.periodEnd);
        if (!sql::stepDone(db(database_), statement.value, error)) {
            ok = false;
            break;
        }
    }
    return finish(database_, ok, error);
}

bool ShiftReportRepository::loadReports(
    std::size_t limit, std::vector<ShiftReport>& reports, std::string& error) {
    error.clear();
    sql::Statement statement;
    if (!sql::prepare(db(database_), R"SQL(
        SELECT report_code,legacy_key,year,month,day,shift,start_minute,end_minute,
               value,sample_count,period_start,period_end
        FROM shift_reports
        ORDER BY period_start DESC,report_code ASC
        LIMIT ?1
    )SQL", statement, error))
        return false;
    const auto capped = std::min<std::size_t>(
        limit, static_cast<std::size_t>(std::numeric_limits<int>::max()));
    sqlite3_bind_int(statement.value, 1, static_cast<int>(capped));
    std::vector<ShiftReport> loaded;
    while (true) {
        const int rc = sqlite3_step(statement.value);
        if (rc == SQLITE_DONE) {
            reports = std::move(loaded);
            return true;
        }
        if (rc != SQLITE_ROW) {
            error = sql::errorMessage(db(database_), "cannot read shift reports");
            return false;
        }
        ShiftReport report;
        report.reportCode = sql::columnText(statement.value, 0);
        report.legacyKey = sql::columnText(statement.value, 1);
        report.shift.year = sqlite3_column_int(statement.value, 2);
        report.shift.month = sqlite3_column_int(statement.value, 3);
        report.shift.day = sqlite3_column_int(statement.value, 4);
        report.shift.shift = sqlite3_column_int(statement.value, 5);
        report.shift.startMinute = sqlite3_column_int(statement.value, 6);
        report.shift.endMinute = sqlite3_column_int(statement.value, 7);
        report.value = sqlite3_column_double(statement.value, 8);
        const sqlite3_int64 count = sqlite3_column_int64(statement.value, 9);
        report.periodStart = sqlite3_column_int64(statement.value, 10);
        report.periodEnd = sqlite3_column_int64(statement.value, 11);
        report.shift.epochSeconds = report.periodStart;
        if (!std::isfinite(report.value) || count < 0) {
            error = "invalid persisted shift report";
            return false;
        }
        report.sampleCount = static_cast<std::uint64_t>(count);
        loaded.push_back(std::move(report));
    }
}

bool ShiftReportRepository::pruneReports(
    std::int64_t cutoffEpochSeconds, std::size_t& pruned, std::string& error) {
    error.clear();
    pruned = 0;
    sql::Statement statement;
    if (!sql::prepare(db(database_),
                      "DELETE FROM shift_reports WHERE period_end < ?1",
                      statement, error))
        return false;
    sqlite3_bind_int64(statement.value, 1, cutoffEpochSeconds);
    if (!sql::stepDone(db(database_), statement.value, error))
        return false;
    const int changes = sqlite3_changes(db(database_));
    if (changes < 0) {
        error = "cannot read shift report prune count";
        return false;
    }
    pruned = static_cast<std::size_t>(changes);
    return true;
}

} // namespace asodu
