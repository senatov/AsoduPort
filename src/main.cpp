/*
 * ASODU — native port to modern C++ (C++20 + tvision)
 * Original: Borland C++ / Turbo Vision / BGI / Btrieve, MS-DOS, 1995
 * Original sources: ../legacy (transcoded to UTF-8)
 *
 * Data source: software telemetry emulator (src/emulator.cpp).
 * Trends: braille text-mode plots in separate windows (src/graph.cpp).
 * No hardware ADC, no serial ports and no "virtual disk" are required.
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
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "emulator.h"
#include "graph.h"

const int cmAsoduAbout = 100;
const int cmTrendBase = 110; // + channel index

struct TrendSlot {
    asodu::TTrendWindow* win = nullptr;
    asodu::TGraphView* view = nullptr;
};

class TAsoduApp : public TApplication
{
public:
    TAsoduApp();
    virtual void handleEvent( TEvent& event );
    virtual void idle();
    static TMenuBar *initMenuBar( TRect );
    static TStatusLine *initStatusLine( TRect );

private:
    void aboutBox();
    void refreshValues();
    void openTrend( int idx );
    double elapsed() const;

    asodu::TelemetryEmulator emulator_;
    std::vector<TParamText*> rows_;
    std::vector<asodu::TrendBuffer> trends_;
    std::vector<TrendSlot> slots_;
    std::chrono::steady_clock::time_point start_;
    double lastUpdate_ = -1.0;
    short valuesRight_ = 54;
};

TAsoduApp::TAsoduApp() :
    TProgInit( &TAsoduApp::initStatusLine,
               &TAsoduApp::initMenuBar,
               &TAsoduApp::initDeskTop
             ),
    start_( std::chrono::steady_clock::now() )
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

    deskTop->insert( win );

    // Two trend windows are open by default; the rest via the Trends menu.
    openTrend( 0 );
    openTrend( 1 );

    refreshValues();
}

void TAsoduApp::aboutBox()
{
    TDialog *d = new TDialog( TRect( 12, 4, 68, 18 ), "About" );

    d->insert( new TStaticText( TRect( 3, 2, 53, 3 ), "ASODU — dispatch control system, 1995" ) );
    d->insert( new TStaticText( TRect( 3, 3, 53, 4 ), "Original: Borland C++ / Turbo Vision / Btrieve" ) );
    d->insert( new TStaticText( TRect( 3, 4, 53, 5 ), "Port: C++20 + tvision, macOS Apple Silicon" ) );
    d->insert( new TStaticText( TRect( 3, 6, 53, 7 ), "Data: telemetry emulator (no hardware ADC)" ) );
    d->insert( new TStaticText( TRect( 3, 7, 53, 8 ), "Trends: braille plots in separate windows" ) );
    d->insert( new TStaticText( TRect( 3, 8, 53, 9 ), "Database: SQLite (planned), was Btrieve" ) );

    d->insert( new TButton( TRect( 21, 11, 33, 13 ), "OK", cmCancel, bfNormal ) );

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
        }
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

    TRect r;
    if( idx == 0 )
        r = TRect( valuesRight_ + 1, 1, W - 2, H / 2 );
    else if( idx == 1 )
        r = TRect( valuesRight_ + 1, H / 2 + 1, W - 2, H - 2 );
    else
        {
        short x = 6 + 2 * idx;
        short y = 2 + idx;
        r = TRect( x, y, x + 48, y + 14 );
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
        }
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
    emulator_.update( elapsed() );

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
        *new TMenuItem( "AL-01 Emergency stop loop", cmTrendBase + 7, kbNoKey )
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

int main()
{
    TAsoduApp app;
    app.run();
    return 0;
}
