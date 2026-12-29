#include "processing_repository.h"

#include "sqlite_utils.h"

#include <cmath>
#include <limits>
#include <string>
#include <utility>

namespace asodu {
namespace {

sqlite3* db(Database& database) {
    return database.handle();
}

std::optional<double> optionalDouble(sqlite3_stmt* statement, int column) {
    if (sqlite3_column_type(statement, column) == SQLITE_NULL)
        return std::nullopt;
    return sqlite3_column_double(statement, column);
}

std::optional<double> legacyDouble(sqlite3_stmt* statement,
                                   int valueColumn, int configuredColumn) {
    if (sqlite3_column_int(statement, configuredColumn) == 0)
        return std::nullopt;
    return optionalDouble(statement, valueColumn);
}

bool finiteColumn(sqlite3_stmt* statement, int column) {
    return sqlite3_column_type(statement, column) != SQLITE_NULL &&
           std::isfinite(sqlite3_column_double(statement, column));
}

bool finiteOptional(std::optional<double> value) {
    return !value || std::isfinite(*value);
}

bool readSetting(Database& database, const char* key, std::string& value,
                 std::string& error) {
    sql::Statement statement;
    if (!sql::prepare(db(database),
                      "SELECT value FROM processing_settings WHERE key=?1",
                      statement, error))
        return false;
    sql::bindText(statement.value, 1, key);
    const int rc = sqlite3_step(statement.value);
    if (rc == SQLITE_DONE) {
        error = std::string("missing processing setting: ") + key;
        return false;
    }
    if (rc != SQLITE_ROW) {
        error = sql::errorMessage(db(database), "cannot read processing setting");
        return false;
    }
    value = sql::columnText(statement.value, 0);
    return true;
}

bool parseInt64(const std::string& text, std::int64_t& value) {
    try {
        std::size_t used = 0;
        const long long parsed = std::stoll(text, &used);
        if (used != text.size())
            return false;
        value = static_cast<std::int64_t>(parsed);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool parseDouble(const std::string& text, double& value) {
    try {
        std::size_t used = 0;
        const double parsed = std::stod(text, &used);
        if (used != text.size() || !std::isfinite(parsed))
            return false;
        value = parsed;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool begin(Database& database, std::string& error) {
    return database.beginTransaction(error);
}

bool finish(Database& database, bool ok, std::string& error) {
    return database.finishTransaction(ok, error);
}

} // namespace

bool ProcessingRepository::loadProfiles(
    std::vector<ProcessingProfile>& profiles, std::string& error) {
    error.clear();
    sql::Statement statement;
    if (!sql::prepare(db(database_), R"SQL(
        SELECT tag_code,legacy_key,enabled,
               lbk,hbk,lbe,hbe,bkb,bkc,bkd,bke,k_ftr,
               validity_low,validity_high,regulation_low,regulation_high,
               rate_low,rate_high,
               legacy_lbc,legacy_hbc,legacy_lrb,legacy_hrb,legacy_lsb,legacy_hsb,
               legacy_lbc_configured,legacy_hbc_configured,
               legacy_lrb_configured,legacy_hrb_configured,
               legacy_lsb_configured,legacy_hsb_configured,setpoint_source
        FROM processing_profiles ORDER BY tag_code
    )SQL", statement, error))
        return false;

    std::vector<ProcessingProfile> loaded;
    while (true) {
        const int rc = sqlite3_step(statement.value);
        if (rc == SQLITE_DONE) {
            profiles = std::move(loaded);
            return true;
        }
        if (rc != SQLITE_ROW) {
            error = sql::errorMessage(db(database_), "cannot read processing profiles");
            return false;
        }
        for (int column = 3; column <= 11; ++column) {
            if (!finiteColumn(statement.value, column)) {
                error = "non-finite or missing G8 scaling coefficient";
                return false;
            }
        }
        ProcessingProfile profile;
        profile.tagCode = sql::columnText(statement.value, 0);
        profile.legacyKey = sql::columnText(statement.value, 1);
        profile.enabled = sqlite3_column_int(statement.value, 2) != 0;
        profile.scaling.lbk = sqlite3_column_double(statement.value, 3);
        profile.scaling.hbk = sqlite3_column_double(statement.value, 4);
        profile.scaling.lbe = sqlite3_column_double(statement.value, 5);
        profile.scaling.hbe = sqlite3_column_double(statement.value, 6);
        profile.scaling.bkb = sqlite3_column_double(statement.value, 7);
        profile.scaling.bkc = sqlite3_column_double(statement.value, 8);
        profile.scaling.bkd = sqlite3_column_double(statement.value, 9);
        profile.scaling.bke = sqlite3_column_double(statement.value, 10);
        profile.scaling.kFtr = sqlite3_column_double(statement.value, 11);
        profile.activeSetpoints.validityLow = optionalDouble(statement.value, 12);
        profile.activeSetpoints.validityHigh = optionalDouble(statement.value, 13);
        profile.activeSetpoints.regulationLow = optionalDouble(statement.value, 14);
        profile.activeSetpoints.regulationHigh = optionalDouble(statement.value, 15);
        profile.activeSetpoints.rateLow = optionalDouble(statement.value, 16);
        profile.activeSetpoints.rateHigh = optionalDouble(statement.value, 17);
        profile.legacySetpoints.validityLow = legacyDouble(statement.value, 18, 24);
        profile.legacySetpoints.validityHigh = legacyDouble(statement.value, 19, 25);
        profile.legacySetpoints.regulationLow = legacyDouble(statement.value, 20, 26);
        profile.legacySetpoints.regulationHigh = legacyDouble(statement.value, 21, 27);
        profile.legacySetpoints.rateLow = legacyDouble(statement.value, 22, 28);
        profile.legacySetpoints.rateHigh = legacyDouble(statement.value, 23, 29);
        profile.setpointSource = sql::columnText(statement.value, 30);
        const auto allOptional = {
            profile.activeSetpoints.validityLow,
            profile.activeSetpoints.validityHigh,
            profile.activeSetpoints.regulationLow,
            profile.activeSetpoints.regulationHigh,
            profile.activeSetpoints.rateLow,
            profile.activeSetpoints.rateHigh,
            profile.legacySetpoints.validityLow,
            profile.legacySetpoints.validityHigh,
            profile.legacySetpoints.regulationLow,
            profile.legacySetpoints.regulationHigh,
            profile.legacySetpoints.rateLow,
            profile.legacySetpoints.rateHigh,
        };
        for (const auto& value : allOptional) {
            if (!finiteOptional(value)) {
                error = "non-finite processing setpoint";
                return false;
            }
        }
        loaded.push_back(std::move(profile));
    }
}

bool ProcessingRepository::loadComputedDefinitions(
    std::vector<ComputedDefinition>& definitions, std::string& error) {
    error.clear();
    sql::Statement statement;
    if (!sql::prepare(db(database_), R"SQL(
        SELECT report_code,legacy_key,base_tag_code,mode,legacy_flags,
               enabled,archive_enabled,count_max,archive_max,archive_depth,
               regulation_low,regulation_high
        FROM computed_profiles ORDER BY report_code
    )SQL", statement, error))
        return false;
    std::vector<ComputedDefinition> loaded;
    while (true) {
        const int rc = sqlite3_step(statement.value);
        if (rc == SQLITE_DONE) {
            definitions = std::move(loaded);
            return true;
        }
        if (rc != SQLITE_ROW) {
            error = sql::errorMessage(db(database_), "cannot read computed profiles");
            return false;
        }
        ComputedDefinition definition;
        definition.reportCode = sql::columnText(statement.value, 0);
        definition.legacyKey = sql::columnText(statement.value, 1);
        definition.baseTagCode = sql::columnText(statement.value, 2);
        const std::string mode = sql::columnText(statement.value, 3);
        if (mode == "average")
            definition.mode = ComputedMode::Average;
        else if (mode == "integral")
            definition.mode = ComputedMode::Integral;
        else {
            error = "unknown computed mode: " + mode;
            return false;
        }
        definition.legacyFlags = static_cast<unsigned>(sqlite3_column_int(statement.value, 4));
        definition.enabled = sqlite3_column_int(statement.value, 5) != 0;
        definition.archiveEnabled = sqlite3_column_int(statement.value, 6) != 0;
        definition.countMax = sqlite3_column_int(statement.value, 7);
        definition.archiveMax = sqlite3_column_int(statement.value, 8);
        definition.archiveDepth = sqlite3_column_int(statement.value, 9);
        definition.regulationLow = optionalDouble(statement.value, 10);
        definition.regulationHigh = optionalDouble(statement.value, 11);
        if (!finiteOptional(definition.regulationLow) ||
            !finiteOptional(definition.regulationHigh)) {
            error = "non-finite computed regulation limit";
            return false;
        }
        loaded.push_back(std::move(definition));
    }
}

bool ProcessingRepository::loadShiftConfiguration(
    ShiftSchedule& schedule, std::int64_t& baseEpochSeconds,
    double& clockScale, std::string& error) {
    error.clear();
    sql::Statement statement;
    if (!sql::prepare(db(database_),
                      "SELECT start_minute,end_minute FROM shift_schedule ORDER BY slot",
                      statement, error))
        return false;
    std::vector<ShiftSlot> slots;
    while (true) {
        const int rc = sqlite3_step(statement.value);
        if (rc == SQLITE_DONE)
            break;
        if (rc != SQLITE_ROW) {
            error = sql::errorMessage(db(database_), "cannot read shift schedule");
            return false;
        }
        slots.push_back(ShiftSlot{sqlite3_column_int(statement.value, 0),
                                  sqlite3_column_int(statement.value, 1)});
    }
    if (slots.empty()) {
        error = "shift schedule is empty; regenerate the demo database";
        return false;
    }
    std::string text;
    std::int64_t retention = 0;
    std::int64_t base = 0;
    double scale = 0.0;
    if (!readSetting(database_, "shift_retention_days", text, error) ||
        !parseInt64(text, retention) || retention <= 0 ||
        retention > std::numeric_limits<int>::max()) {
        if (error.empty())
            error = "invalid shift retention setting";
        return false;
    }
    if (!readSetting(database_, "demo_clock_base_epoch", text, error) ||
        !parseInt64(text, base)) {
        if (error.empty())
            error = "invalid demo clock base setting";
        return false;
    }
    if (!readSetting(database_, "demo_clock_scale", text, error) ||
        !parseDouble(text, scale) || scale <= 0.0) {
        if (error.empty())
            error = "invalid demo clock scale setting";
        return false;
    }
    try {
        ShiftSchedule loaded;
        loaded.setSlots(std::move(slots));
        loaded.setRetentionDays(static_cast<int>(retention));
        schedule = std::move(loaded);
        baseEpochSeconds = base;
        clockScale = scale;
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

bool ProcessingRepository::saveSamples(
    const std::vector<Channel>& channels, double simulationTime,
    double sampledAt, std::string& error) {
    error.clear();
    if (channels.empty())
        return true;
    if (!std::isfinite(simulationTime) || !std::isfinite(sampledAt)) {
        error = "non-finite processing sample timestamp";
        return false;
    }
    sql::Statement statement;
    if (!sql::prepare(db(database_), R"SQL(
        INSERT INTO processing_samples
            (tag_code,raw_value,filtered_value,value,simulation_time,sampled_at,
             processing_valid,validity_alarm,regulation_alarm,rate_alarm,error)
        VALUES (?,?,?,?,?,?,?,?,?,?,?)
    )SQL", statement, error))
        return false;
    if (!begin(database_, error))
        return false;
    bool ok = true;
    for (const auto& channel : channels) {
        if (!std::isfinite(channel.rawValue) ||
            !std::isfinite(channel.filteredValue) ||
            !std::isfinite(channel.value)) {
            error = "non-finite processing sample for " + channel.code;
            ok = false;
            break;
        }
        sql::reset(statement);
        sql::bindText(statement.value, 1, channel.code);
        sqlite3_bind_double(statement.value, 2, channel.rawValue);
        sqlite3_bind_double(statement.value, 3, channel.filteredValue);
        sqlite3_bind_double(statement.value, 4, channel.value);
        sqlite3_bind_double(statement.value, 5, simulationTime);
        sqlite3_bind_double(statement.value, 6, sampledAt);
        sqlite3_bind_int(statement.value, 7, channel.alarms.processingValid ? 1 : 0);
        sqlite3_bind_int(statement.value, 8, channel.alarms.validity ? 1 : 0);
        sqlite3_bind_int(statement.value, 9, channel.alarms.regulation ? 1 : 0);
        sqlite3_bind_int(statement.value, 10, channel.alarms.rate ? 1 : 0);
        sql::bindText(statement.value, 11, channel.alarms.error);
        if (!sql::stepDone(db(database_), statement.value, error)) {
            ok = false;
            break;
        }
    }
    return finish(database_, ok, error);
}

} // namespace asodu
