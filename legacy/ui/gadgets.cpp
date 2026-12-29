#define Uses_TEventQueue
#define Uses_TEvent
#define Uses_TProgram
#define Uses_TApplication
#define Uses_TKeys
#define Uses_TRect
#define Uses_TMenuBar
#define Uses_TSubMenu
#define Uses_TMenuItem
#define Uses_TDeskTop
#define Uses_TView
#define Uses_TWindow
#define Uses_TFrame
#define Uses_TScroller
#define Uses_TScrollBar
#define Uses_TDialog
#define Uses_TButton
#define Uses_TSItem
#define Uses_TCheckBoxes
#define Uses_TRadioButtons
#define Uses_TLabel
#define Uses_TInputLine
#define Uses_TCollection
#define Uses_THistory
#define Uses_THistoryWindow
#define Uses_TListBox
#define Uses_TStringCollection
#define Uses_TMemo
#define Uses_TColoredText
#define Uses_TInputLong
#define Uses_TStatusLine
#define Uses_TStatusItem
#define Uses_TStatusDef
#define Uses_TStaticText
#define Uses_TDeskTop
#define Uses_TMenuBox
#define Uses_TMenu
#define Uses_MsgBox
#define Uses_TDrawBuffer

#include <tv.h>

#include <string.h>
#include <conio.h>
#include <system.h>
#include <stdlib.h>
#include <ctype.h>
#include <strstrea.h>
#include <iomanip.h>
#include <alloc.h>
#include <time.h>
#include <graphics.h>
#include "beta.h"
#include "gadgets.h"



THeapView::THeapView(TRect& r) : TView( r )
{
	oldMem = 0;
	newMem = heapSize();
}


void THeapView::draw()
{
	TDrawBuffer buf;
	char c = getColor(2);
	buf.moveChar(0, ' ', c, size.x);
	buf.moveStr(0, heapStr, c);
	writeLine(0, 0, size.x, 1, buf);
}


void THeapView::update()
{
  if( (newMem = heapSize()) != oldMem )
  {
	oldMem = newMem;
	drawView();
  }
}


long THeapView::heapSize()
{
	long total = farcoreleft();
	struct farheapinfo heap;
	ostrstream totalStr( heapStr, sizeof heapStr);

	switch( farheapcheck() )
		{
		case _HEAPEMPTY:
			strcpy(heapStr, "     No heap");
			total = -1;
			break;

		case _HEAPCORRUPT:
			strcpy(heapStr, "Heap corrupt");
			total = -2;
			break;

		case _HEAPOK:
			heap.ptr = NULL;
			while(farheapwalk(&heap) != _HEAPEND)
				if(!heap.in_use)
					total += heap.size;
			totalStr << setw(12) << total << ends;
			break;
		}
	return(total);
}


//
// -------------- Clock Viewer functions
//

TClockView::TClockView( TRect& r ) : TView( r )
{
	strcpy(lastTime, "        ");
	strcpy(curTime, "        ");
}


void TClockView::draw()
{
	TDrawBuffer buf;
	char c = getColor(1);
	buf.moveChar(0, ' ', c, size.x);
	buf.moveStr(0, curTime, c);
	writeLine(0, 0, size.x, 1, buf);
}


void TClockView::update()
{
	time_t t = time(0);
	char *date = ctime(&t);
	date[19] = '\0';
	strcpy(curTime, &date[11]);        /* Extract time. */
	if( strcmp(lastTime, curTime) )
	{
	  drawView();
	  strcpy(lastTime, curTime);
	}
}

