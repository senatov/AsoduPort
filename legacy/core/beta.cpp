 #pragma option -Vo-
 #if defined( __BCOPT__ )
    #pragma option -po-
 #endif

#define Uses_TDialog
#define Uses_TColoredText

#include "beta.h"
#include <graphics.h>
#include <math.h>
#include <process.h>
#include <strstream.h>
#include <system.h>
#include <string.h>
#include <stdlib.h>
#include <io.h>
#include <direct.h>
#include <dir.h>
#include <alloc.h>
#include <fcntl.h>
#include <menus.h>
#include <dos.h>
#include <conio.h>
#include <new.h>
#include <iostream.h>
#include <stdio.h>
#include <time.h>
#include <float.h>
#include <ctype.h>
#include "bios.h"

#include "checker.h"
#include "copy_to.h"
#include "tcolortx.h"
#include "btr.def"

#define  kludge  __emit__(0x0A,0x0D,0x0a,0x0d,0x0a,0x0d,0x0a,0x0d,0x0a,0x0d); __emit__( 'T', 'h', 'e', ' ', 'M', 'a', 'r', 'c', 'h',' ', 'H', 'a', 'r', 'e', '!');__emit__(0x0a,0x0d,0x0a,0x0d,0x0a,0x01,0x0a,0x0a,0x0d,0x0a,0x0d,0x0a)


extern unsigned _stklen = 12000U;
static unsigned char *virt_drive_name;//глобальное имя виртуального диска



TStatusLine *TAsodu::initStatusLine(TRect r)
{
  r = TRect( 0, 24, 80, 25 );
  return new TStatusLine( r,
	  *new TStatusDef( 0, 0xFFFF ) +
	  *new TStatusItem( "~F10~-МЕНЮ", kbF10, cmMenu )+
	  *new TStatusItem( "~Esc~ -закрыть панель", 0, 0 )+
	  *new TStatusItem( "~Alt-X~-ВЫХОД", kbAltX, cmQuit ));
}

TMenuBar *TAsodu::initMenuBar( TRect r )
{
  r = TRect( 0,0,0,0);
  return new TMenuBar( r, 0);
}

TDeskTop *TAsodu::initDeskTop( TRect r )
{
  r = TRect( 0, 0, 80, 25 );
  return new TDeskTop( r );
}

TMenuB::TMenuB(const TRect& bounds, TMenu *aMenu, TMenuView*aParentMenu)
		 :TMenuBox(bounds, aMenu, aParentMenu=0)
{};


TMenuBox *TAsodu::mainmnu(void)
{
  TRect r;
  r = TRect(67,2,80,17);
  command+= cmNotAllowed ;
  disableCommands(command);
  MainMnu = new TMenuB( r,new TMenu(
	 *new TSubMenu("~Н~aстройка ", kbAltY )+
	  *new TMenuItem("~П~анели     ", cmNotAllowed,kbAltG , hcNoContext,"")+
	  *new TMenuItem("Место для ~о~тчета", cmChangeDir  ,kbAltJ , hcNoContext,"")+
	  *new TMenuItem("~М~ониторинг ", cmTune ,kbAltV , hcNoContext,"")+
	  *new TMenuItem("~В~вод       ", cmNotAllowed,kbAltD , hcNoContext,"" )+
	  *new TMenuItem("Пе~р~еменные ",cmNotAllowed ,kbAltH , hcNoContext,"")+


	 *new TSubMenu("~П~анели    ", kbAltG )+
	  *new TMenuItem("Мнемосхем~ы~ ", cmInitMnemo, kbAltS, hcNoContext,"")+
	  *new TMenuItem("~Т~екущие    ", cmInitCurrent, kbAltN, hcNoContext,"")+
	  *new TMenuItem("~Г~рафики    ", cmInitGrafics , kbAltU, hcNoContext, "" )+
	  *new TMenuItem("~С~ообщения  " ,cmNotAllowed, kbAltC,hcNoContext,"")+
	  *new TMenuItem("~Р~апорт     ", cmReport, kbAltH, hcNoContext,"")+

	 *new TSubMenu("~Л~ок. Упр. ", kbAltL )+
	  *new TMenuItem("~А~ппарат    ", cmNotAllowed, kbAltF, hcNoContext,"")+
	  *new TMenuItem("~Р~асход     ", cmNotAllowed, kbAltH, hcNoContext,"")+
	  *new TMenuItem("~У~ровень    ", cmNotAllowed, kbAltE, hcNoContext, "" )+
	  *new TSubMenu("Л~о~гическое",  kbAltO )+
	  *new TMenuItem("~П~уск       ",  cmNotAllowed, kbAltG, hcNoContext,"")+
	  *new TMenuItem("~О~становка  ",  cmNotAllowed, kbAltJ, hcNoContext,"")+
	  *new TMenuItem("~В~ыход в DOS",  cmQuit , kbAltD, hcNoContext,"")
	) , 0 );
	if (validView(MainMnu))
	{
	   deskTop->insert(MainMnu);
	}
	return MainMnu;
}


void  TAsodu::check_and_move(void)
{
  signed char wildcard[3][10];
  signed char *v_d_n = virt_drive_name ;
  TDialog* dlg = new TDialog(TRect(22,8,53,12)," COOБЩЕНИЕ:\0");
  goto aaa;
  kludge;
  aaa:
  TColoredText* Msg = new TColoredText(TRect(1,1,30,3),
				 "\003Перенeсены на виртуальный"
				 "\n"
				 "\003диск рабочие копии баз данных\0",0x36);
  Msg->options = 0x0277;
  Msg->eventMask = 0x0200;
  dlg->insert(Msg);
  if(validView(dlg))
  {
	insert(dlg);
  }
  if (virt_drive_name == NULL) return ;
  strcpy(wildcard[0],"*.btr");
  strcat(v_d_n , "\\");
  copy(v_d_n , wildcard,1);
  destroy( dlg );
}


void TAsodu :: reservate()
{
  //c*.*,g1.btr,g6.btr,d07.btr
  signed char wildcard[6][10];
  TColoredText *M;
  TColoredText *title;
  signed char v_d_n[MAXPATH];
  signed char virt_dr[1];
  signed char hard_dr[1];
  TDialog* wait_please;
  if (!graphActive )
  {
    wait_please = new TDialog(TRect(1,2,80,8),0);
    if (!wait_please) return ;

    title = new TColoredText(TRect(7,0,67,1), "\003ВНИМАНИЕ", 0x9C);
    title->options = 0x0000;
    title->eventMask = 0x0000;
    wait_please->insert(title);

    M = new TColoredText(TRect(1,1,78,5), "\003ЖДИТЕ, - СЕЙЧАС ИДЕТ РЕЗЕРВНОЕ\n"
			"\003  КОПИРОВАНИЕ ДАННЫХ С ВИРТУАЛЬНОГО\n"
			"\003  ДИСКА ОБРАТНО НА ЖЕСТКИЙ", 0x38);
    M->eventMask = 0x0000;
    wait_please->insert(M);
    if (validView(wait_please)) insert(wait_please);
  }
  getcwd(v_d_n,MAXPATH);//
  strncpy(virt_dr,virt_drive_name,1);
  strncpy(hard_dr,v_d_n,1);
  virt_dr[0] = _toupper(virt_dr[0]);
  int drive =(int)( (signed char)virt_dr[0] - 64 );
  if (_chdrive(drive)== -1) exit(1);
  strcat(v_d_n , "\\");
  strcpy(wildcard[0],"c*.btr");
  strcpy(wildcard[1],"g1.btr");
  strcpy(wildcard[2],"g6.btr");
  strcpy(wildcard[3],"d07.btr");
  copy(v_d_n , wildcard,4);
  drive =(int)( (signed char)hard_dr[0] - 64 );
  if (_chdrive(drive)== -1) exit(1);
  if (!graphActive) destroy(wait_please);
}


void TAsodu ::handleEvent(TEvent& event)
{
  if (graphActive)//если есть некая графическая панель...
  {
    event.getKeyEvent();
    if  (event.what == evKeyDown)// и если есть некое шевеление на клавире то....
    {
      graphicsStop();//...вот аменно
    }
  }
  TApplication::handleEvent(event);
  switch (event.what)
  {
    case evCommand:
      switch (event.message.command)
       {

	    case cmChangeDir:
		 change_dir();
		 // обработка результата
		 break;

	    case cmReport:
		 rep_dlg() ;
		 // обработка результата
		 break;
	    case cmInitCurrent:
		 currentMnu();
		 if (vz == -1)
		 {
		   break;
		 }
		 flCurrents = True;
		 Current();
		 break;
	    case cmInitMnemo://вызов меню мнемосхем
		 if (flGraf)  break;
		 mnemoMnu();
		 if (vz == -1) break;
		 Show_Slides();
		 break;
	    case cmInitGrafics://вызов меню графиков
		 if (flSlide)  break;
		 graficsMnu();
		 if (vz == -1) break;
		 Show_Graphics();
		 break;
	    case cmTune://меню настройки смен &/&& очередей
		tune();
		break;
	    default:
	       break;
       }//switch...
	  break;
	case evBroadcast:
		 switch(event.message.command)
		 {
		   case cmInitAddrMenu:
			tune_ACP();
			break;
		   default :
			break ;
		  }
	default :
	     break;
  }//switch....
  clearEvent(event);
};


int main( int argc, unsigned char *argv[] )
{
  _control87 (MCW_EM, MCW_EM);// mask float on, print exceptions
  printf("ASODU SYSTEM. V 1.9 CSNT Moscow 1992 - 1995 (c) Original hardware required too!");
  goto mmm;
  kludge;
  mmm:
  virt_drive_name = argv[1];
  TAsodu *Asodu = new TAsodu(argc , argv );
  Asodu -> run();
  delete Asodu ;
  return 0;
}
