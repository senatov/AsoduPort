#ifndef AS_INIT_H
  #define AS_INIT_H
  #pragma option -Vo-
  #if defined( __BCOPT__ )
   #pragma option -po-
  #endif

#define Uses_TEventQueue
#define Uses_TEvent
#define Uses_TProgram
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

#include <strstream.h>
#include <stdio.h>
#include <conio.h>
#include <stdlib.h>

#include "as_btr.h"
#include "beta.h"
#include "tcolortx.h"
#include "checker.h"
#include "btr.def"

static unsigned char  *virt_drive_name ;
extern "C" int  Rd_Acp_One_Count(int,int);

TAsodu::TAsodu ( int argc, unsigned char *argv[] ) :
   TProgInit( &TAsodu ::initStatusLine,&TAsodu ::initMenuBar, &TAsodu ::initDeskTop)
{
  getpath ();
  flWait_for_Address = False;//until it's clear whether the ADC address is correct or not, we allow background tasks
  Gr[0]= Gr[1]= Gr[2]= Gr[3]= NULL;
  graphActive = False ;
  Functions_Number = 7;
  memset(Slide_Cat,0,49);
  flCurrents = flSlide = flGraf = False;
  All_Addr = 5 ;
  Tries=8;
  Shift=3,
  First_Channel=1;
  First_Comm=1;
  Filter =1;
  Acp_Base_Address = 0x340;
  virt_drive_name = argv[1];
  TRect r = getExtent();                      // Create the clock view.
	r.a.x = r.b.x - 9;      r.b.y = r.a.y + 1;
	clock = new TClockView( r );
	insert(clock);

	r = getExtent();                            // Create the heap view.
	  r.a.x = r.b.x - 13;     r.a.y = r.b.y - 1;
	  heap = new THeapView( r );
	insert(heap);
  c2=new Tc2(virt_drive_name);
  c3=new Tc3(virt_drive_name);
  c4=new Tc4(virt_drive_name);
  c5=new Tc5(virt_drive_name);
  c6=new Tc6(virt_drive_name);
  d03 = new Td03(virt_drive_name);
  d04 = new Td04(virt_drive_name);
  d05 = new Td05(virt_drive_name);
  d06 = new Td06(virt_drive_name);
  d07 = new Td07(virt_drive_name);
  g1 = new Tg1(virt_drive_name);
  g4 = new Tg4(virt_drive_name);
  g6 = new Tg6(virt_drive_name);
  g7 = new Tg7(virt_drive_name);
  g8 = new Tg8(virt_drive_name);
  g10= new Tg10(virt_drive_name);
  g11= new Tg11(virt_drive_name);
  checkParamList(argc);
  check_and_move();
  open_data_files();
  g1->action(B_GETLOWEST);//initial initialization of queues
  Max_Count[0]=  g1->dat.var.integr ;
  Max_Count[1]=  g1->dat.var.arch ;
  Max_Count[2]=  g1->dat.var.curr ;
  Max_Count[3]=  g1->dat.var.mnemo ;
  Max_Count[4]=  g1->dat.var.graf ;
  Max_Count[5]=  g1->dat.var.a_r_copy ;
  Max_Count[6] = g1->dat.var.navigate ;
  memset(Curr_Count,0,sizeof(Curr_Count) );
  if(Rd_Acp_One_Count(20,Acp_Base_Address) < 0)
  {
    flWait_for_Address = True;
    tune_ACP();
  }
  mainmnu();
}


void TAsodu::open_data_files(void)
{
  unsigned char name[12]="\0";
  int status;
  unsigned char buf[160]="\0";
  TDialog* dlg = new TDialog(TRect(22,8,53,12),"COOБЩЕНИЕ:");
  TColoredText* Msg = new TColoredText(TRect(1,1,30,3),"\n\03Идет открытие рабочих копий баз данных.\n\3Ошибок нет",0x20);
  Msg->options = 0x0277;
  Msg->eventMask = 0x0200;
  dlg->insert(Msg);
  if(validView(dlg))
  {
    insert(dlg);
  }
  c2->open();
  if (c2->st){ status = c2->st; strcat(name,c2->name);goto error_msg;}
  c3->open();
  if (c3->st){ status = c3->st; strcat(name,c3->name);goto error_msg;}
  c4->open();
  if (c4->st){ status = c4->st; strcat(name,c4->name);goto error_msg;}
  c5->open();
  if (c5->st){ status = c5->st; strcat(name,c5->name);goto error_msg;}
  c6->open();
  if (c6->st){ status = c6->st; strcat(name,c6->name);goto error_msg;}
  d03->open();
  if (d03->st){ status = d03->st; strcat(name,d03->name);goto error_msg;}
  d04->open();
  if (d04->st){ status = d04->st; strcat(name,d04->name);goto error_msg;}
  d05->open();
  if (d05->st){ status = d05->st; strcat(name,d05->name);goto error_msg;}
  d06->open();
  if (d06->st){ status = d06->st; strcpy(name,d06->name);goto error_msg;}
  d07->open();
  if (d07->st){ status = d07->st; strcpy(name,d07->name);goto error_msg;}
  g1->open();
  if (g1->st){ status = g1->st; strcpy(name,g1->name);goto error_msg;}
  g4->open();
  if (g4->st){ status = g4->st; strcpy(name,g4->name);goto error_msg;}
  g6->open();
  if (g6->st){ status = g6->st; strcpy(name,g6->name);goto error_msg;}
  g7->open();
  if (g7->st){ status = g7->st; strcpy(name,g7->name);goto error_msg;}
  g8->open();
  if (g8->st){ status = g8->st; strcpy(name,g8->name);goto error_msg;}
  g10->open();
  if (g10->st){ status = g10->st; strcpy(name,g10->name);goto error_msg;}
  g11->open();
  if (g11->st){ status = g11->st; strcpy(name,g11->name);goto error_msg;}
  destroy(dlg);
  init_DB('i');
  return;
  error_msg:
     destroy(dlg);
     flWait_for_Address = True;
     strcpy(buf, "\nОбнаружена ошибка#" );
     itoa(status,name,10);
     strcat(buf,name);
     strcat(buf,"\nПерегрузите программу!\n");
     switch(status)
     {
	   case 2:   strcat(buf,"  авария: Ошибка ввода/вывода!  "); break;
	   case 3:   strcat(buf,"  авария: файл данных не открыт!  "); break;
	   case 4:   strcat(buf,"  Не могу найти текущей записи\n    выберите ее!  "); break;
	   case 5:   strcat(buf,"  Не может быть 2-х одинаковых дат!  "); break;
	   case 6:   strcat(buf,"  Неверный ключ БД\n    выберите ее!  "); break;
	   case 8:   strcat(buf,"  Неверная позиция!(попробуйте еще раз)  "); break;
	   case 9:   strcat(buf,"  Попытка работы с несуществующей запись.!\n(архив пуст?)  "); break;
	   case 11:   strcat(buf,"  Попытка работы с несуществующей запись.!\n(архив пуст?)  ");break;
	   case 12:  strcat(buf,"  Не найден архивный файл!  ");break;
	   case 14:
	   case 15:
	   case 18:  strcat(buf,"   Виртуальный диск переполнен!\n Увеличьте его размер\0"); break;
	   case 19:  strcat(buf,"   Невостановимая ошибка,сохранность\n архива не гарантируется!\0"); break;
	   case 20:  strcat(buf,"   Запускайтесь с ASODU.BAT! ( \0"); break;
	   case 24:   strcat(buf,"  Мал размер страницы ( < 1024bytes)!  \0"); break;
	   case 35:  strcat(buf,"   Нет такого диска! Укажите существующий\nвиртуальный диск  \0"); break;
	   case 47:  strcat(buf,"   Слишком много открытых файлов!\0"); break;
	   case 57:  strcat(buf,"   Ошибка дополнительной памяти! \0"); break;
	   case 86:  strcat(buf,"   Прошлый выход  был некорректнен!  \0");break;
	   case 1002:  strcat(buf,"  Мало тпамяти!  \0"); break;
	   default:  strcat(buf,"  Спишите # ошибки и прокон.\n у разработчика\0");break;
       }
       messageBox( (const signed char*) buf, mfError | mfOKButton);
}

void TAsodu::Get_Schemes(void)
{
  int st;
  g4->action(B_GETLOWEST);
  st = g4 -> st;
  m_slides=0;
  while(!st)
  {
	memcpy(Sld_Name[m_slides],g4->dat.var.sld_name,20);
	Sld_Name[m_slides][19]='\0';
	memcpy(File_Name[m_slides],g4->dat.var.file_name,8 );
	File_Name[m_slides][8]='\0';
	Sld_Code[m_slides] = g4->dat.var.color;
	Sld_Name[m_slides][20]=g4->dat.var.back_gr;   /* Background color for the slide */
	g4->action(B_GETNEXT);
	if(++m_slides>10) break;
  }
  return;
}


TAsodu ::~TAsodu(void)
{
  d07->action(B_RESET);
  fcloseall();
  exit(1);
}


#endif