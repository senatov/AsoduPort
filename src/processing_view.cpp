#include "processing_view.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace asodu {
namespace {

std::string stateLabel(const ProcessingRow& row) {
    if (!row.alarms.processingValid)
        return "ERROR " + row.alarms.error;
    std::string result;
    if (row.alarms.validity)
        result += "V";
    if (row.alarms.regulation)
        result += "R";
    if (row.alarms.rate)
        result += "T";
    return result.empty() ? "OK" : "ALARM " + result;
}

const char* modeLabel(ComputedMode mode) {
    return mode == ComputedMode::Average ? "avg" : "int";
}

} // namespace

TProcessingView::TProcessingView(const TRect& bounds,
                                 const ProcessingSnapshot* snapshot)
    : TView(bounds), snapshot_(snapshot) {
    options |= ofSelectable;
    eventMask |= evKeyDown;
}

void TProcessingView::togglePage() {
    page_ = page_ == Page::Scaling ? Page::Reports : Page::Scaling;
    drawView();
}

void TProcessingView::writeRow(short y, const char* text, TColorAttr color) {
    const short width = size.x;
    if (y < 0 || y >= size.y || width <= 0)
        return;
    std::string clipped(text ? text : "");
    if (clipped.size() > static_cast<std::size_t>(width))
        clipped.resize(static_cast<std::size_t>(width));
    TDrawBuffer buffer;
    buffer.moveChar(0, ' ', color, static_cast<ushort>(width));
    buffer.moveStr(0, clipped.c_str(), color);
    writeLine(0, y, width, 1, buffer);
}

void TProcessingView::draw() {
    const TColorAttr normal = getColor(1);
    const TColorAttr header = getColor(2);
    const short width = size.x;
    const short height = size.y;
    if (width <= 0 || height <= 0)
        return;
    for (short y = 0; y < height; ++y)
        writeRow(y, "", normal);
    if (!snapshot_) {
        writeRow(0, "Processing snapshot is not available", normal);
        return;
    }
    if (page_ == Page::Scaling)
        drawScaling(width, height, normal, header);
    else
        drawReports(width, height, normal, header);
}

void TProcessingView::drawScaling(short width, short height,
                                  TColorAttr normal, TColorAttr header) {
    (void)width;
    writeRow(0, "SCALING + SETPOINTS: raw -> filtered -> engineering", header);
    writeRow(1, "TAG    RAW       FILTERED  VALUE     ACTIVE LIMITS     STATE", header);
    short y = 2;
    char line[512];
    for (const auto& row : snapshot_->rows) {
        if (y >= height - 1)
            break;
        if (row.discrete) {
            std::snprintf(line, sizeof line, "%-6s %9.1f %9.1f %9s %-17s %s",
                          row.code.c_str(), row.rawValue, row.filteredValue,
                          row.value > 0.5 ? "ON" : "OFF", "-", stateLabel(row).c_str());
        } else {
            std::snprintf(line, sizeof line,
                          "%-6s %9.3f %9.3f %9.3f %7.1f..%-7.1f %s",
                          row.code.c_str(), row.rawValue, row.filteredValue,
                          row.value, row.lowLimit, row.highLimit,
                          stateLabel(row).c_str());
        }
        writeRow(y++, line, normal);
    }
    if (height > 1)
        writeRow(height - 1,
                 "V=validity R=regulation T=rate; Tab: computed/reports",
                 header);
}

void TProcessingView::drawReports(short width, short height,
                                  TColorAttr normal, TColorAttr header) {
    (void)width;
    writeRow(0, "COMPUTED VALUES + SHIFT REPORTS (UTC)", header);
    writeRow(1, snapshot_->shiftLabel.c_str(), normal);
    writeRow(3, "REPORT BASE   MODE VALUE       SAMPLES ARCH", header);
    short y = 4;
    char line[512];
    for (const auto& value : snapshot_->computed) {
        if (y >= height - 1)
            break;
        std::snprintf(line, sizeof line, "%-6s %-6s  %-4s %10.4f %7llu %s",
                      value.reportCode.c_str(), value.baseTagCode.c_str(),
                      modeLabel(value.mode), value.value,
                      static_cast<unsigned long long>(value.sampleCount),
                      value.archiveEnabled ? "yes" : "no");
        writeRow(y++, line, value.valid ? normal : header);
    }
    if (y < height - 1)
        writeRow(y++, "", normal);
    if (y < height - 1)
        writeRow(y++, "RECENT FINALIZED / IMPORTED REPORTS", header);
    if (y < height - 1)
        writeRow(y++, "REPORT DATE        SHIFT VALUE       SAMPLES", header);
    for (const auto& report : snapshot_->completedReports) {
        if (y >= height - 1)
            break;
        std::snprintf(line, sizeof line, "%-6s %04d-%02d-%02d #%d   %10.4f %7llu",
                      report.reportCode.c_str(), report.shift.year,
                      report.shift.month, report.shift.day, report.shift.shift,
                      report.value,
                      static_cast<unsigned long long>(report.sampleCount));
        writeRow(y++, line, normal);
    }
    if (height > 1)
        writeRow(height - 1,
                 "sample_count=0 = imported C6 unknown; Tab: scaling", header);
}

void TProcessingView::handleEvent(TEvent& event) {
    if (event.what == evKeyDown &&
        (event.keyDown.keyCode == kbTab || event.keyDown.charScan.charCode == 'p' ||
         event.keyDown.charScan.charCode == 'P')) {
        togglePage();
        event.what = evNothing;
        return;
    }
    TView::handleEvent(event);
}

} // namespace asodu
