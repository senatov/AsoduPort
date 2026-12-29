#pragma once

#define Uses_TKeys
#define Uses_TView
#define Uses_TDrawBuffer
#define Uses_TEvent
#include <tvision/tv.h>

#include "processing.h"

namespace asodu {

// Text UI for the processing DTO.  It deliberately has no repository or
// emulator pointer; the composition root supplies a new snapshot on refresh.
class TProcessingView : public TView {
public:
    TProcessingView(const TRect& bounds, const ProcessingSnapshot* snapshot);

    void reload() { drawView(); }
    void togglePage();
    virtual void draw();
    virtual void handleEvent(TEvent& event);

private:
    enum class Page { Scaling, Reports };

    void writeRow(short y, const char* text, TColorAttr color);
    void drawScaling(short width, short height, TColorAttr normal,
                     TColorAttr header);
    void drawReports(short width, short height, TColorAttr normal,
                     TColorAttr header);

    const ProcessingSnapshot* snapshot_;
    Page page_ = Page::Scaling;
};

} // namespace asodu
