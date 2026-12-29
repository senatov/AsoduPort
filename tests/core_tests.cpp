#include "database.h"
#include "emulator.h"
#include "legacy_repository.h"
#include "layout.h"
#include "mimic_model.h"
#include "runtime_repository.h"
#include "slide.h"
#include "sqlite_utils.h"

#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include <unistd.h>

namespace fs = std::filesystem;

namespace {

void require(bool condition, const std::string& message) {
    if (!condition)
        throw std::runtime_error(message);
}

fs::path temporaryDirectory() {
    return fs::temp_directory_path() /
           ("asodu-core-tests-" + std::to_string(static_cast<long long>(getpid())));
}

void writeFile(const fs::path& path, const std::string& content) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    require(static_cast<bool>(output), "cannot write test file");
    output << content;
}

void testSlides(const fs::path& temp) {
    struct Expected {
        int width;
        int height;
        std::size_t lines;
        std::size_t polygons;
    };
    const std::array<Expected, 5> expected{{
        {572, 414, 1047, 215},
        {572, 414, 1002, 212},
        {572, 414, 802, 236},
        {572, 430, 1311, 435},
        {572, 414, 792, 253},
    }};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        char name[32];
        std::snprintf(name, sizeof name, "mel_%02zu.json", i + 1);
        asodu::Slide slide;
        require(slide.load((fs::path(ASODU_DATA_DIR) / name).string()),
                std::string("cannot load ") + name);
        require(slide.width() == expected[i].width &&
                    slide.height() == expected[i].height &&
                    slide.lines().size() == expected[i].lines &&
                    slide.polygons().size() == expected[i].polygons,
                std::string("unexpected vector counts for ") + name);
    }

    asodu::Slide preserved;
    require(preserved.load((fs::path(ASODU_DATA_DIR) / "mel_01.json").string()),
            "cannot load preservation fixture");
    const int oldWidth = preserved.width();
    const std::size_t oldLines = preserved.lines().size();
    const std::array<std::string, 6> malformed{{
        R"({"format":"wrong","width":10,"height":10,"lines":[],"polygons":[]})",
        R"({"format":"asodu-vector-1","width":1.5,"height":10,"lines":[],"polygons":[]})",
        R"({"format":"asodu-vector-1","width":10,"width":11,"height":10,"lines":[],"polygons":[]})",
        R"({"format":"asodu-vector-1","width":10,"height":10,"lines":{},"polygons":[]})",
        R"({"format":"asodu-vector-1","width":10,"height":10,"lines":[],"polygons":[]}) trailing",
        R"({"format":"asodu-vector-1","width":10,"height":10,"lines":[],"polygons":[)",
    }};
    for (std::size_t i = 0; i < malformed.size(); ++i) {
        const fs::path path = temp / ("malformed-" + std::to_string(i) + ".json");
        writeFile(path, malformed[i]);
        require(!preserved.load(path.string()), "malformed JSON was accepted");
        require(preserved.width() == oldWidth && preserved.lines().size() == oldLines,
                "failed load partially replaced the current slide");
    }
}

void testChannelValidation() {
    bool emptyRejected = false;
    try {
        asodu::Channel channel(asodu::ChannelConfig{"", "empty", 0.0, 1.0});
        (void)channel;
    } catch (const std::invalid_argument&) {
        emptyRejected = true;
    }
    require(emptyRejected, "empty channel code was accepted");

    bool limitsRejected = false;
    try {
        asodu::Channel channel(asodu::ChannelConfig{"X", "bad limits", 2.0, 1.0});
        (void)channel;
    } catch (const std::invalid_argument&) {
        limitsRejected = true;
    }
    require(limitsRejected, "unordered channel limits were accepted");
}

void testLayoutStore(const fs::path& temp) {
    const fs::path path = temp / "window-layout";
    const asodu::LayoutStore store(path.string());
    const std::vector<asodu::WindowLayoutEntry> expected{
        {"trend", 2, 1, 2, 30, 12, false},
        {"mimic", 1, 4, 5, 60, 30, true},
    };
    require(store.save(expected), "cannot save layout fixture");
    require(!fs::exists(path.string() + ".tmp"), "layout temporary file was not cleaned");
    require(store.save(expected), "cannot replace an existing layout atomically");
    const auto loaded = store.load();
    require(loaded.size() == expected.size(), "layout round-trip count mismatch");
    require(loaded[0].kind == "trend" && loaded[0].index == 2 &&
                loaded[0].x0 == 1 && loaded[0].y1 == 12 && !loaded[0].visible &&
                loaded[1].kind == "mimic" && loaded[1].visible,
            "layout round-trip values mismatch");
    {
        std::ofstream output(path, std::ios::app);
        output << "malformed row\n";
        output << "trend 0 1 2 3 4 1 extra\n";
    }
    require(store.load().size() == expected.size(), "malformed layout rows were accepted");
}

void testErrorBoundaries(const fs::path& temp) {
    asodu::Database unopened((temp / "unopened.db").string());
    asodu::RuntimeRepository runtime(unopened);
    std::vector<double> values;
    std::string error;
    require(!runtime.loadArchive("T-101", 10, values, error) &&
                error.find("not open") != std::string::npos,
            "repository accepted an unopened database");

    asodu::TelemetryEmulator emulator;
    bool nonFiniteRejected = false;
    try {
        emulator.update(std::numeric_limits<double>::quiet_NaN());
    } catch (const std::invalid_argument&) {
        nonFiniteRejected = true;
    }
    require(nonFiniteRejected, "non-finite simulation time was accepted");
}

void testSchemaVersion(const fs::path& temp) {
    const fs::path oldPath = temp / "old-schema.db";
    fs::copy_file(fs::path(ASODU_DB_PATH), oldPath,
                  fs::copy_options::overwrite_existing);
    {
        asodu::Database database(oldPath.string());
        std::string error;
        require(database.open(error), error);
        require(asodu::sql::exec(database.handle(), "PRAGMA user_version = 1", error), error);
        require(!database.ensureRuntimeSchema(error),
                "schema version 1 was accepted without migration");
        require(error.find("unsupported SQLite schema version") != std::string::npos,
                "schema version error is not actionable");
    }
    fs::remove(oldPath);

    const fs::path freshPath = temp / "fresh-schema.db";
    {
        asodu::Database database(freshPath.string());
        std::string error;
        require(database.open(error) && database.ensureRuntimeSchema(error), error);
        asodu::sql::Statement statement;
        require(asodu::sql::prepare(database.handle(), "PRAGMA user_version", statement, error), error);
        require(sqlite3_step(statement.value) == SQLITE_ROW &&
                    sqlite3_column_int(statement.value, 0) == 2,
                "fresh database did not receive schema version 2");
    }
    fs::remove(freshPath);
}

void testRepositories(const fs::path& temp) {
    const fs::path databasePath = temp / "runtime.db";
    fs::copy_file(fs::path(ASODU_DB_PATH), databasePath,
                  fs::copy_options::overwrite_existing);
    {
        asodu::Database database(databasePath.string());
        std::string error;
        require(database.open(error) && database.ensureRuntimeSchema(error), error);
        asodu::RuntimeRepository runtime(database);
        asodu::LegacyRepository legacy(database);
        asodu::TelemetryEmulator emulator;
        require(emulator.channels().size() == 8, "unexpected emulator channel count");
        require(runtime.seedDemoTags(emulator.channels(), error), error);

        const auto slideCode = legacy.slideCodeForFile("/tmp/MEL_01.sld", error);
        require(slideCode && *slideCode == 8, "slide basename normalization failed");
        std::vector<asodu::MimicElement> elements;
        require(legacy.loadMimicElements(*slideCode, elements, error), error);
        require(elements.size() == 8, "unexpected G11 element count");
        asodu::MimicIndicators indicators;
        require(asodu::mapLegacyMimicElements(
                    elements, emulator.channels(), legacy, 572, 414, indicators, error),
                error);
        require(indicators.mappedElements == 7 && indicators.unmappedElements == 1 &&
                    indicators.invalidElements == 0 && indicators.bars.size() == 7,
                "unexpected G11 mapping result");
        require(indicators.bars[0].x == 68 && indicators.bars[0].y == 233 &&
                    indicators.bars[0].w == 8 && indicators.bars[0].h == 95,
                "BGI Y-down to slide Y-up transform is incorrect");

        std::vector<double> before;
        require(runtime.loadArchive("T-101", 100000, before, error), error);
        emulator.update(1.0);
        require(runtime.saveChannels(emulator.channels(), 1.0, error), error);
        std::vector<double> after;
        require(runtime.loadArchive("T-101", 100000, after, error), error);
        require(after.size() == before.size() + 1, "analog archive sample was not saved");
    }
    fs::remove(databasePath);
}

} // namespace

int main() {
    const fs::path temp = temporaryDirectory();
    try {
        fs::remove_all(temp);
        fs::create_directories(temp);
        testChannelValidation();
        testSlides(temp);
        testLayoutStore(temp);
        testErrorBoundaries(temp);
        testSchemaVersion(temp);
        testRepositories(temp);
        fs::remove_all(temp);
        std::cout << "asodu core tests: OK\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "asodu core tests: " << error.what() << '\n';
        fs::remove_all(temp);
        return 1;
    }
}
