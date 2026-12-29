#pragma once

#include <cstddef>
#include <vector>

#define Uses_TView
#define Uses_TDrawBuffer
#define Uses_TWindow
#include <tvision/tv.h>

#include "emulator.h"

namespace asodu {

// Ring buffer of recent samples for one tag.
class TrendBuffer {
public:
    explicit TrendBuffer( std::size_t capacity = 600 );

    void add( double value );
    std::size_t count() const { return count_; }

    // Copies up to n most recent samples (oldest first) into out.
    // Returns the number of samples copied.
    std::size_t last( double *out, std::size_t n ) const;

private:
    std::vector<double> data_;
    std::size_t head_ = 0;
    std::size_t count_ = 0;
};

// Text-mode trend plot: braille dots (2x4 dots per character cell),
// one sample per dot column, newest sample on the right.
class TGraphView : public TView {
public:
    TGraphView( const TRect& bounds, const TrendBuffer* samples, const Channel* channel );

    void reload() { drawView(); }

    virtual void draw();

private:
    const TrendBuffer* samples_;
    const Channel* channel_;
};

// Trend window. close() hides the window instead of destroying it,
// so the application never holds a dangling pointer; the Trends menu
// shows the window again.
class TTrendWindow : public TWindow {
public:
    TTrendWindow( const TRect& bounds, TStringView title );

    virtual void close();
};

} // namespace asodu
