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

#include <tv.h>
#include <mem.h>
#include <alloc.h>
#include <dos.h>
#include "tcolortx.h"
#include "tinplong.h"
#include "beta.h"
#include "btr.def"
#include "as_btr.h"

TEvent event;

struct Data_Rec
{
  long navigate;
  long days;  //TInputlong
  long shifts;
  long integr;  //TInputloxng
  long arch;  //TInputlong
  long curr;  //TInputlong
  long mnemo;  //TInputlong
  long graf;  //TInputlong
  long a_r_copy;  //TInputlong
  long h_b1;  //TInputlong
  long m_b1;  //TInputlong
  long h_t1;  //TInputlong
  long m_t1;  //TInputlong
  long h_b2;  //TInputlong
  long m_b2;  //TInputlong
  long h_t2;  //TInputlong
  long m_t2;  //TInputlong
  long h_b3;  //TInputlong
  long m_b3;  //TInputlong
  long h_t3;  //TInputlong
  long m_t3;  //TInputlong
  long h_b4;  //TInputlong
  long m_b4;  //TInputlong
  long h_t4;  //TInputlong
  long m_t4;  //TInputlong
  long h_b5;  //TInputlong
  long m_b5;  //TInputlong
  long h_t5;  //TInputlong
  long m_t5;  //TInputlong
} atune; //here the exchange data with Tg01 (from as_btr.h) is stored  ;

TInputLong *a_r_copy_var;
TInputLong *arch_var;
TButton *button_cancel;
TButton *confitm_tune_button;
TInputLong *curr_var;
TInputLong *days_var;
TInputLong *shifts_var;
TInputLong *navigate_var;
TInputLong *graf_var;
TInputLong *h_b1_var;
TInputLong *h_b2_var;
TInputLong *h_b3_var;
TInputLong *h_b4_var;
TInputLong *h_b5_var;
TInputLong *h_t1_var;
TInputLong *h_t2_var;
TInputLong *h_t3_var;
TInputLong *h_t4_var;
TInputLong *h_t5_var;
TColoredText *info;
TColoredText *info_tune_period;
TInputLong *integr_var;
TInputLong *m_b1_var;
TInputLong *m_b2_var;
TInputLong *m_b3_var;
TInputLong *m_b4_var;
TInputLong *m_b5_var;
TInputLong *m_t1_var;
TInputLong *m_t2_var;
TInputLong *m_t3_var;
TInputLong *m_t4_var;
TInputLong *m_t5_var;
TInputLong *mnemo_var;
TColoredText *smen1_field;
TColoredText *smen2_field;
TColoredText *smen3_field;
TColoredText *smen4_field;
TColoredText *smen5_field;
TColoredText *days_info;

void TAsodu::tune(void)
{
  int i;
  TDialog* tune_dialog = new TDialog(TRect(9,0,56,22), "Время начала и окончания смен");
  if (!tune_dialog) return ;
  tune_dialog->options = 0x0204;
  smen1_field = new TColoredText(TRect(1,1,39,2), "Cмены 1: c     ч.     м.   до "
	   "    ч.     м.  ", 0x70);
  tune_dialog->insert(smen1_field);

  smen2_field = new TColoredText(TRect(7,2,45,3), "2: c     ч.     м.   до     ч."
	   "     м.", 0x70);
  tune_dialog->insert(smen2_field);

  smen3_field = new TColoredText(TRect(7,3,45,4), "3: с     ч.     м.   до.    ч."
	   "     м.", 0x70);
  tune_dialog->insert(smen3_field);

  smen4_field = new TColoredText(TRect(7,4,45,5), "4: c     ч.     м.   до     ч."
	   "     м.", 0x70);
  tune_dialog->insert(smen4_field);

  smen5_field = new TColoredText(TRect(7,5,45,6), "5: с     ч.     м.   до     ч."
	   "     м. ", 0x70);
  tune_dialog->insert(smen5_field);

  navigate_var = new TInputLong(TRect(23,6,29,7), 4, 1, 0xFF, 2, "Опрос сигналов");
  navigate_var->options = 0x0035 ;
  tune_dialog->insert(navigate_var);
  tune_dialog->insert(new TLabel(TRect(4,6,23,7), "~О~прос сигналов", navigate_var));

  days_var = new TInputLong(TRect(23,7,29,8), 4, 1, 366, 2, "Информацию хранить");
  days_var->options = 0x0035 ;
  tune_dialog->insert(days_var);
  tune_dialog->insert(new TLabel(TRect(4,7,23,8), "Информацию ~х~ранить", days_var));

  shifts_var = new TInputLong(TRect(23,8,29,9), 4, 1, 5, 2, "Кол-во смен");
  shifts_var->options = 0x0035 ;
  tune_dialog->insert(shifts_var);
  tune_dialog->insert(new TLabel(TRect(4,8,23,9), "Кол-во см~е~н", shifts_var));


  integr_var = new TInputLong(TRect(32,11,39,12), 5, 1, 30000, 2, "Интегрирования/усреднения");
  integr_var ->options = 0x0035 ;
  tune_dialog->insert(integr_var);
  tune_dialog->insert(new TLabel(TRect(5,11,31,12), "Инте~г~рирования/усреднения", integr_var));

  arch_var = new TInputLong(TRect(32,12,39,13), 5, 1, 30000, 2, "Архивирования");
  tune_dialog->insert(arch_var);
  tune_dialog->insert(new TLabel(TRect(16,12,30,13), "А~р~хивирования", arch_var));

  curr_var = new TInputLong(TRect(32,13,39,14), 5, 1, 30000, 2, "Отображения текущих значений");
  curr_var->options = 0x0035 ;
  tune_dialog->insert(curr_var);
  tune_dialog->insert(new TLabel(TRect(2,13,31,14), "Отображения текущих зна~ч~ений", curr_var));

  mnemo_var = new TInputLong(TRect(32,14,39,15), 5, 1, 30000, 2, "Отображения мнемосхем");
  mnemo_var->options = 0x0035 ;
  tune_dialog->insert(mnemo_var);
  tune_dialog->insert(new TLabel(TRect(9,14,31,15), "Отображения ~м~немосхем", mnemo_var));

  graf_var = new TInputLong(TRect(32,15,39,16), 5, 1, 30000, 2, "Отображения графиков");
  graf_var->options = 0x0035 ;
  tune_dialog->insert(graf_var);
  tune_dialog->insert(new TLabel(TRect(10,15,31,16), "Отображения гра~ф~иков", graf_var));

  a_r_copy_var = new TInputLong(TRect(32,16,39,17), 5, 100, 30000, 2, "Создания резервной копии БД");
  a_r_copy_var->options = 0x0035 ;
  tune_dialog->insert(a_r_copy_var);
  tune_dialog->insert(new TLabel(TRect(3,16,31,17), "Создания резервной ~к~опии БД", a_r_copy_var));

  h_b1_var = new TInputLong(TRect(11,1,16,2), 3, 0, 24, 2, 0);
  tune_dialog->insert(h_b1_var);

  m_b1_var = new TInputLong(TRect(18,1,23,2), 3, 0, 59, 2, 0);
  tune_dialog->insert(m_b1_var);

  h_t1_var = new TInputLong(TRect(30,1,35,2), 3, 0, 24, 2, 0);
  tune_dialog->insert(h_t1_var);

  m_t1_var = new TInputLong(TRect(37,1,42,2), 3, 0, 59, 2, 0);
  tune_dialog->insert(m_t1_var);

  h_b2_var = new TInputLong(TRect(11,2,16,3), 3, 0, 24, 2, 0);
  tune_dialog->insert(h_b2_var);

  m_b2_var = new TInputLong(TRect(18,2,23,3), 3, 0, 59, 2, 0);
  tune_dialog->insert(m_b2_var);

  h_t2_var = new TInputLong(TRect(30,2,35,3), 3, 0, 24, 2, 0);
  tune_dialog->insert(h_t2_var);

  m_t2_var = new TInputLong(TRect(37,2,42,3), 3, 0, 59, 2, 0);
  tune_dialog->insert(m_t2_var);

  h_b3_var = new TInputLong(TRect(11,3,16,4), 3, 0, 24, 2, 0);
  tune_dialog->insert(h_b3_var);

  m_b3_var = new TInputLong(TRect(18,3,23,4), 3, 0, 59, 2, 0);
  tune_dialog->insert(m_b3_var);

  h_t3_var = new TInputLong(TRect(30,3,35,4), 3, 0, 24, 2, 0);
  tune_dialog->insert(h_t3_var);

  m_t3_var = new TInputLong(TRect(37,3,42,4), 3, 0, 59, 2, 0);
  tune_dialog->insert(m_t3_var);

  h_b4_var = new TInputLong(TRect(11,4,16,5), 3, 0, 24, 2, 0);
  tune_dialog->insert(h_b4_var);

  m_b4_var = new TInputLong(TRect(18,4,23,5), 3, 0, 59, 2, 0);
  tune_dialog->insert(m_b4_var);

  h_t4_var = new TInputLong(TRect(30,4,35,5), 3, 0, 24, 2, 0);
  tune_dialog->insert(h_t4_var);

  m_t4_var = new TInputLong(TRect(37,4,42,5), 3, 0, 59, 2, 0);
  tune_dialog->insert(m_t4_var);

  h_b5_var = new TInputLong(TRect(11,5,16,6), 3, 0, 24, 2, 0);
  tune_dialog->insert(h_b5_var);

  m_b5_var = new TInputLong(TRect(18,5,23,6), 3, 0, 59, 2, 0);
  tune_dialog->insert(m_b5_var);

  h_t5_var = new TInputLong(TRect(30,5,35,6), 3, 0, 24, 2, 0);
  tune_dialog->insert(h_t5_var);

  m_t5_var = new TInputLong(TRect(37,5,42,6), 3, 0, 59, 2, 0);
  tune_dialog->insert(m_t5_var);

  info_tune_period = new TColoredText(TRect(5,9,35,10), "\003Настройка периодичности:", 0x74);
  tune_dialog->insert(info_tune_period);

  confitm_tune_button = new TButton(TRect(2,18,14,20), "~з~аписать", cmOK , bfDefault );
  tune_dialog->insert(confitm_tune_button);

  button_cancel = new TButton(TRect(25,18,39,20), "~о~тменить", cmCancel, bfNormal );
  tune_dialog->insert(button_cancel);

  days_info = new TColoredText(TRect(29,7,33,8), "дней", 0x70);
  tune_dialog->insert(days_info);
  info = new TColoredText(TRect(32,10,37,11), "\003ввод:", 0x7F);
  tune_dialog->insert(info);
  tune_dialog->selectNext(False);
  g1->action(B_GETLOWEST);
  for(i=0; i<5; i++)
  {
    g1->dat.var.s_b_m[i] = g1->dat.var.s_t_m[i] = 0;
  }
  atune.navigate = (long)g1->dat.var.navigate;
  atune.days =(long)g1->dat.var.days;
  atune.shifts = (long)g1->dat.var.shifts;
  atune.integr = (long)  g1->dat.var.integr  ;
  atune.arch   = (long)  g1->dat.var.arch     ;
  atune.curr   = (long)  g1->dat.var.curr     ;
  atune.mnemo  = (long)  g1->dat.var.mnemo    ;
  atune.graf   = (long)  g1->dat.var.graf     ;
  atune.a_r_copy = (long)  g1->dat.var.a_r_copy;
  atune.h_b1 = (long) g1->dat.var.h_b[0];
  atune.h_b2 = (long) g1->dat.var.h_b[1];
  atune.h_b3 = (long) g1->dat.var.h_b[2];
  atune.h_b4 = (long) g1->dat.var.h_b[3];
  atune.h_b5 = (long) g1->dat.var.h_b[4];
  atune.m_b1 = (long) g1->dat.var.m_b[0];
  atune.m_b2 = (long) g1->dat.var.m_b[1];
  atune.m_b3 = (long) g1->dat.var.m_b[2];
  atune.m_b4 = (long) g1->dat.var.m_b[3];
  atune.m_b5 = (long) g1->dat.var.m_b[4];

  atune.h_t1 = (long) g1->dat.var.h_t[0];
  atune.h_t2 = (long) g1->dat.var.h_t[1];
  atune.h_t3 = (long) g1->dat.var.h_t[2];
  atune.h_t4 = (long) g1->dat.var.h_t[3];
  atune.h_t5 = (long) g1->dat.var.h_t[4];

  atune.m_t1 = (long) g1->dat.var.m_t[0];
  atune.m_t2 = (long) g1->dat.var.m_t[1];
  atune.m_t3 = (long) g1->dat.var.m_t[2];
  atune.m_t4 = (long) g1->dat.var.m_t[3];
  atune.m_t5 = (long) g1->dat.var.m_t[4];

  tune_dialog->setData(&atune);
  if (validView(tune_dialog))
  {
    ushort do_it =  deskTop->execView(tune_dialog);
    if( do_it != cmCancel)
    {
      tune_dialog->getData(&atune);
    }
  }
  else
  {
    destroy( tune_dialog );
    return;
  }
  g1->dat.var.navigate = (int)atune.navigate;
  g1->dat.var.days   = (int)atune.days;
  g1->dat.var.shifts = (int)atune.shifts;
  g1->dat.var.integr = (int) atune.integr ;
  g1->dat.var.arch   = (int) atune.arch   ;
  g1->dat.var.curr   = (int) atune.curr   ;
  g1->dat.var.mnemo  = (int) atune.mnemo  ;
  g1->dat.var.graf   = (int) atune.graf   ;
  g1->dat.var.a_r_copy = (int) atune.a_r_copy ;
  g1->dat.var.h_b[0] = (int) atune.h_b1;
  g1->dat.var.h_b[1] = (int) atune.h_b2;
  g1->dat.var.h_b[2] = (int) atune.h_b3;
  g1->dat.var.h_b[3] = (int) atune.h_b4;
  g1->dat.var.h_b[4] = (int) atune.h_b5;

  g1->dat.var.m_b[0] = (int) atune.m_b1;
  g1->dat.var.m_b[1] = (int) atune.m_b2;
  g1->dat.var.m_b[2] = (int) atune.m_b3;
  g1->dat.var.m_b[3] = (int) atune.m_b4;
  g1->dat.var.m_b[4] = (int) atune.m_b5;
  g1->dat.var.h_t[0] = (int) atune.h_t1;
  g1->dat.var.h_t[1] = (int) atune.h_t2;
  g1->dat.var.h_t[2] = (int) atune.h_t3;
  g1->dat.var.h_t[3] = (int) atune.h_t4;
  g1->dat.var.h_t[4] = (int) atune.h_t5;

  g1->dat.var.m_t[0] = (int) atune.m_t1 ;
  g1->dat.var.m_t[1] = (int) atune.m_t2 ;
  g1->dat.var.m_t[2] = (int) atune.m_t3 ;
  g1->dat.var.m_t[3] = (int) atune.m_t4 ;
  g1->dat.var.m_t[4] = (int) atune.m_t5 ;
  for(i=0;i<5;i++)
  {
    g1->dat.var.s_b_m[i] = g1->dat.var.h_b[i]*60 + g1->dat.var.m_b[i];
    g1->dat.var.s_t_m[i] = g1->dat.var.h_t[i]*60 + g1->dat.var.m_t[i];
  }
  g1->action(B_UPDATE);
  int st = g1->st;
  destroy( tune_dialog );
  if(!st)//i.e. all operations completed successfully
  {
    tune_dialog = new TDialog(TRect(22,8,53,12)," COOБЩЕНИЕ:\0");
    TColoredText* Msg = new TColoredText(TRect(1,1,30,3),"\003ЗАПИСАНО УСПЕШНО\0",0x20);
    Msg->options = 0x0277;
    Msg->eventMask = 0x0200;
    tune_dialog->insert(Msg);
    if(validView(tune_dialog))
    {
      insert(tune_dialog); /// queue correction
      Max_Count[0] =  g1->dat.var.integr ;
      Max_Count[1] =  g1->dat.var.arch ;
      Max_Count[2] =  g1->dat.var.curr ;
      Max_Count[3] =  g1->dat.var.mnemo ;
      Max_Count[4] =  g1->dat.var.graf ;
      Max_Count[5] =  g1->dat.var.a_r_copy ;
      Max_Count[6] =  g1->dat.var.navigate ;
      destroy( tune_dialog);
    }
  }
  else
  {
    tune_dialog = new TDialog(TRect(22,8,53,12)," ОШИБКА:\0");
    TColoredText* Msg = new TColoredText(TRect(1,1,30,3),"\n\003При записи произошла ошибка"
				 "\n\003попробуйте еще раз...\0",0x4F);
    Msg->options = 0x0277;
    Msg->eventMask = 0x0200;
    tune_dialog -> insert(Msg);
    if(validView(tune_dialog))
    {
      insert(tune_dialog);
    }
    destroy( tune_dialog );
  }
}


void TWindow::handleEvent( TEvent& event )
{
  TRect  limits;
  TPoint min, max;
	TGroup::handleEvent(event);
	if( event.what== evCommand )
	switch (event.message.command)
		{
		case  cmResize:
		if( (flags & (wfMove | wfGrow)) != 0 )
			{
			limits = owner->getExtent();
			sizeLimits(min, max);
			dragView( event, dragMode | (flags & (wfMove | wfGrow)),
				  limits, min, max);
			clearEvent(event);
			}
		break;
		case  cmClose:
		if( (flags & wfClose) != 0 &&
			( event.message.infoPtr == 0 || event.message.infoPtr == this )
		  )
			{
			if( (state & sfModal) == 0 )
			close();
			else
			{
			event.what = evCommand;
			event.message.command = cmCancel;
			putEvent( event );
			}
			clearEvent( event );
			}
		break;
		case  cmZoom:
		if( (flags & wfZoom) != 0 &&
			(event.message.infoPtr == 0 || event.message.infoPtr == this)
		  )
			{
			zoom();
			clearEvent(event);
			}
		break;
		}
	else if( event.what == evKeyDown )
		switch (event.keyDown.keyCode)
		{
		case  kbDown:
		case  kbTab:
			selectNext(False);
			clearEvent(event);
			break;
		case  kbUp:
		case  kbShiftTab:
			selectNext(True);
			clearEvent(event);
			break;
		}
	else if( event.what == evBroadcast &&
		 event.message.command == cmSelectWindowNum &&
		 event.message.infoInt == number &&
		 (options & ofSelectable) != 0 )
	{
	   select();
	   clearEvent(event);
	}
}










