#define Uses_TApplication
#define Uses_TKeys
#define Uses_TRect
#define Uses_TMenuBar
#define Uses_TSubMenu
#define Uses_TMenuItem
#define Uses_TStatusLine
#define Uses_TStatusItem
#define Uses_TStatusDef
#define Uses_TDeskTop
#define Uses_TMenuBox
#define Uses_TMenu
#define Uses_TWindow
#define Uses_TRect
#define Uses_TTerminal
#define Uses_MsgBox
#define Uses_otstream

#include <tv.h>
#include<strstream.h>
#include <system.h>
#include <string.h>
#include <stdlib.h>
void checkParamList( int argc )
{
  unsigned char *buf={"\03Попытка запуска программы без параметров  Пример: ASODU D:  (имя виртуального диска, его размер должен быть > 290 килобайт" };
  if( argc != 2 )
  {
    ostrstream os(buf,sizeof(buf),mfError);
    os <<buf<< ends;
    messageBox((const signed char*) buf, mfOKButton | mfWarning );
    exit(0);
  }
}
