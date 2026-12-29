/*
 * АСОДУ — нативный порт на современный C++ (C++20 + tvision)
 * Оригинал: Borland C++ / Turbo Vision / BGI / Btrieve, MS-DOS, 1995
 * Исходники оригинала: ../Asodu (файлы перекодированы в UTF-8)
 * Каркас повторяет структуру оригинального BETA.CPP
 */

#define Uses_TKeys
#define Uses_TApplication
#define Uses_TEvent
#define Uses_TRect
#define Uses_TDialog
#define Uses_TStaticText
#define Uses_TButton
#define Uses_TMenuBar
#define Uses_TSubMenu
#define Uses_TMenuItem
#define Uses_TStatusLine
#define Uses_TStatusItem
#define Uses_TStatusDef
#define Uses_TDeskTop
#include <tvision/tv.h>

const int cmAsoduAbout = 100;

class TAsoduApp : public TApplication
{
public:
    TAsoduApp();
    virtual void handleEvent( TEvent& event );
    static TMenuBar *initMenuBar( TRect );
    static TStatusLine *initStatusLine( TRect );

private:
    void aboutBox();
};

TAsoduApp::TAsoduApp() :
    TProgInit( &TAsoduApp::initStatusLine,
               &TAsoduApp::initMenuBar,
               &TAsoduApp::initDeskTop
             )
{
}

void TAsoduApp::aboutBox()
{
    TDialog *d = new TDialog( TRect( 12, 4, 68, 18 ), "О программе" );

    d->insert( new TStaticText( TRect( 3, 2, 53, 3 ), "АСОДУ — диспетчерский контроль, 1995" ) );
    d->insert( new TStaticText( TRect( 3, 3, 53, 4 ), "Оригинал: Borland C++ / Turbo Vision / Btrieve" ) );
    d->insert( new TStaticText( TRect( 3, 4, 53, 5 ), "Порт: C++20 + tvision, macOS Apple Silicon" ) );
    d->insert( new TStaticText( TRect( 3, 6, 53, 7 ), "Данные: Btrieve -> SQLite (этап 3)" ) );
    d->insert( new TStaticText( TRect( 3, 7, 53, 8 ), "Мнемосхемы: AutoCAD SLD -> SVG (этап 5)" ) );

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

TMenuBar *TAsoduApp::initMenuBar( TRect r )
{
    r.b.y = r.a.y + 1;

    return new TMenuBar( r,
      *new TSubMenu( "~С~истема", kbAltS ) +
        *new TMenuItem( "~О~ программе...", cmAsoduAbout, kbAltO ) +
         newLine() +
        *new TMenuItem( "E~x~it", cmQuit, cmQuit, hcNoContext, "Alt-X" )
        );
}

TStatusLine *TAsoduApp::initStatusLine( TRect r )
{
    r.a.y = r.b.y - 1;
    return new TStatusLine( r,
        *new TStatusDef( 0, 0xFFFF ) +
            *new TStatusItem( "~Alt-X~ Выход", kbAltX, cmQuit ) +
            *new TStatusItem( 0, kbF10, cmMenu )
            );
}

int main()
{
    TAsoduApp app;
    app.run();
    return 0;
}
