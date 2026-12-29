#include "legacy_repository.h"

#include "sqlite_utils.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace asodu {
namespace {

sqlite3* db(Database& database) {
    return database.handle();
}

std::string normalizedSlideName(std::string value) {
    const std::size_t slash = value.find_last_of("/\\");
    if (slash != std::string::npos)
        value.erase(0, slash + 1);
    const std::size_t dot = value.find_last_of('.');
    if (dot != std::string::npos)
        value.erase(dot);
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

} // namespace

std::optional<int> LegacyRepository::slideCodeForFile(
    const std::string& fileName, std::string& error) {
    error.clear();
    sql::Statement statement;
    if (!sql::prepare(
            db(database_),
            "SELECT slide_code,file_name FROM config_slide_catalog",
            statement,
            error))
        return std::nullopt;
    const std::string wanted = normalizedSlideName(fileName);
    while (true) {
        const int rc = sqlite3_step(statement.value);
        if (rc == SQLITE_DONE)
            return std::nullopt;
        if (rc != SQLITE_ROW) {
            error = sql::errorMessage(db(database_), "cannot read slide catalog");
            return std::nullopt;
        }
        if (normalizedSlideName(sql::columnText(statement.value, 1)) == wanted)
            return sqlite3_column_int(statement.value, 0);
    }
}

bool LegacyRepository::loadMimicElements(
    int slideCode,
    std::vector<MimicElement>& elements,
    std::string& error) {
    error.clear();
    sql::Statement statement;
    if (!sql::prepare(db(database_), R"SQL(
        SELECT slide_code,tag_key,element_type,x0,y0,x2,y2,color,r_meaning
        FROM config_mimic_elements
        WHERE slide_code=?1 ORDER BY record_id
    )SQL", statement, error))
        return false;
    sqlite3_bind_int(statement.value, 1, slideCode);
    std::vector<MimicElement> loaded;
    while (true) {
        const int rc = sqlite3_step(statement.value);
        if (rc == SQLITE_DONE) {
            elements = std::move(loaded);
            return true;
        }
        if (rc != SQLITE_ROW) {
            error = sql::errorMessage(db(database_), "cannot read mimic elements");
            return false;
        }
        MimicElement element;
        element.slideCode = sqlite3_column_int(statement.value, 0);
        element.tagKey = sql::columnText(statement.value, 1);
        element.type = sql::columnText(statement.value, 2);
        element.x0 = sqlite3_column_int(statement.value, 3);
        element.y0 = sqlite3_column_int(statement.value, 4);
        element.x2 = sqlite3_column_int(statement.value, 5);
        element.y2 = sqlite3_column_int(statement.value, 6);
        element.color = sqlite3_column_int(statement.value, 7);
        element.rMeaning = sqlite3_column_int(statement.value, 8);
        loaded.push_back(std::move(element));
    }
}

std::optional<std::string> LegacyRepository::tagCodeForLegacyKey(
    const std::string& legacyKey, std::string& error) {
    error.clear();
    sql::Statement statement;
    if (!sql::prepare(
            db(database_),
            "SELECT code FROM tags WHERE legacy_key=?1 LIMIT 1",
            statement,
            error))
        return std::nullopt;
    sql::bindText(statement.value, 1, legacyKey);
    const int rc = sqlite3_step(statement.value);
    if (rc == SQLITE_ROW)
        return sql::columnText(statement.value, 0);
    if (rc != SQLITE_DONE)
        error = sql::errorMessage(db(database_), "cannot read tag mapping");
    return std::nullopt;
}

} // namespace asodu
