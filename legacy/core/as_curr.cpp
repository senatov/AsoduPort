//current values!!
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
#define Uses_TDialog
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
#define Uses_THistoryDialog
#define Uses_TListBox
#define Uses_TStringCollection
#define Uses_TMemo
#define Uses_TColoredText
#define Uses_TInputLong
#include <stdlib.h>
#include <conio.h>
#include <stdio.h>
#include <tv.h>
#include "beta.h"
#include "as_btr.h"
#include "btr.def"
#include "tcolortx.h"
#include "tinplong.h"



void TAsodu::Current(void)
{
  int  st = 0, All= 0, Dec = 0;
  int i_c = 0;
  uchar swap_g6[8];
  uchar label[52];
  uchar data[7];
  TView* elem;
  uchar Buf[12];
  d07->action(B_GETLOWEST);
  for (int i = 0 ;i < vz;i++)
  {
    d07 -> action(B_GETNEXT);
  }
  memcpy(g6->key,d07->dat.var.p_kod,2);
  i_p = 0;
  g6->action(B_GET_EQ);
  st = g6->st;
  while(st==0 && i_p<22)
  {
    g6->dat.var.all_nums=(g6->dat.var.all_nums =='\0') ? 'd' :'a';
    *d03->key=g6->dat.buf[2];
    d03->action(B_GET_EQ);
    st = d03->st;
    if(st==0)
    {
      *d04->key = g6->dat.buf[2];
      d04->key[1] = g6->dat.buf[3];
      d04->action(B_GET_EQ);
      st = d04->st;
      if(st==0)
      {
	if(g6->dat.var.all_nums== 'a')
	{
	  memcpy(d05->key,g6->dat.buf+4,2);
	  d05->action(B_GET_EQ);
	  st = d05->st;
	}
	else
	{
	  memcpy(d06->key,g6->dat.buf+4,2);
	  d06->action(B_GET_EQ);
	  st = d06->st;
	}
	if(st==0)
	{
	  g6->st = 4;
	  memcpy(swap_g6,g6->dat.buf,sizeof(g6->dat.buf));//save buffer
	  g6->action(B_GET_POS);
	  st =  g6->st;
	  memcpy((char*)&rec_par[i_p],g6->dat.buf,4);
	  memcpy(g6->dat.buf,swap_g6,sizeof(g6->dat.buf));//restore buffer
	  memcpy(pnl[i_p].Depart,d03->dat.buf+1,10);
	  memcpy(pnl[i_p].Block,d04->dat.buf+2,15);
	  memcpy(pnl[i_p].Key,g6->dat.buf+2,4);//Codes: shop|block|parameter

	  if(g6->dat.var.all_nums== 'a')
	  {
	    memcpy(pnl[i_p].Variable,d05->dat.buf+2 ,20);
	    memcpy(c2->key,g6->dat.buf+2,4);
	    c2->action(B_GET_EQ);
	    st = c2->st;
	    if(!st)
	    {
	      memcpy((char *)&pnl[i_p].Meaning,c2->dat.buf+4,4);
	      strcpy(pnl[i_p].Format,"f");
	      memcpy((char *)&All,g6->dat.buf+6,1);
	      memcpy((char *)&Dec,g6->dat.buf+7,1);
	      itoa(All,pnl[i_p].Format+1,10);
	      strcat(pnl[i_p].Format,".");
	      itoa(Dec,Buf,10);
	      strcat(pnl[i_p].Format,Buf);
	      if( Dec >= (All-1) )
	      {
		strcpy(pnl[i_p].Format,"f6.3");
	      }
	      ++i_p;
	    }
	  }
	  else
	  {
	    memcpy(pnl[i_p].Variable,d06->dat.buf+2,20);
	    memcpy(c3->key,g6->dat.buf+2,4);
	    c3->action(B_GET_EQ);
	    st = c3->st;
	    if(!st)
	    {
	      memcpy((char *)&pnl[i_p].Meaning,c3->dat.buf+4,2);
	      strcpy(pnl[i_p].Format,"i");
	      memcpy((char *)&All,g6->dat.buf+6,2);
	      itoa(All,pnl[i_p].Format+1,10);
	      ++i_p;
	    }
	  }
	}
      }
    }
    g6->action(B_GETNEXT);
    st = g6->st;
    if((vz=memcmp(g6->key,d07->dat.var.p_kod,2))!=0) st=9;
  }
  TDialog* Wnd = new TDialog(TRect(0, 0, 63, 24), "Текущие значения");
  if (!Wnd)
  {
    return;
  }
  for(i_c = 0;i_c < i_p; i_c++)
  {
     curr_table[i_c] = NULL;
  }
  for(i_c = 0;i_c < i_p; i_c++)
  {
    memcpy(label,pnl[i_c].Depart,10);
    memcpy(label+10,"  ",2);
    memcpy(label+12,pnl[i_c].Block,15);
    memcpy(label+27,"  ",2);
    memcpy(label+29, pnl[i_c].Variable,20);
    label[49] = '\0';
    elem = new TColoredText(TRect(1, 1+i_c, 50, 2+i_c),
				   (const char*)label, 0x71);
    Wnd->insert(elem);
    sprintf(data,"%.3f",pnl[i_c].Meaning);
    curr_table[i_c] = new TColoredText(TRect(51, 1+i_c, 61, 2+i_c),
				       (const char*)data, 0x78);
    elem->options |= ofBuffered;
    Wnd->insert(curr_table[i_c]);
    memset(label,'\0',sizeof(label));
  }
  if ( validView(Wnd) )
  {
    ushort do_it =  deskTop->execView(Wnd);
    if( do_it == cmCancel)
    {
      destroy(Wnd);
      flCurrents = False;
    }
  }
}


void TAsodu::Modify_Panel(void)
{
  int i;
  uchar *data;
  for(i = 0;i < i_p; i++)
  {
    sprintf(data =(uchar*)malloc(sizeof(pnl[i].Meaning)),"%.3f",pnl[i].Meaning);
    if(pnl[i].Format[0]=='i')
    {
      if(data=='\0')
      {
	curr_table[i]->setText("ВЫКЛ.");
      }
      else
      {
	curr_table[i]->setText("ВКЛ. ");
      }
    }
    else
    {
      if (curr_table[i])
      {
	curr_table[i]->setText(data);
	curr_table[i]->draw();
      }
    }
    free(data);
  } //for
}















