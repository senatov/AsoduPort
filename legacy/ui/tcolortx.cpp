

#define Uses_TColoredText
#define Uses_TStaticText
#define Uses_TApplication
#define Uses_TDrawBuffer
#define Uses_opstream
#define Uses_ipstream
#include <tv.h>
#include "tcolortx.h"

#if !defined( __CTYPE_H )
#include <ctype.h>
#endif  // __CTYPE_H

#if !defined( __STRING_H )
#include <String.h>
#endif  // __STRING_H

TColoredText::TColoredText( const TRect& bounds, const char *aText,
				ushort attribute ) :
    TStaticText( bounds, aText ),
    attr(attribute)
{
}

ushort TColoredText::getTheColor()
{
    if (TProgram::application->appPalette == apColor)
      return attr;
    else return getColor(1);
}


void TColoredText::setText(const char* T)
{
  unsigned char* buff = newStr(T);
  strcpy((char*)TStaticText::text,(const char*)buff);
  delete buff;
}


void TColoredText::draw()
{
    uchar color;
    Boolean center;
    int i, j, l, p, y;
    TDrawBuffer b;
    char s[256];
    color = getTheColor();
    getText(s);
    l = strlen(s);
    p = 0;
    y = 0;
    center = False;
    while (y < size.y)
	{
	b.moveChar(0, ' ', color, size.x);
	if (p < l)
	{
	  if (s[p] == 3)
	  {
	    center = True;
	    ++p;
	  }
	  i = p;
	  do
	  {
	    j = p;
	    while ((p < l) && (s[p] == ' '))   ++p;
	    while ((p < l) && (s[p] != ' ') && (s[p] != '\n'))  ++p;
	  } while ((p < l) && (p < i + size.x) && (s[p] != '\n'));
	  if (p > i + size.x)
	  if (j > i)
	  p = j;
	  else
	  p = i + size.x;
	  if (center == True)
	  j = (size.x - p + i) / 2 ;
	  else
	  j = 0;
	  b.moveBuf(j, &s[i], color, (p - i));
	  while ((p < l) && (s[p] == ' '))  p++;
	  if ((p < l) && (s[p] == '\n'))
	  {
	    center = False;
	    p++;
	    if ((p < l) && (s[p] == 10))
	    p++;
	  }
	}//if..
	writeLine(0, y++, size.x, 1, b);
     }
}


void TColoredText::write( opstream& os )
{
    TStaticText::write( os );
    os << attr;
}

void *TColoredText::read( ipstream& is )
{
    TStaticText::read( is );
    is >> attr;
    return this;
}

TStreamable *TColoredText::build()
{
    return new TColoredText( streamableInit );
}

TColoredText::TColoredText( StreamableInit ) : TStaticText( streamableInit )
{
}

const char * const near TColoredText::name = "TColoredText";


