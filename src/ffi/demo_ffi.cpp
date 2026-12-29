#include "demo_ffi.h"

#include "gui_backend.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>

struct AsoduDemo {
    explicit AsoduDemo(const std::string& path) : backend(path) {}
    asodu::GuiBackend backend;
};

namespace {

void clearError(char* error, size_t capacity) {
    if (error && capacity > 0)
        error[0] = '\0';
}

void setError(char* error, size_t capacity, const std::string& message) {
    if (error && capacity > 0)
        std::snprintf(error, capacity, "%s", message.c_str());
}

template <size_t N>
void copyText(char (&destination)[N], const std::string& source) {
    std::snprintf(destination, N, "%s", source.c_str());
}

} // namespace

AsoduDemo* asodu_demo_create(const char* databasePath,
                             char* error, size_t errorCapacity) {
    clearError(error, errorCapacity);
    if (!databasePath || !*databasePath) {
        setError(error, errorCapacity, "database path is empty");
        return nullptr;
    }
    try {
        auto demo = std::make_unique<AsoduDemo>(databasePath);
        std::string message;
        if (!demo->backend.initialize(message)) {
            setError(error, errorCapacity, message);
            return nullptr;
        }
        return demo.release();
    } catch (const std::exception& exception) {
        setError(error, errorCapacity, exception.what());
        return nullptr;
    }
}

void asodu_demo_destroy(AsoduDemo* demo) {
    delete demo;
}

int asodu_demo_advance(AsoduDemo* demo, double simulationTime,
                       char* error, size_t errorCapacity) {
    clearError(error, errorCapacity);
    if (!demo) {
        setError(error, errorCapacity, "demo handle is null");
        return 0;
    }
    std::string message;
    const bool ok = demo->backend.advance(simulationTime, message);
    if (!ok)
        setError(error, errorCapacity, message);
    return ok ? 1 : 0;
}

int asodu_demo_persist(AsoduDemo* demo, double simulationTime,
                       char* error, size_t errorCapacity) {
    clearError(error, errorCapacity);
    if (!demo) {
        setError(error, errorCapacity, "demo handle is null");
        return 0;
    }
    std::string message;
    const bool ok = demo->backend.persist(simulationTime, message);
    if (!ok)
        setError(error, errorCapacity, message);
    return ok ? 1 : 0;
}

int asodu_demo_snapshot(AsoduDemo* demo, AsoduFfiSnapshot* output) {
    if (!demo || !output)
        return 0;
    *output = AsoduFfiSnapshot{};
    const auto snapshot = demo->backend.snapshot();
    if (snapshot.rows.size() > ASODU_FFI_MAX_CHANNELS ||
        snapshot.computed.size() > ASODU_FFI_MAX_COMPUTED)
        return 0;
    output->channel_count = snapshot.rows.size();
    for (size_t i = 0; i < snapshot.rows.size(); ++i) {
        const auto& source = snapshot.rows[i];
        auto& target = output->channels[i];
        copyText(target.code, source.code);
        copyText(target.name, source.name);
        target.raw_value = source.rawValue;
        target.filtered_value = source.filteredValue;
        target.value = source.value;
        target.low_limit = source.lowLimit;
        target.high_limit = source.highLimit;
        target.low_limit_set = source.hasLowLimit ? 1 : 0;
        target.high_limit_set = source.hasHighLimit ? 1 : 0;
        target.discrete = source.discrete ? 1 : 0;
        target.alarm = source.alarm ? 1 : 0;
        target.processing_valid = source.alarms.processingValid ? 1 : 0;
        target.validity_alarm = source.alarms.validity ? 1 : 0;
        target.regulation_alarm = source.alarms.regulation ? 1 : 0;
        target.rate_alarm = source.alarms.rate ? 1 : 0;
        copyText(target.error, source.alarms.error);
    }
    output->computed_count = snapshot.computed.size();
    for (size_t i = 0; i < snapshot.computed.size(); ++i) {
        const auto& source = snapshot.computed[i];
        auto& target = output->computed[i];
        copyText(target.report_code, source.reportCode);
        copyText(target.base_tag_code, source.baseTagCode);
        target.mode = source.mode == asodu::ComputedMode::Average ? 0 : 1;
        target.value = source.value;
        target.sample_count = source.sampleCount;
        target.valid = source.valid ? 1 : 0;
        target.archive_enabled = source.archiveEnabled ? 1 : 0;
        copyText(target.error, source.error);
    }
    output->report_count = std::min<size_t>(snapshot.completedReports.size(),
                                            ASODU_FFI_MAX_REPORTS);
    for (size_t i = 0; i < output->report_count; ++i) {
        const auto& source = snapshot.completedReports[i];
        auto& target = output->reports[i];
        copyText(target.report_code, source.reportCode);
        target.year = source.shift.year;
        target.month = source.shift.month;
        target.day = source.shift.day;
        target.shift = source.shift.shift;
        target.value = source.value;
        target.sample_count = source.sampleCount;
        target.period_start = source.periodStart;
        target.period_end = source.periodEnd;
    }
    copyText(output->shift_label, snapshot.shiftLabel);
    return 1;
}

int asodu_demo_load_indicators(AsoduDemo* demo, int slideIndex,
                               const char* file, int slideWidth, int slideHeight,
                               AsoduFfiMapping* output,
                               char* error, size_t errorCapacity) {
    clearError(error, errorCapacity);
    if (!demo || !file || !output) {
        setError(error, errorCapacity, "invalid indicator argument");
        return 0;
    }
    *output = AsoduFfiMapping{};
    asodu::MimicIndicators mapped;
    std::string message;
    if (!demo->backend.loadIndicators(slideIndex, file, slideWidth, slideHeight,
                                      mapped, message)) {
        setError(error, errorCapacity, message);
        return 0;
    }
    if (mapped.bars.size() + mapped.lamps.size() > ASODU_FFI_MAX_INDICATORS) {
        setError(error, errorCapacity, "too many mapped indicators");
        return 0;
    }
    output->mapped_count = mapped.mappedElements;
    output->unmapped_count = mapped.unmappedElements;
    output->invalid_count = mapped.invalidElements;
    for (const auto& bar : mapped.bars) {
        auto& target = output->items[output->count++];
        target.channel = bar.channel;
        target.kind = 0;
        target.x = bar.x;
        target.y = bar.y;
        target.w = bar.w;
        target.h = bar.h;
    }
    for (const auto& lamp : mapped.lamps) {
        auto& target = output->items[output->count++];
        target.channel = lamp.channel;
        target.kind = 1;
        target.x = lamp.x;
        target.y = lamp.y;
        target.r = lamp.r;
    }
    return 1;
}
