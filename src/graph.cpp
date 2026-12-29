#include "graph.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace asodu {

// ---------- TrendBuffer ----------

TrendBuffer::TrendBuffer( std::size_t capacity )
    : data_( capacity )
{
}

void TrendBuffer::add( double value )
{
    data_[head_] = value;
    head_ = ( head_ + 1 ) % data_.size();
    if( count_ < data_.size() )
        ++count_;
}

std::size_t TrendBuffer::last( double *out, std::size_t n ) const
{
    std::size_t total = std::min( n, count_ );
    std::size_t start = ( head_ + data_.size() - total ) % data_.size();
    for( std::size_t i = 0; i < total; ++i )
        out[i] = data_[( start + i ) % data_.size()];
    return total;
}

// ---------- helpers ----------

namespace {

void appendUtf8( std::string& s, unsigned cp )
{
    if( cp < 0x80 )
        {
        s += (char)cp;
        }
    else if( cp < 0x800 )
        {
        s += (char)( 0xC0 | ( cp >> 6 ) );
        s += (char)( 0x80 | ( cp & 0x3F ) );
        }
    else
        {
        s += (char)( 0xE0 | ( cp >> 12 ) );
        s += (char)( 0x80 | ( ( cp >> 6 ) & 0x3F ) );
        s += (char)( 0x80 | ( cp & 0x3F ) );
        }
}

// Braille dot bit for column dx (0..1), row dy (0..3).
unsigned brailleBit( int dx, int dy )
{
    static const unsigned bits[2][4] = {
        { 0x01, 0x02, 0x04, 0x40 },
        { 0x08, 0x10, 0x20, 0x80 }
    };
    return bits[dx][dy];
}

} // namespace

// ---------- TGraphView ----------

TGraphView::TGraphView( const TRect& bounds, const TrendBuffer* samples, const Channel* channel )
    : TView( bounds ), samples_( samples ), channel_( channel )
{
}

void TGraphView::draw()
{
    TColorAttr color = getColor( 1 );
    short w = size.x;
    short h = size.y;
    if( w <= 0 || h <= 0 )
        return;

    // Header: tag, current value, range, alarm state.
    char head[192];
    if( channel_->discrete )
        std::snprintf( head, sizeof head, " %s %s  %s%s",
                       channel_->code.c_str(), channel_->name.c_str(),
                       channel_->value > 0.5 ? "ON" : "OFF",
                       channel_->alarm() ? "  ALARM" : "" );
    else
        std::snprintf( head, sizeof head, " %s %s  %.2f  [%g..%g]%s",
                       channel_->code.c_str(), channel_->name.c_str(),
                       channel_->value,
                       channel_->lowLimit, channel_->highLimit,
                       channel_->alarm() ? "  ALARM" : "" );

    TDrawBuffer buf;
    buf.moveChar( 0, ' ', color, (ushort)w );
    buf.moveStr( 0, head, color );
    writeLine( 0, 0, w, 1, buf );

    if( h <= 1 )
        return;

    // Dot grid dimensions: each cell is 2x4 dots.
    const int W = w * 2;
    const int H = ( h - 1 ) * 4;

    // Value range with a 10% margin.
    double vmin, vmax;
    if( channel_->discrete )
        {
        vmin = 0.0;
        vmax = 1.0;
        }
    else
        {
        vmin = channel_->lowLimit;
        vmax = channel_->highLimit;
        }
    if( vmax <= vmin )
        {
        vmin = 0.0;
        vmax = 1.0;
        }
    double margin = ( vmax - vmin ) * 0.1;
    vmin -= margin;
    vmax += margin;

    std::vector<double> vals( W );
    std::size_t n = samples_->last( vals.data(), W );

    std::vector<unsigned char> grid( (std::size_t)W * H, 0 );
    auto mapY = [&]( double v ) {
        double t = ( vmax - v ) / ( vmax - vmin );
        if( t < 0 ) t = 0;
        if( t > 1 ) t = 1;
        return (int)( t * ( H - 1 ) + 0.5 );
    };

    for( std::size_t i = 0; i < n; ++i )
        {
        int x = W - (int)n + (int)i;
        int y = mapY( vals[i] );
        if( i > 0 )
            {
            // Vertical segment to the previous sample: continuous line.
            int y0 = mapY( vals[i - 1] );
            for( int yy = std::min( y0, y ); yy <= std::max( y0, y ); ++yy )
                grid[(std::size_t)yy * W + x] = 1;
            }
        else
            grid[(std::size_t)y * W + x] = 1;
        }

    // Emit braille cells row by row.
    for( short cy = 0; cy < h - 1; ++cy )
        {
        std::string row;
        row.reserve( (std::size_t)w * 3 );
        for( short cx = 0; cx < w; ++cx )
            {
            unsigned bits = 0;
            for( int dy = 0; dy < 4; ++dy )
                for( int dx = 0; dx < 2; ++dx )
                    {
                    int gx = 2 * cx + dx;
                    int gy = 4 * cy + dy;
                    if( grid[(std::size_t)gy * W + gx] )
                        bits |= brailleBit( dx, dy );
                    }
            appendUtf8( row, 0x2800 + bits );
            }
        TDrawBuffer line;
        line.moveChar( 0, ' ', color, (ushort)w );
        line.moveStr( 0, row.c_str(), color );
        writeLine( 0, cy + 1, w, 1, line );
        }
}

// ---------- TTrendWindow ----------

TTrendWindow::TTrendWindow( const TRect& bounds, TStringView title )
    : TWindowInit( &TWindow::initFrame ), // virtual base: initialized by the most-derived class
      TWindow( bounds, title, wnNoNumber )
{
}

void TTrendWindow::close()
{
    hide(); // keep the object alive; the Trends menu shows it again
}

} // namespace asodu
