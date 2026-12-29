/*
 * ASODU — native port to modern C++ (C++20 + tvision)
 * Original: Borland C++ / Turbo Vision / BGI / Btrieve, MS-DOS, 1995
 * Original sources: ../legacy (transcoded to UTF-8)
 *
 * Data source: software telemetry emulator (src/emulator.cpp).
 * Trends: braille text-mode plots in separate windows (src/graph.cpp).
 * Mimic diagrams: animated AutoCAD SLD background + lamps/bars (src/mimic.cpp).
 * No hardware ADC, no serial ports and no "virtual disk" are required.
 *
 * Usage: asodu [--full]
 *   --full  open the full demo layout (extra trends and mimic diagrams)
 *
 * Layout (wide terminals): values + first mimic in the left column,
 * trends stacked in the middle column, extra mimics in the right column.
 */

#define Uses_TKeys
#define Uses_TApplication
#define Uses_TEvent
#define Uses_TRect
#define Uses_TDialog
#define Uses_TStaticText
#define Uses_TParamText
#define Uses_TButton
#define Uses_TMenuBar
#define Uses_TSubMenu
#define Uses_TMenuItem
#define Uses_TStatusLine
#define Uses_TStatusItem
#define Uses_TStatusDef
#define Uses_TDeskTop
#define Uses_TWindow
#include <tvision/tv.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "emulator.h"
#include "graph.h"
#include "mimic.h"

#ifndef ASODU_DATA_DIR
#define ASODU_DATA_DIR "legacy/data"
#endif

const int cmAsoduAbout = 100;
const int cmTrendBase = 110; // + channel index
const int cmMimicBase = 130; // + slide index (MEL_01..MEL_05)

struct TrendSlot {
    asodu::TTrendWindow* win = nullptr;
    asodu::TGraphView* view = nullptr;
};

struct MimicSlot {
    asodu::TTrendWindow* win = nullptr;
    asodu::TMimicView* view = nullptr;
};

class TAsoduApp : public TApplication
{
public:
    TAsoduApp( bool fullDemo = false );
    virtual void handleEvent( TEvent& event );
    virtual void idle();
    static TMenuBar *initMenuBar( TRect );
    static TStatusLine *initStatusLine( TRect );

private:
    void aboutBox();
    void refreshValues();
    void openTrend( int idx );
    void openMimic( int idx );
    TRect trendRect( int idx, short W, short H ) const;
    TRect mimicRect( int idx, short W, short H ) const;
    double elapsed() const;

    asodu::TelemetryEmulator emulator_;
    std::vector<TParamText*> rows_;
    std::vector<asodu::TrendBuffer> trends_;
    std::vector<TrendSlot> slots_;
    std::array<asodu::Slide, 5> slides_;
    std::vector<MimicSlot> mimicSlots_;
    std::chrono::steady_clock::time_point start_;
    double lastUpdate_ = -1.0;
    short valuesRight_ = 54;
    bool fullDemo_ = false;
};

TAsoduApp::TAsoduApp( bool fullDemo ) :
    TProgInit( &TAsoduApp::initStatusLine,
               &TAsoduApp::initMenuBar,
               &TAsoduApp::initDeskTop
             ),
    start_( std::chrono::steady_clock::now() ),
    fullDemo_( fullDemo )
{
    TRect d = deskTop->getExtent();
    short W = d.b.x - d.a.x;
    short H = d.b.y - d.a.y;
    if( W <= 0 ) W = 80;
    if( H <= 0 ) H = 25;

    short valuesW = 52;
    if( W < 100 )
        valuesW = std::max<short>( 36, W / 2 );
    valuesRight_ = 2 + valuesW;

    TWindow *win = new TWindow( TRect( 2, 1, valuesRight_, std::min<short>( H - 2, 15 ) ),
                                "Current values (emulated)", wnNoNumber );
    win->insert( new TStaticText( TRect( 2, 1, valuesW - 2, 2 ),
        "TAG    NAME                     VALUE   STATE" ) );

    const size_t count = emulator_.channels().size();
    for( size_t i = 0; i < count; ++i )
        {
        TParamText *row = new TParamText(
            TRect( 2, 2 + (short)i, valuesW - 2, 3 + (short)i ) );
        win->insert( row );
        rows_.push_back( row );
        trends_.emplace_back( 600 );
        }
    slots_.resize( count );
    mimicSlots_.resize( slides_.size() );

    deskTop->insert( win );

    // Two trend windows and the first mimic diagram are open by default;
    // the rest via the Trends / Mimic menus (or --full for everything).
    openTrend( 0 );
    openTrend( 1 );
    openMimic( 0 );

    if( fullDemo_ )
        {
        openTrend( 2 );
        openTrend( 3 );
        openTrend( 5 ); // discrete pump: square wave
        openMimic( 1 );
        openMimic( 2 );
        }

    refreshValues();
}

void TAsoduApp::aboutBox()
{
    TDialog *d = new TDialog( TRect( 12, 4, 68, 19 ), "About" );

    d->insert( new TStaticText( TRect( 3, 2, 53, 3 ), "ASODU — dispatch control system, 1995" ) );
    d->insert( new TStaticText( TRect( 3, 3, 53, 4 ), "Original: Borland C++ / Turbo Vision / Btrieve" ) );
    d->insert( new TStaticText( TRect( 3, 4, 53, 5 ), "Port: C++20 + tvision, macOS Apple Silicon" ) );
    d->insert( new TStaticText( TRect( 3, 6, 53, 7 ), "Data: telemetry emulator (no hardware ADC)" ) );
    d->insert( new TStaticText( TRect( 3, 7, 53, 8 ), "Trends: braille plots in separate windows" ) );
    d->insert( new TStaticText( TRect( 3, 8, 53, 9 ), "Mimic: animated AutoCAD SLD slides (MEL_01..05)" ) );
    d->insert( new TStaticText( TRect( 3, 9, 53, 10 ), "Database: SQLite (planned), was Btrieve" ) );

    d->insert( new TButton( TRect( 21, 12, 33, 14 ), "OK", cmCancel, bfNormal ) );

    deskTop->execView( d );
    destroy( d );
}

void TAsoduApp::handleEvent( TEvent& event )
{
    TApplication::handleEvent( event );
    if( event.what == evCommand )
        {
        ushort cmd = event.message.command;
        if( cmd == cmAsoduAbout )
            {
            aboutBox();
            clearEvent( event );
            }
        else if( cmd >= cmTrendBase && cmd < cmTrendBase + 16 )
            {
            openTrend( cmd - cmTrendBase );
            clearEvent( event );
            }
        else if( cmd >= cmMimicBase && cmd < cmMimicBase + 5 )
            {
            openMimic( cmd - cmMimicBase );
            clearEvent( event );
            }
        }
}

TRect TAsoduApp::trendRect( int idx, short W, short H ) const
{
    // Slot order in the stacked trend column.
    static const int order[5] = {0, 1, 2, 3, 5};
    int pos = -1;
    for( int i = 0; i < 5; ++i )
        if( order[i] == idx )
            pos = i;

    if( fullDemo_ && pos >= 0 )
        {
        const bool wide = W >= 140;
        const short x0 = wide ? valuesRight_ + 2 : valuesRight_ + 1;
        const short x1 = wide ? 121 : W - 2;
        const short slotH = ( H - 2 ) / 5;
        const short y0 = 1 + pos * slotH;
        return TRect( x0, y0, x1, pos == 4 ? H - 2 : y0 + slotH - 1 );
        }
    if( !fullDemo_ && idx == 0 )
        return TRect( valuesRight_ + 1, 1, W - 2, H / 2 );
    if( !fullDemo_ && idx == 1 )
        return TRect( valuesRight_ + 1, H / 2 + 1, W - 2, H - 2 );

    // Fallback: cascade (windows opened from the menu).
    short x = 6 + 2 * idx;
    short y = 2 + idx;
    TRect r( x, y, x + 48, y + 14 );
    if( r.b.x > W - 2 )
        {
        r.a.x = std::max<short>( 1, W - 50 );
        r.b.x = r.a.x + 48;
        }
    if( r.b.y > H - 2 )
        {
        r.a.y = std::max<short>( 1, H - 16 );
        r.b.y = r.a.y + 14;
        }
    return r;
}

TRect TAsoduApp::mimicRect( int idx, short W, short H ) const
{
    const short valuesBottom = std::min<short>( H - 2, 15 );
    if( idx == 0 )
        {
        // Left column, under the values panel.
        short y0 = valuesBottom + 2;
        if( y0 > H - 6 )
            y0 = 2;
        return TRect( 2, y0, valuesRight_, H - 2 );
        }
    if( fullDemo_ && W >= 140 )
        {
        const short x0 = 123;
        if( idx == 1 )
            return TRect( x0, 1, W - 2, H / 2 );
        if( idx == 2 )
            return TRect( x0, H / 2 + 1, W - 2, H - 2 );
        const short y = 4 + 2 * idx;
        return TRect( x0, y, W - 2, std::min<short>( H - 2, y + 20 ) );
        }

    // Fallback: cascade.
    short x = 10 + 3 * idx;
    short y = 4 + 2 * idx;
    TRect r( x, y, x + 60, y + 22 );
    if( r.b.x > W - 2 )
        {
        r.a.x = std::max<short>( 1, W - 62 );
        r.b.x = r.a.x + 60;
        }
    if( r.b.y > H - 2 )
        {
        r.a.y = std::max<short>( 1, H - 24 );
        r.b.y = r.a.y + 22;
        }
    return r;
}

void TAsoduApp::openTrend( int idx )
{
    if( idx < 0 || idx >= (int)slots_.size() )
        return;

    TrendSlot& slot = slots_[idx];
    if( slot.win )
        {
        slot.win->show();
        slot.win->select();
        return;
        }

    TRect d = deskTop->getExtent();
    short W = d.b.x - d.a.x;
    short H = d.b.y - d.a.y;
    TRect r = trendRect( idx, W, H );
    if( r.b.x <= r.a.x + 10 || r.b.y <= r.a.y + 4 )
        return; // desktop too small for a graph

    const asodu::Channel& c = emulator_.channels()[idx];
    std::string title = c.code + " " + c.name;

    asodu::TTrendWindow *win = new asodu::TTrendWindow( r, title.c_str() );
    TRect client = win->getExtent();
    client.a.x += 1; client.a.y += 1;
    client.b.x -= 1; client.b.y -= 1;

    asodu::TGraphView *view = new asodu::TGraphView( client, &trends_[idx], &c );
    view->growMode = gfGrowHiX | gfGrowHiY;
    win->insert( view );
    deskTop->insert( win );
    win->select();

    slot.win = win;
    slot.view = view;
}

void TAsoduApp::openMimic( int idx )
{
    if( idx < 0 || idx >= (int)mimicSlots_.size() )
        return;

    MimicSlot& slot = mimicSlots_[idx];
    if( slot.win )
        {
        slot.win->show();
        slot.win->select();
        return;
        }

    char file[64];
    std::snprintf( file, sizeof file, "mel_%02d.sld", idx + 1 );
    asodu::Slide& slide = slides_[idx];
    if( slide.width() == 0 )
        {
        const std::string path = std::string( ASODU_DATA_DIR ) + "/" + file;
        if( !slide.load( path ) )
            return;
        slide.setName( file );
        }

    TRect d = deskTop->getExtent();
    short W = d.b.x - d.a.x;
    short H = d.b.y - d.a.y;
    TRect r = mimicRect( idx, W, H );
    if( r.b.x <= r.a.x + 10 || r.b.y <= r.a.y + 4 )
        return;

    const std::string title = std::string( "Mimic " ) + file;
    asodu::TTrendWindow *win = new asodu::TTrendWindow( r, title.c_str() );
    TRect client = win->getExtent();
    client.a.x += 1; client.a.y += 1;
    client.b.x -= 1; client.b.y -= 1;

    // Demo layout in slide units. Real element positions come from the
    // VS01G11 mimic data sheets (docs/data-model.md, legacy/data/g11.btr).
    const int SW = slide.width(), SH = slide.height();
    std::vector<asodu::LampDef> lamps = {
        {5, (int)( SW * 0.10 ), (int)( SH * 0.85 ), 14}, // M-101 pump
        {6, (int)( SW * 0.22 ), (int)( SH * 0.85 ), 14}, // M-102 pump
        {7, (int)( SW * 0.34 ), (int)( SH * 0.85 ), 14}, // AL-01 emergency stop
    };
    std::vector<asodu::BarDef> bars;
    for( int i = 0; i < 5; ++i )
        bars.push_back( {i, (int)( SW * ( 0.55 + 0.08 * i ) ),
                         (int)( SH * 0.12 ), 20, (int)( SH * 0.55 )} );

    asodu::TMimicView *view = new asodu::TMimicView(
        client, &slide, &emulator_.channels(), lamps, bars );
    view->growMode = gfGrowHiX | gfGrowHiY;
    win->insert( view );
    deskTop->insert( win );
    win->select();

    slot.win = win;
    slot.view = view;
}

double TAsoduApp::elapsed() const
{
    return std::chrono::duration<double>(
        std::chrono::steady_clock::now() - start_ ).count();
}

void TAsoduApp::idle()
{
    TApplication::idle();

    double t = elapsed();
    if( t - lastUpdate_ < 0.5 )
        return;
    lastUpdate_ = t;
    refreshValues();
}

void TAsoduApp::refreshValues()
{
    const double t = elapsed();
    emulator_.update( t );

    const auto& channels = emulator_.channels();
    for( size_t i = 0; i < rows_.size() && i < channels.size(); ++i )
        {
        const asodu::Channel& c = channels[i];
        trends_[i].add( c.value );

        char buf[128];
        if( c.discrete )
            std::snprintf( buf, sizeof buf, "%-6s %-24s %-7s %s",
                           c.code.c_str(), c.name.c_str(),
                           c.value > 0.5 ? "ON" : "OFF",
                           c.alarm() ? "ALARM" : "OK" );
        else
            std::snprintf( buf, sizeof buf, "%-6s %-24s %7.2f  %s",
                           c.code.c_str(), c.name.c_str(),
                           c.value, c.alarm() ? "ALARM" : "OK" );

        rows_[i]->setText( "%s", buf );
        rows_[i]->drawView();

        if( slots_[i].view )
            slots_[i].view->reload();
        }

    for( auto& slot : mimicSlots_ )
        if( slot.view )
            {
            slot.view->setTime( t );
            slot.view->reload();
            }
}

TMenuBar *TAsoduApp::initMenuBar( TRect r )
{
    r.b.y = r.a.y + 1;

    return new TMenuBar( r,
      *new TSubMenu( "~S~ystem", kbAltS ) +
        *new TMenuItem( "~A~bout...", cmAsoduAbout, kbAltA ) +
         newLine() +
        *new TMenuItem( "E~x~it", cmQuit, cmQuit, hcNoContext, "Alt-X" ) +
      *new TSubMenu( "~T~rends", kbAltT ) +
        *new TMenuItem( "T-101 Reactor temperature", cmTrendBase + 0, kbNoKey ) +
        *new TMenuItem( "P-101 Reactor pressure", cmTrendBase + 1, kbNoKey ) +
        *new TMenuItem( "F-101 Feed flow", cmTrendBase + 2, kbNoKey ) +
        *new TMenuItem( "L-101 Tank level", cmTrendBase + 3, kbNoKey ) +
        *new TMenuItem( "V-101 Pump vibration", cmTrendBase + 4, kbNoKey ) +
        *new TMenuItem( "M-101 Pump M-101 running", cmTrendBase + 5, kbNoKey ) +
        *new TMenuItem( "M-102 Pump M-102 running", cmTrendBase + 6, kbNoKey ) +
        *new TMenuItem( "AL-01 Emergency stop loop", cmTrendBase + 7, kbNoKey ) +
      *new TSubMenu( "~M~imic", kbAltM ) +
        *new TMenuItem( "MEL_01", cmMimicBase + 0, kbNoKey ) +
        *new TMenuItem( "MEL_02", cmMimicBase + 1, kbNoKey ) +
        *new TMenuItem( "MEL_03", cmMimicBase + 2, kbNoKey ) +
        *new TMenuItem( "MEL_04", cmMimicBase + 3, kbNoKey ) +
        *new TMenuItem( "MEL_05", cmMimicBase + 4, kbNoKey )
        );
}

TStatusLine *TAsoduApp::initStatusLine( TRect r )
{
    r.a.y = r.b.y - 1;
    return new TStatusLine( r,
        *new TStatusDef( 0, 0xFFFF ) +
            *new TStatusItem( "~Alt-X~ Exit", kbAltX, cmQuit ) +
            *new TStatusItem( 0, kbF10, cmMenu )
            );
}

int main( int argc, char** argv )
{
    const bool full = argc > 1 && std::string( argv[1] ) == "--full";
    TAsoduApp app( full );
    app.run();
    return 0;
}
