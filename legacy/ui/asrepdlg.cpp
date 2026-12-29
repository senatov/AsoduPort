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
#define Uses_TChDirDialog

#include <tv.h>
#include <mem.h>
#include <alloc.h>
#include <dos.h>
#include <dir.h>

#include "tcolortx.h"
#include "tinplong.h"
#include "beta.h"
#include "btr.def"
#include "as_btr.h"

// dialog variables

struct tm *t,t0;
time_t ltime;
TInputLong *year_b;
TInputLong *mon_b;
TInputLong *day_b;
TInputLong *shift_b;

void TAsodu::rep_dlg(void)
{
  int i;
  TView *control;
  g1->action(B_GETLOWEST);
  TDialog *dlg = new TDialog(TRect(12, 3, 68,10), "Формирование сменных рапортов");
  if (!dlg) return;

  dlg->options |= ofCenterX | ofCenterY;

  control = new TButton(TRect(14, 4, 41, 6), "Сформировать рапорт", cmOK, bfDefault);
  control->options |= ofCenterX;
  dlg->insert(control);

  control = new TStaticText(TRect(2, 2, 7, 3), "года");
  dlg->insert(control);

  control = new TStaticText(TRect(15, 2, 22, 3), "месяца");
  dlg->insert(control);

  control = new TStaticText(TRect(30, 2, 35, 3), "числа\n"
       "\n");
  dlg->insert(control);

  control = new TStaticText(TRect(43, 2, 49, 3), "смены#");
  dlg->insert(control);

  control = new TColoredText(TRect(9, 1, 46, 2), "Составить сменный рапорт на:\n"
       "", 0x71);
  control->options |= ofCenterX;
  dlg->insert(control);

  year_b = new TInputLong(TRect(7, 2, 13, 3), 3, 0, 99, 0, 0);
  dlg->insert(year_b);

  mon_b = new TInputLong(TRect(22, 2, 28, 3), 3, 1, 12, 0, 0);
  dlg->insert(mon_b);

  day_b = new TInputLong(TRect(35, 2, 41, 3), 3, 0, 31, 0, 0);
  dlg->insert(day_b);

  shift_b = new TInputLong(TRect(49, 2, 53, 3), 4, 1,g1->dat.var.shifts, 0, 0);
  dlg->insert(shift_b);

  control = new TStaticText(TRect(22, 14, 38, 15), "вывод рапорта\n");
  dlg->insert(control);
  control->options |= ofCenterX;

  dlg->selectNext(False);
  // assignment to the dialog
  c6->action(B_GET_LAST);
  if(!c6->st)
  {
    ar.year_b_v  = c6->dat.var.year;
    ar.mon_b_v   = c6->dat.var.month;
    ar.day_b_v   = c6->dat.var.day;
    ar.shift_b_v = c6->dat.var.smena_n;
  }
  i = 0;
  dlg->setData(&ar);
  if (validView(dlg))
  {
    ushort do_it =  deskTop->execView(dlg);
    if (do_it == cmCancel)
    {
      destroy( dlg );
      return;
    }
    dlg->getData(&ar);
    // assignment from the dialog
    t0[0] = ar.year_b_v;
    t0[1] = ar.mon_b_v;
    t0[2] = ar.day_b_v;
    t0[3] = ar.shift_b_v;
    t0[4] = t0[5] = t0[6] = t0[7] = 0;
    generate_report();//report for one shift only
    destroy( dlg );
    setpath();
    return;
  }
}

void TAsodu::change_dir()
{
  TChDirDialog *tch;
  g1->action(B_GETLOWEST);
  setdisk(g1->dat.var.report_drive_n);
  chdir("\\");
  tch = new TChDirDialog(0,0);
  if (validView(tch))
  {
     ushort do_it =  deskTop->execView(tch);
     if (do_it == cmCancel)
     {
       destroy( tch );
       setpath();
       return;
     }
     else
     {
       g1->dat.var.report_drive_n = getdisk();
       destroy(tch);
       g1->action(B_UPDATE);
     }
  }
}