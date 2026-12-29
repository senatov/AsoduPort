/*
 * ASODU — native port to modern C++ (C++20 + tvision)
 * Original: Borland C++ / Turbo Vision / BGI / Btrieve, MS-DOS, 1995
 * Original sources: ../legacy (transcoded to UTF-8)
 *
 * Data source: software telemetry emulator (src/emulator.cpp).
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

#include <chrono>
#include <cstdio>
#include <vector>

#include "emulator.h"

const int cmAsoduAbout = 100;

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
    double elapsed() const;

    asodu::TelemetryEmulator emulator_;
    std::vector<TParamText*> rows_;
    std::chrono::steady_clock::time_point start_;
    double lastUpdate_ = -1.0;
};

TAsoduApp::TAsoduApp() :
    TProgInit( &TAsoduApp::initStatusLine,
               &TAsoduApp::initMenuBar,
               &TAsoduApp::initDeskTop
             ),
    start_( std::chrono::steady_clock::now() )
{
    TWindow *win = new TWindow( TRect( 6, 2, 74, 15 ),
                                "Current values (emulated)", wnNoNumber );
    win->insert( new TStaticText( TRect( 2, 1, 64, 2 ),
        "TAG    NAME                     VALUE   STATE" ) );

    const size_t count = emulator_.channels().size();
    for( size_t i = 0; i < count; ++i )
        {
        TParamText *row = new TParamText(
            TRect( 2, 2 + (short)i, 64, 3 + (short)i ) );
        win->insert( row );
        rows_.push_back( row );
        }

    deskTop->insert( win );
    refreshValues();
}

void TAsoduApp::aboutBox()
{
    TDialog *d = new TDialog( TRect( 12, 4, 68, 18 ), "About" );

    d->insert( new TStaticText( TRect( 3, 2, 53, 3 ), "ASODU — dispatch control system, 1995" ) );
    d->insert( new TStaticText( TRect( 3, 3, 53, 4 ), "Original: Borland C++ / Turbo Vision / Btrieve" ) );
    d->insert( new TStaticText( TRect( 3, 4, 53, 5 ), "Port: C++20 + tvision, macOS Apple Silicon" ) );
    d->insert( new TStaticText( TRect( 3, 6, 53, 7 ), "Data: telemetry emulator (no hardware ADC)" ) );
    d->insert( new TStaticText( TRect( 3, 7, 53, 8 ), "Database: SQLite (planned), was Btrieve" ) );

    d->insert( new TButton( TRect( 21, 10, 33, 12 ), "OK", cmCancel, bfNormal ) );

    deskTop->execView( d );
    destroy( d );
}

void TAsoduApp::handleEvent( TEvent& event )
{
    TApplication::handleEvent( event );
    if( event.what == evCommand )
        {
        switch( event.message.command )
            {
            case cmAsoduAbout:
                aboutBox();
                clearEvent( event );
                break;
            default:
                break;
            }
        }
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
        }
}

TMenuBar *TAsoduApp::initMenuBar( TRect r )
{
    r.b.y = r.a.y + 1;

    return new TMenuBar( r,
      *new TSubMenu( "~S~ystem", kbAltS ) +
        *new TMenuItem( "~A~bout...", cmAsoduAbout, kbAltA ) +
         newLine() +
        *new TMenuItem( "E~x~it", cmQuit, cmQuit, hcNoContext, "Alt-X" )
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
