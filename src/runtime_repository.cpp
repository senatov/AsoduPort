#include "runtime_repository.h"

#include "sqlite_utils.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <string_view>
#include <utility>

namespace asodu {
namespace {

sqlite3* db(Database& database) {
    return database.handle();
}

const char* legacyKeyForCode(std::string_view code) {
    static constexpr std::array<std::pair<std::string_view, const char*>, 6> mappings{{
        {"T-101", "01040001"},
        {"P-101", "01040002"},
        {"F-101", "01040004"},
        {"L-101", "01040006"},
        {"V-101", "01040007"},
        {"X-101", "0104001D"},
    }};
    const auto it = std::find_if(mappings.begin(), mappings.end(), [&](const auto& mapping) {
        return mapping.first == code;
    });
    return it == mappings.end() ? nullptr : it->second;
}

bool begin(Database& database, std::string& error) {
    return database.beginTransaction(error);
}

bool finish(Database& database, bool ok, std::string& error) {
    return database.finishTransaction(ok, error);
}

} // namespace

bool RuntimeRepository::seedDemoTags(
    const std::vector<Channel>& channels, std::string& error) {
    error.clear();
    sql::Statement statement;
    if (!sql::prepare(db(database_), R"SQL(
        INSERT OR IGNORE INTO tags
            (code,name,legacy_key,low_limit,high_limit,discrete,alarm_when_on,map_source)
        VALUES (?,?,?,?,?,?,?,?)
    )SQL", statement, error))
        return false;
    if (!begin(database_, error))
        return false;

    bool ok = true;
    for (const Channel& channel : channels) {
        sql::reset(statement);
        sql::bindText(statement.value, 1, channel.code);
        sql::bindText(statement.value, 2, channel.name);
        const char* legacyKey = legacyKeyForCode(channel.code);
        if (legacyKey)
            sql::bindText(statement.value, 3, legacyKey);
        else
            sqlite3_bind_null(statement.value, 3);
        sqlite3_bind_double(statement.value, 4, channel.lowLimit);
        sqlite3_bind_double(statement.value, 5, channel.highLimit);
        sqlite3_bind_int(statement.value, 6, channel.discrete ? 1 : 0);
        sqlite3_bind_int(statement.value, 7, channel.alarmWhenOn ? 1 : 0);
        sql::bindText(statement.value, 8, legacyKey ? "legacy-key-demo" : "demo-only");
        if (!sql::stepDone(db(database_), statement.value, error)) {
            ok = false;
            break;
        }
    }
    return finish(database_, ok, error);
}

bool RuntimeRepository::saveChannels(
    const std::vector<Channel>& channels,
    double simulationTime,
    std::string& error) {
    error.clear();
    if (channels.empty())
        return true;
    if (!std::isfinite(simulationTime)) {
        error = "non-finite channel simulation time";
        return false;
    }
    for (const auto& channel : channels) {
        if (!std::isfinite(channel.value) || !std::isfinite(channel.lowLimit) ||
            !std::isfinite(channel.highLimit)) {
            error = "non-finite channel value or limit: " + channel.code;
            return false;
        }
    }
    sql::Statement current;
    sql::Statement archive;
    if (!sql::prepare(db(database_), R"SQL(
        INSERT INTO current_values
            (tag_code,value,low_limit,high_limit,discrete,alarm,simulation_time,sampled_at)
        VALUES (?,?,?,?,?,?,?,?)
        ON CONFLICT(tag_code) DO UPDATE SET
            value=excluded.value,
            low_limit=excluded.low_limit,
            high_limit=excluded.high_limit,
            discrete=excluded.discrete,
            alarm=excluded.alarm,
            simulation_time=excluded.simulation_time,
            sampled_at=excluded.sampled_at
    )SQL", current, error))
        return false;
    if (!sql::prepare(db(database_), R"SQL(
        INSERT INTO archive_values
            (tag_code,value,alarm,simulation_time,sampled_at)
        VALUES (?,?,?,?,?)
    )SQL", archive, error))
        return false;
    if (!begin(database_, error))
        return false;

    const double sampledAt = std::chrono::duration<double>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    bool ok = true;
    for (const Channel& channel : channels) {
        sql::reset(current);
        sql::bindText(current.value, 1, channel.code);
        sqlite3_bind_double(current.value, 2, channel.value);
        sqlite3_bind_double(current.value, 3, channel.lowLimit);
        sqlite3_bind_double(current.value, 4, channel.highLimit);
        sqlite3_bind_int(current.value, 5, channel.discrete ? 1 : 0);
        sqlite3_bind_int(current.value, 6, channel.alarm() ? 1 : 0);
        sqlite3_bind_double(current.value, 7, simulationTime);
        sqlite3_bind_double(current.value, 8, sampledAt);
        if (!sql::stepDone(db(database_), current.value, error)) {
            ok = false;
            break;
        }

        if (!channel.discrete) {
            sql::reset(archive);
            sql::bindText(archive.value, 1, channel.code);
            sqlite3_bind_double(archive.value, 2, channel.value);
            sqlite3_bind_int(archive.value, 3, channel.alarm() ? 1 : 0);
            sqlite3_bind_double(archive.value, 4, simulationTime);
            sqlite3_bind_double(archive.value, 5, sampledAt);
            if (!sql::stepDone(db(database_), archive.value, error)) {
                ok = false;
                break;
            }
        }
    }
    return finish(database_, ok, error);
}

bool RuntimeRepository::loadArchive(
    const std::string& tagCode,
    std::size_t limit,
    std::vector<double>& values,
    std::string& error) {
    error.clear();
    sql::Statement statement;
    if (!sql::prepare(db(database_), R"SQL(
        SELECT value FROM (
            SELECT value,sampled_at,id FROM archive_values
            WHERE tag_code=?1
            ORDER BY sampled_at DESC,id DESC
            LIMIT ?2
        ) ORDER BY sampled_at ASC,id ASC
    )SQL", statement, error))
        return false;
    sql::bindText(statement.value, 1, tagCode);
    const auto capped = std::min<std::size_t>(
        limit, static_cast<std::size_t>(std::numeric_limits<int>::max()));
    sqlite3_bind_int(statement.value, 2, static_cast<int>(capped));

    // Strong guarantee: a failed read does not leave a partially replaced history.
    std::vector<double> loaded;
    while (true) {
        const int rc = sqlite3_step(statement.value);
        if (rc == SQLITE_DONE) {
            values = std::move(loaded);
            return true;
        }
        if (rc != SQLITE_ROW) {
            error = sql::errorMessage(db(database_), "cannot read archive");
            return false;
        }
        loaded.push_back(sqlite3_column_double(statement.value, 0));
    }
}

} // namespace asodu
