/*
 * ASODU — native port to modern C++ (C++20 + tvision)
 * Original: Borland C++ / Turbo Vision / BGI / Btrieve, MS-DOS, 1995
 * Original sources: ../legacy (transcoded to UTF-8)
 *
 * Data source: software telemetry emulator (src/emulator.cpp), persisted in
 * SQLite (src/runtime_repository.cpp); no Btrieve runtime is used.
 * Trends: braille text-mode plots in separate windows (src/graph.cpp).
 * Mimic diagrams: animated vector JSON background + lamps/bars (src/mimic.cpp).
 * No hardware ADC, no serial ports and no "virtual disk" are required.
 *
 * Usage: asodu [--full]
 *   --full  open the full demo layout (extra trends and mimic diagrams)
 *
 * Window geometry and visibility are remembered in ~/.asodu_layout and
 * restored on the next start. Overlapping is allowed: covered windows keep
 * animating and can be raised again from the Trends / Mimic / System menus.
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
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "database.h"
#include "demo_runtime.h"
#include "channel.h"
#include "graph.h"
#include "legacy_repository.h"
#include "layout.h"
#include "mimic.h"
#include "mimic_coordinates.h"
#include "mimic_model.h"
#include "processing_view.h"
#include "runtime_repository.h"

#ifndef ASODU_DATA_DIR
#define ASODU_DATA_DIR "data/slides"
#endif

const int cmAsoduAbout = 100;
const int cmValues = 105;
const int cmProcessing = 106;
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
    TAsoduApp( bool fullDemo, asodu::Database& database,
               asodu::DemoRuntime& demo );
    void saveLayout() const;
    virtual void handleEvent( TEvent& event );
    virtual void idle();
    static TMenuBar *initMenuBar( TRect );
    static TStatusLine *initStatusLine( TRect );

private:
    void loadLayout();
    std::string layoutPath() const;
    void aboutBox();
    void refreshValues();
    void openTrend( int idx );
    void openMimic( int idx );
    void openProcessing();
    void databaseFailed( const char* operation, const std::string& error );
    TRect trendRect( int idx, short W, short H ) const;
    TRect mimicRect( int idx, short W, short H ) const;
    TRect processingRect( short W, short H ) const;
    double elapsed() const;

    asodu::DemoRuntime& demo_;
    asodu::RuntimeRepository& runtime_;
    asodu::LegacyRepository legacy_;
    std::vector<TParamText*> rows_;
    std::vector<asodu::TrendBuffer> trends_;
    std::vector<TrendSlot> slots_;
    std::array<asodu::Slide, 5> slides_;
    std::vector<MimicSlot> mimicSlots_;
    std::chrono::steady_clock::time_point start_;
    double lastUpdate_ = -1.0;
    short valuesRight_ = 54;
    bool fullDemo_ = false;
    TWindow* valuesWin_ = nullptr;
    asodu::ProcessingSnapshot processingSnapshot_;
    asodu::TTrendWindow* processingWin_ = nullptr;
    asodu::TProcessingView* processingView_ = nullptr;
    bool databaseErrorReported_ = false;
};

void TAsoduApp::databaseFailed( const char* operation, const std::string& error )
{
    if( databaseErrorReported_ )
        return;
    databaseErrorReported_ = true;
    std::fprintf( stderr, "SQLite %s: %s\n", operation, error.c_str() );
}

TAsoduApp::TAsoduApp( bool fullDemo, asodu::Database& database,
                      asodu::DemoRuntime& demo ) :
    TProgInit( &TAsoduApp::initStatusLine,
               &TAsoduApp::initMenuBar,
               &TAsoduApp::initDeskTop
             ),
    demo_( demo ),
    runtime_( demo_.runtimeRepository() ),
    legacy_( database ),
    start_( std::chrono::steady_clock::now() ),
    fullDemo_( fullDemo )
{
    TRect d = deskTop->getExtent();
    short W = d.b.x - d.a.x;
    short H = d.b.y - d.a.y;
    if( W <= 0 ) W = 80;
    if( H <= 0 ) H = 25;
    processingSnapshot_ = demo_.snapshot();

    short valuesW = 52;
    if( W < 100 )
        valuesW = std::max<short>( 36, W / 2 );
    valuesRight_ = 2 + valuesW;

    asodu::TTrendWindow *win = new asodu::TTrendWindow(
        TRect( 2, 1, valuesRight_, std::min<short>( H - 2, 15 ) ),
        "Current values (emulated)" );
    valuesWin_ = win;
    win->insert( new TStaticText( TRect( 2, 1, valuesW - 2, 2 ),
        "TAG    NAME                     VALUE   STATE" ) );

    const size_t count = demo_.channels().size();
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

    std::string dbError;
    for( size_t i = 0; i < count; ++i )
        {
        std::vector<double> history;
        dbError.clear();
        if( runtime_.loadArchive( demo_.channels()[i].code, 600, history, dbError ) )
            for( double value : history )
                trends_[i].add( value );
        else if( !dbError.empty() )
            databaseFailed( "archive read", dbError );
        }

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
        openTrend( 6 ); // discrete pump: square wave
        openMimic( 1 );
        openMimic( 2 );
        openProcessing();
        }

    loadLayout(); // restore saved geometry and visibility
    refreshValues();
}

std::string TAsoduApp::layoutPath() const
{
    const char *home = std::getenv( "HOME" );
    return std::string( home ? home : "." ) + "/.asodu_layout";
}

void TAsoduApp::loadLayout()
{
    const auto entries = asodu::LayoutStore( layoutPath() ).load();
    for( const auto& entry : entries )
        {
        if( entry.x1 <= entry.x0 || entry.y1 <= entry.y0 )
            continue;
        TWindow *win = nullptr;
        if( entry.kind == "values" )
            win = valuesWin_;
        else if( entry.kind == "processing" )
            {
            openProcessing();
            win = processingWin_;
            }
        else if( entry.kind == "trend" && entry.index >= 0 &&
                 entry.index < (int)slots_.size() )
            {
            openTrend( entry.index );
            win = slots_[entry.index].win;
            }
        else if( entry.kind == "mimic" && entry.index >= 0 &&
                 entry.index < (int)mimicSlots_.size() )
            {
            openMimic( entry.index );
            win = mimicSlots_[entry.index].win;
            }
        if( !win )
            continue;
        TRect bounds( entry.x0, entry.y0, entry.x1, entry.y1 );
        win->locate( bounds );
        if( !entry.visible )
            win->hide();
        }
}

void TAsoduApp::saveLayout() const
{
    std::vector<asodu::WindowLayoutEntry> entries;
    auto append = [&]( const char *kind, int idx, const TWindow *win ) {
        if( !win )
            return;
        const TRect r = win->getBounds();
        entries.push_back( {kind, idx, r.a.x, r.a.y, r.b.x, r.b.y,
                            win->getState( sfVisible )} );
    };
    append( "values", 0, valuesWin_ );
    append( "processing", 0, processingWin_ );
    for( size_t i = 0; i < slots_.size(); ++i )
        append( "trend", (int)i, slots_[i].win );
    for( size_t i = 0; i < mimicSlots_.size(); ++i )
        append( "mimic", (int)i, mimicSlots_[i].win );
    if( !asodu::LayoutStore( layoutPath() ).save( entries ) )
        std::fprintf( stderr, "Cannot save window layout\n" );
}

void TAsoduApp::aboutBox()
{
    TDialog *d = new TDialog( TRect( 12, 4, 68, 19 ), "About" );

    d->insert( new TStaticText( TRect( 3, 2, 53, 3 ), "ASODU — dispatch control system, 1995" ) );
    d->insert( new TStaticText( TRect( 3, 3, 53, 4 ), "Original: Borland C++ / Turbo Vision / Btrieve" ) );
    d->insert( new TStaticText( TRect( 3, 4, 53, 5 ), "Port: C++20 + tvision, macOS Apple Silicon" ) );
    d->insert( new TStaticText( TRect( 3, 6, 53, 7 ), "Data: telemetry emulator (no hardware ADC)" ) );
    d->insert( new TStaticText( TRect( 3, 7, 53, 8 ), "Trends: braille plots in separate windows" ) );
    d->insert( new TStaticText( TRect( 3, 8, 53, 9 ), "Mimic: animated vector slides (MEL_01..05)" ) );
    d->insert( new TStaticText( TRect( 3, 9, 53, 10 ), "Database: SQLite v3 (migrated), no Btrieve runtime" ) );
    d->insert( new TStaticText( TRect( 3, 10, 53, 11 ), "Processing: G8 scaling, setpoints, G10 reports" ) );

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
        if( cmd == cmValues )
            {
            if( valuesWin_ )
                {
                valuesWin_->show();
                valuesWin_->select();
                }
            clearEvent( event );
            }
        else if( cmd == cmProcessing )
            {
            openProcessing();
            if( processingWin_ )
                {
                processingWin_->show();
                processingWin_->select();
                }
            clearEvent( event );
            }
        else if( cmd == cmAsoduAbout )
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
    static const int order[5] = {0, 1, 2, 3, 6};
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

TRect TAsoduApp::processingRect( short W, short H ) const
{
    if( W < 32 || H < 14 )
        return TRect( 0, 0, 0, 0 );
    const short width = std::min<short>( 78, W - 4 );
    const short height = std::min<short>( 22, H - 4 );
    short x = std::max<short>( 2, valuesRight_ + 2 );
    short y = 3;
    if( fullDemo_ && W >= 140 )
        {
        x = 123;
        y = std::max<short>( 2, H - height - 2 );
        }
    if( x + width > W - 2 )
        x = std::max<short>( 1, W - width - 2 );
    if( y + height > H - 2 )
        y = std::max<short>( 1, H - height - 2 );
    return TRect( x, y, x + width, y + height );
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

    const asodu::Channel& c = demo_.channels()[idx];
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
    std::snprintf( file, sizeof file, "mel_%02d.json", idx + 1 );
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

    const int SW = slide.width(), SH = slide.height();
    // Discrete demo lamps remain explicit fallback indicators; real G11
    // elements are mapped separately and never silently invented.
    std::vector<asodu::LampDef> lamps = {
        {6, (int)( SW * 0.10 ), (int)( SH * 0.85 ), 14}, // M-101 pump
        {7, (int)( SW * 0.22 ), (int)( SH * 0.85 ), 14}, // M-102 pump
        {8, (int)( SW * 0.34 ), (int)( SH * 0.85 ), 14}, // AL-01 emergency stop
    };
    std::vector<asodu::BarDef> bars;
    bool hasMappedIndicators = false;
    std::string dbError;
    const auto slideCode = legacy_.slideCodeForFile( file, dbError );
    if( !slideCode && !dbError.empty() )
        databaseFailed( "slide catalog read", dbError );
    const int code = slideCode.value_or( 8 + idx ); // G4 codes are 8..12.
    std::vector<asodu::MimicElement> elements;
    if( !legacy_.loadMimicElements( code, elements, dbError ) )
        databaseFailed( "mimic read", dbError );
    else
        {
        asodu::MimicIndicators mapped;
        if( !asodu::mapLegacyMimicElements(
                elements, demo_.channels(), legacy_, SW, SH, mapped, dbError ) )
            databaseFailed( "mimic mapping", dbError );
        else
            {
            hasMappedIndicators = mapped.mappedElements > 0;
            lamps.insert( lamps.end(), mapped.lamps.begin(), mapped.lamps.end() );
            bars = std::move( mapped.bars );
            std::fprintf( stderr, "Mimic %s: mapped=%zu unmapped=%zu invalid=%zu\n",
                          file, mapped.mappedElements, mapped.unmappedElements,
                          mapped.invalidElements );
            }
        }
    if( !hasMappedIndicators )
        {
        // No mapped G11 elements: retain a useful, explicitly demo fallback.
        for( int i = 0; i < 6; ++i )
            bars.push_back( {i, (int)( SW * ( 0.50 + 0.07 * i ) ),
                             (int)( SH * 0.12 ), 20, (int)( SH * 0.55 )} );
        }

    asodu::TMimicView *view = new asodu::TMimicView(
        client, &slide, &demo_.channels(), lamps, bars );
    view->growMode = gfGrowHiX | gfGrowHiY;
    win->insert( view );
    deskTop->insert( win );
    win->select();

    slot.win = win;
    slot.view = view;
}

void TAsoduApp::openProcessing()
{
    if( processingWin_ )
        {
        processingWin_->show();
        processingWin_->select();
        return;
        }
    TRect d = deskTop->getExtent();
    const short W = d.b.x - d.a.x;
    const short H = d.b.y - d.a.y;
    TRect r = processingRect( W, H );
    if( r.b.x <= r.a.x + 10 || r.b.y <= r.a.y + 4 )
        return;
    processingWin_ = new asodu::TTrendWindow( r, "Processing / shift reports" );
    TRect client = processingWin_->getExtent();
    client.a.x += 1; client.a.y += 1;
    client.b.x -= 1; client.b.y -= 1;
    processingView_ = new asodu::TProcessingView( client, &processingSnapshot_ );
    processingView_->growMode = gfGrowHiX | gfGrowHiY;
    processingWin_->insert( processingView_ );
    deskTop->insert( processingWin_ );
    processingWin_->select();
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
    std::string dbError;
    if( !demo_.advance( t, dbError ) )
        {
        databaseFailed( "processing update", dbError );
        return;
        }
    dbError.clear();
    if( !demo_.persist( t, dbError ) )
        databaseFailed( "sample write", dbError );

    const auto& channels = demo_.channels();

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
    processingSnapshot_ = demo_.snapshot();
    if( processingView_ )
        processingView_->reload();
}

TMenuBar *TAsoduApp::initMenuBar( TRect r )
{
    r.b.y = r.a.y + 1;

    return new TMenuBar( r,
      *new TSubMenu( "~S~ystem", kbAltS ) +
        *new TMenuItem( "~C~urrent values", cmValues, kbNoKey ) +
        *new TMenuItem( "~P~rocessing / reports", cmProcessing, kbNoKey ) +
         newLine() +
        *new TMenuItem( "~A~bout...", cmAsoduAbout, kbAltA ) +
         newLine() +
        *new TMenuItem( "E~x~it", cmQuit, kbAltX, hcNoContext, "Alt-X" ) +
      *new TSubMenu( "~T~rends", kbAltT ) +
        *new TMenuItem( "T-101 Reactor temperature", cmTrendBase + 0, kbNoKey ) +
        *new TMenuItem( "P-101 Reactor pressure", cmTrendBase + 1, kbNoKey ) +
        *new TMenuItem( "F-101 Feed flow", cmTrendBase + 2, kbNoKey ) +
        *new TMenuItem( "L-101 Tank level", cmTrendBase + 3, kbNoKey ) +
        *new TMenuItem( "V-101 Pump vibration", cmTrendBase + 4, kbNoKey ) +
        *new TMenuItem( "X-101 Auxiliary process value", cmTrendBase + 5, kbNoKey ) +
        *new TMenuItem( "M-101 Pump M-101 running", cmTrendBase + 6, kbNoKey ) +
        *new TMenuItem( "M-102 Pump M-102 running", cmTrendBase + 7, kbNoKey ) +
        *new TMenuItem( "AL-01 Emergency stop loop", cmTrendBase + 8, kbNoKey ) +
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
    bool full = false;
    for( int i = 1; i < argc; ++i )
        {
        const std::string argument = argv[i];
        if( argument == "--full" )
            full = true;
        else if( argument == "--help" || argument == "-h" )
            {
            std::fprintf( stderr, "Usage: %s [--full]\n", argv[0] );
            return 0;
            }
        else
            {
            std::fprintf( stderr, "Unknown argument: %s\nUsage: %s [--full]\n",
                          argument.c_str(), argv[0] );
            return 2;
            }
        }

    const char* databaseEnvironment = std::getenv( "ASODU_DB" );
    if( !databaseEnvironment || !*databaseEnvironment )
        {
        std::fprintf( stderr,
            "ASODU_DB must name a writable database copy; the canonical data/asodu.db is read-only input.\n"
            "Example: cp data/asodu.db /tmp/asodu.db && ASODU_DB=/tmp/asodu.db %s --full\n",
            argv[0] );
        return 2;
        }
    const std::string databasePath = databaseEnvironment;
    asodu::Database database( databasePath );
    std::string error;
    if( !database.open( error ) || !database.ensureRuntimeSchema( error ) )
        {
        std::fprintf( stderr, "Cannot open SQLite database %s: %s\n",
                      databasePath.c_str(), error.c_str() );
        return 1;
        }

    asodu::DemoRuntime demo( database );
    if( !demo.initialize( error ) )
        {
        std::fprintf( stderr, "Cannot initialize processing runtime: %s\n",
                      error.c_str() );
        return 1;
        }

    TAsoduApp app( full, database, demo );
    app.run();
    app.saveLayout();
    return 0;
}
