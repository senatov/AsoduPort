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

#include "beta.h"
#include <tv.h>
#include <dir.h>
#include <stdio.h>
#include <mem.h>
#include <alloc.h>
#include <dos.h>
#include <conio.h>
#include <graphics.h>
#include <math.h>
#include "tcolortx.h"
#include "copy_to.h"
#include "tinplong.h"
#include "btr.def"
#include "as_btr.h"

extern "C" int  Rd_Acp_One_Count(int,int);
extern "C" void Send_Cr(int,int);
extern "C"  int I_Port(int);//Incidentally, these routines work in a dirty way
						 // completely knock out the mouse
						 // or, if the mouse is not knocked out, they make						 // it dance across the screen in time with idle() - total madhouse!!!

static float Max_Scale=10.24;// Scale maximum
static Boolean flUpdate = False;

inline void TAsodu::Draw_Block(int l0,int c0,int l1,int c1,int Color,int Style)
{
  int poly[8];
  poly[0] =c0;   // 1st vertex
  poly[1] =l0;

  poly[2] = c0;  // 2nd
  poly[3] = l1;

  poly[4] = c1;  // 3rd
  poly[5] = l1;

  poly[6] = c1;  //4th
  poly[7] = l0;
  setfillstyle(Style, Color);
  fillpoly(4,poly);
}



void TAsodu::idle(void)
{
  TEvent ev;
  int st;
  if ( !flGraf)
  {
    if ( deskTop->current == 0 )
    {
      if (MainMnu->return_current() == 0)
      {
	ev.what = evCommand;
	ev.message.command = cmMenu;
	putEvent(ev);
      }
    }
    TProgram::idle();
    heap->update();
    clock->update();
  }
  if (flWait_for_Address == False)
  {
    if(flCurrents)
    {
      for(st=0; st < i_p; st++)
      {
	memcpy(c2->key,s_d[st].Kod,4);
	c2->action(B_GET_EQ);
	if(c2->st)
	{
	  break;
	}
	pnl[st].Meaning = c2->dat.var.cov;
      }
    }
    if(flSlide)
    {
      for(st=0; st < Active_Diagrams; st++)
      {
	memcpy(c2->key,s_d[st].Kod,4);
	c2->action(B_GET_EQ);
	if(c2->st)
	{
	  break;
	}
	s_d[st].Meaning = c2->dat.var.chear_acp;
	s_d[st].R_Meaning = (s_d[st].R_Meaning>=0.)?c2->dat.var.chear_acp:-1.;
       }
    }
    Poll();
  }
}


void TAsodu::navigate(void)
{
  int st;
  if(First_Comm)
  {
    g7->action(B_GETLOWEST);
    st = g7->st;
    if(st) return;
    Init_Comm();
    if(! On_Off) return;
  }
  else
  if(First_Channel)
  {
    g7->action(B_GETNEXT);
    st = g7->st;
    if(st)
    {
      First_Comm=First_Channel=Filter=1;
      return;
    }
    Init_Comm();
    if(!On_Off) return;
  }
  if(First_Channel)
  {
    memcpy(g8->key,g7->dat.buf,2);
    g8->action(B_GET_EQ,1);// operation #5;
    st = g8->st;
    if(st) return;
    First_Channel=0;
  }
  else
  {
    g8->action(B_GETNEXT,1);
    st = g8->st;
    if(!st && !memcmp(g8->key,g7->dat.buf,2))
    {
     First_Channel=0;
    }
    else
    {
      First_Channel=1; return;
    }
  }
  memcpy(c2->key,g8->dat.buf,4);
  c2->action(B_GET_EQ);
  if(!st)
  {
    Form_Current_Value(Tries,Shift);
  }
  return;
}



void TAsodu::Init_Comm(void)
{
  int Port = 0, i;
  Port = g7->dat.var.port;
  On_Off = g7->dat.var.on_off;
  if(On_Off)
  {
    if(Port != Curr_Port)
    {
      i= (Port==1) ? 0 : 2;
      if (Acp_Base_Address > 0)
      {
	suspend();
	Port_Address = I_Port(i);
	TProgram::application -> redraw();
	resume();
      }
      Curr_Port = Port;
    }
    Comm = g7->dat.var.comm ;
    Tries = g7->dat.var.tries;
  }
  First_Comm = 0;
  First_Channel = 1;
  return;
}


int TAsodu::Form_Current_Value(int Tries,int Shift)
{
  int Chan=0,st, i1, Arch, C_Count, Count_Archive=0;
  long c_time;
  float Y;

  memcpy((char *)&Pass_Rec,g8->dat.buf+4,sizeof(Pass_Rec));
  memcpy((char *)&Chan,(char *)&Pass_Rec.Chan,1);
  i1=(int)(Pass_Rec.Sign & 0x80);
  Arch=(int)(Pass_Rec.Sign & 0x04);

  if(!i1) return 0;
  C_Count = c2->dat.var.c_count; //Current counter
  if(C_Count<Pass_Rec.Count_Mx) C_Count++;
  else
  {
    Y=Obtain_Signal(Comm,Chan,Tries,Shift); //
    if (flWait_for_Address == True) return 0;
    C_Count=0;//Obtain the average
    if(Y<0.) return -1;
    c2->dat.var.cov = Y;
    time(&c_time);
    c2->dat.var.c_t = c_time;
    c2->dat.var.chear_acp = Shear_Acp; /* Reading for the diagram */

    if(flCurrents)
    for(st=0; st < i_p; st++)
    {
      if(!memcmp(c2->dat.buf,pnl[st].Key,4))
      {
	 pnl[st].Meaning = Y;
      }
    }

    if(flSlide)
    for(st=0; st < Active_Diagrams; st++)
    if(!memcmp(c2->dat.buf,s_d[st].Kod,4))
    {
      s_d[st].Meaning = Shear_Acp;
      s_d[st].R_Meaning = (s_d[st].R_Meaning>=0.)?Y:-1.;
    }
  }
  if(Arch)
  {
   Count_Archive = Archivate_Current_Variable();
  }
  c2->dat.var.cn_ar_c = Count_Archive;
  c2->dat.var.c_count = C_Count;
  c2->action(B_UPDATE);
  return 0;
}




void TAsodu :: Integrate(void)
{
  int st, Count_Mx, A, I, Arch, i1, Count, Count_Archive=0;
  long Average_Count, tm, ltime;
  float Cov, Cav;
  g10->action(B_GETLOWEST);
  while(!g10->st)
  {
    i1=0;
    i1 = g10->dat.var.flags;
    st= i1 &  0x80;
    A=  i1 &  0x40;
    I=  i1 &  0x08;
    Arch = i1 & 0x04;
    if(st)
    {
      Count_Mx = g10->dat.var.count_obr;
      memcpy(c4->key,g10->dat.buf,4);
      c4->action(B_GET_EQ);
      if(!c4->st)
      {
	Count = c4->dat.var.c_count;
	if( Count < Count_Mx )
	{
	  ++Count;
	}
	else
	{
	  Count=0;
	  if((A != 0) || (I != 0))    /* Averaging/Integration ? */
	  {
	    memcpy(c2->key,g10->dat.buf+4,4);//assign cov to the key
	    c2->action(B_GET_EQ);
	    if(!c2->st)
	    {
	      tm = c4->dat.var.c_t; /*Time of last integration*/
	      if( tm <= 0L )
	      {
	       tm=i_time;
	      }
	      if(tm > 0L)
	      {
		Cav = c2->dat.var.cov;
		Cov = c4->dat.var.cov;
		time(&ltime);
		if( A != 0 )
		{
		  Average_Count = c4->dat.var.average_n;
		  Average_Count++;
		  c4->dat.var.average_n = Average_Count;
		  Cov+=Cav;
		}
		else
		{
		  Cov+=(Cav*(float)(ltime-tm)) / 3600;
		}
		c4->dat.var.c_t = ltime;
		c4->dat.var.cov = Cov;
	      }// There is a current time (tm>0), different from the last one
	    }// Base variable found in C2.BTR
	  }// There is averaging or integration
	} // Counter has reached Count_Mx
	if(Arch!=0)
	{
	  Count_Archive=Archivate_Report();
	}
	c4->dat.var.c_count = Count;
	c4->dat.var.cn_ar_c = Count_Archive;
	c4->action(B_UPDATE);
	st = c4->st;
      }     /* Found in C4.BTR */
    }     /* Connected       */
    g10->action(B_GETNEXT);
    st = g10->st;
  }
  return ;
}


int TAsodu :: Archivate_Report(void)
{
  int Count_Archive, Archive_Max, Archive_Position, Archive_Depth, st;
  Count_Archive = c4->dat.var.cn_ar_c;
  Archive_Max = g10->dat.var.count_arc;
  if(Count_Archive++ < Archive_Max) return Count_Archive;
  Count_Archive=0;
  Archive_Depth = g10->dat.var.depth_arc;
  Archive_Position = c4->dat.var.c_pos;
  Archive_Position++;
  Archive_Position=(Archive_Position < Archive_Depth)? Archive_Position:0;
  memcpy(c5->key,c4->dat.buf,4);
  memcpy(c5->key+4,(char *)&Archive_Position,2);
  c5->action(B_GET_EQ);
  st = c5->st;
  memcpy(c5->dat.buf,c4->dat.buf,13);            /*KH+KM+KA+Cov+TM+Cnt_Byte*/
  c5->dat.var.c_pos =Archive_Position;
  if(!st) c5->action(B_UPDATE);
  else    c5->action(B_INSERT);
  st = c5->st;
  if(!st) c4->dat.var.c_pos = Archive_Position;
return Count_Archive;

}



void TAsodu::tune_ACP(void)
{
  int i;
  struct Data_REC
  {
    int f;        //RadioButtons
  }d_r;
  int addr[5];
  addr[0] = 0x310;
  addr[1] = 0x320;
  addr[2] = 0x340;
  addr[3] = 0x380;
  addr[4] = 0x000;//demo mode;
  TRadioButtons *DEMObutton;
  TColoredText  *Title;
  TView *control;
  TDialog* AddrDlg = new TDialog(TRect(3,4,55,13), 0);
  if (!AddrDlg) return ;
  AddrDlg->options = 0x0012;
  AddrDlg->eventMask = 0xFF11;
  Title = new TColoredText(TRect(2,0,50,1), "\003 Ошибка АЦП", 0x9C);
  Title->options = 0x0100;
  Title->eventMask = 0x0000;
  AddrDlg->insert(Title);

  DEMObutton = new TRadioButtons( TRect( 40, 1, 50, 6),
			new TSItem( "310h",
			new TSItem( "320h",
			new TSItem( "340h",
			new TSItem( "380h",
			new TSItem( "~D~emo", 0)
			)))));

  AddrDlg->insert(DEMObutton);
  control = new TButton(TRect(18,6,32,8), "~З~аписать", cmOK, bfDefault);
  AddrDlg->insert(control);
  control = new TColoredText(TRect(9,2,38,5), "Программа не может обнаружить\n"
	   "АЦП на компьютере ввыберите\n"
	   "верный адрес либо DEMO-режим", 0x34);
  AddrDlg->insert(control);
  AddrDlg->selectNext(True);
  // we save the dialog data:
  for(i = 0; i < 4 ; i++)
  {
	if(Acp_Base_Address == addr[i]) d_r.f = i ;
  }
  AddrDlg->setData( &d_r );
  // and read it back when the Address dialog box is successfully closed
  if( (deskTop->execView( AddrDlg )) == cmCancel )
  {
	Acp_Base_Address = 0x0000;
	return;
  }
  AddrDlg->getData( &d_r );
  switch(d_r.f)
  {
	case 0: Acp_Base_Address = 0x310;
				  return;
	case 1: Acp_Base_Address = 0x320;
				  return;
	case 2: Acp_Base_Address = 0x340;
			 return;
	case 3: Acp_Base_Address = 0x380;
			 return;
	case 4: Acp_Base_Address = 0x0000;//demo!!!
  }
  flWait_for_Address = False;
  destroy( AddrDlg );
}



float TAsodu::Obtain_Signal(int Comm,int Chan,int Tries,int Shift)
{
  TEvent event;
  int i;
  int I_Result, Attempts;    // II_Result,;
  long  c_time;
  float F_Result= -1 ;
  float Y;
  int T = 140;
  float chsl;
  float zn;
  i = (Comm * 16) + Chan;
  if (Acp_Base_Address > 0) Send_Cr(Port_Address,i);
  if(Pass_Rec.hbk != 0.)
  {
	zn = Pass_Rec.lbk  - Pass_Rec.hbk;
	chsl= Pass_Rec.lbk * Pass_Rec.hbe - Pass_Rec.hbk*Pass_Rec.lbe;
	if( (zn < 0.0001) && (zn > -0.0001) )
	{
	  TDialog* dlg = new TDialog(TRect(22,8,53,12),"ERROR!");
	  TColoredText* Msg = new TColoredText(TRect(1,1,30,3),
				 "\003Слишком мал заданный диапазон !\0",0x4A);
	  Msg->options = 0x0277;
	  Msg->eventMask = 0x0200;
	  dlg->insert(Msg);
	  if(validView(dlg))
	  {
		insert(dlg);
	  }
	  getch();
	  return -2.;
	}
  }
  for(Attempts=0; Attempts<Tries; Attempts++)
  {
	if( Acp_Base_Address > 0) I_Result = Rd_Acp_One_Count(20,Acp_Base_Address);
	else
	{
	  time(&c_time);
	  I_Result = 100.*(5 + 1.5 * sin(6.*c_time/T)*exp(cos(6.28*c_time/3.3/T))+0.14*sin(40*c_time/T));
	}
	if(I_Result<0)
	{
	  flWait_for_Address = True;
	  event.what = evBroadcast;
	  event.message.command = cmInitAddrMenu;
	  putEvent(event);
	  return 0.;
	}
	Y=((float)I_Result)/100.;  // Y[i+1] at the current step
	if(Attempts>0) Y=Pass_Rec.k_ftr*Y+(1.-Pass_Rec.k_ftr)*F_Result;
	F_Result=Y;                // Y[i] for the next step
  }
   //   Temporary limitation for testing the shifted code scale
  if(F_Result<Pass_Rec.lbk) F_Result=Shear_Acp=Pass_Rec.lbk;
  Shear_Acp=Y;
  if(Pass_Rec.hbk!=0.)
  {
    chsl+=(Pass_Rec.lbe-Pass_Rec.hbe)*F_Result;
    Y=chsl/zn;
  }
  else
  {
    Y=Pass_Rec.lbe+F_Result*(Pass_Rec.bkb+F_Result*(Pass_Rec.bkc+
						 F_Result*Pass_Rec.bkd));
    Y+=Pass_Rec.bke*sqrt(F_Result);
  }
  return Y;
}



int TAsodu::Archivate_Current_Variable(void)
{
  int Count_Archive, Archive_Position, st;
  long c_t;
  c_t = c2->dat.var.c_t; // current time is assigned
  Count_Archive = c2->dat.var.cn_ar_c;//assign current archiving counter
  if( c_t <= (long)0)
  {
    return Count_Archive; /* No current points !*/
  }
  if(Count_Archive++<Pass_Rec.Archive_Max)
  {
     return Count_Archive;
  }
  Count_Archive=0;
  Archive_Position = c2->dat.var.init_arch;
  Archive_Position++;
  Archive_Position=(Archive_Position<Pass_Rec.Archive_Depth)?Archive_Position:0;
  memcpy(c5->key,c2->dat.buf,4);
  memcpy(c5->key+4,(char *)&Archive_Position,2);
  c5->action(B_GET_EQ);
  st = c5->st;
  memcpy(c5->dat.buf,c2->dat.buf,13);  // port & comm & chan & cov & c_t & flags
  memcpy(c5->dat.buf+13,(char *)&Archive_Position,2);
  if(!st) c5->action(B_UPDATE);
  else    c5->action(B_INSERT);
  st =  c5->st;
  if(!st) memcpy(c2->dat.buf+17,(char *)&Archive_Position,2);
  if (flGraf)
  {
    for(st=0; st < all_graphs; st++)
    {
      if(!memcmp(c5->dat.buf,Kod[st],4))
      {
	flUpdate = True;
	point[st].s = c5->dat.var.cov;//assign current value of analog parameter
	point[st].t = c5->dat.var.c_time;
      } //if
    } ///for
  }//if
  return Count_Archive;
}


void TAsodu::Modify_Graph(void)
{
  int  i;
  for(i = 0; i < all_graphs; i++)
  {
    Gr[i]->update(point[i]);//assign current value of analog parameter
  }
}


void TAsodu::Modify_Slide(void)
{
  int i, Delta_Y, Pre_Y, d_y, y ;
  char Value[20];
  for(i=0; i < Active_Diagrams; i++)
  {
	for(i=0; i < Active_Diagrams; i++)
	{
	  if(s_d[i].Type=='a')
	  {
		if(s_d[i].y_num>=0)
		{
		   y=s_d[i].y2-s_d[i].y_num;
		   setcolor(0);
		 //erasing the diagram, arrow, digits;
		   Draw_Block(y-6,s_d[i].x_num,y+6,s_d[i].x_num+34,0,1);
		}
		Pre_Y=(int)((s_d[i].Pre_Meaning/Max_Scale)*(s_d[i].y2-s_d[i].y0));
		Delta_Y=(int)((s_d[i].Meaning/Max_Scale)*(s_d[i].y2-s_d[i].y0));
		d_y=Delta_Y-Pre_Y;
		if( (s_d[i].R_Meaning<100000.) &&  (s_d[i].R_Meaning>=0.)  )
		{
		  //drawing the diagram, arrow, digits;
		   Draw_Scale(i);
		   s_d[i].y_num=Delta_Y;
		   y=s_d[i].y2-s_d[i].y_num;
		   sprintf(Value,"%.2f",s_d[i].R_Meaning);
		   setlinestyle(SOLID_LINE,0,THICK_WIDTH);
		   Line(s_d[i].x_num,y,s_d[i].x_num+5,y,LIGHTRED);
		   Line(s_d[i].x_num,y,s_d[i].x_num+3,y+3,LIGHTRED);
		   Line(s_d[i].x_num,y,s_d[i].x_num+3,y-3,LIGHTRED);
		   setlinestyle(SOLID_LINE,0,NORM_WIDTH);
		   s_d[i].R_Pre_Meaning=s_d[i].R_Meaning;
		   Put_G_Str(Value,s_d[i].x_num+7,y-5,12,8,YELLOW);
		}
		s_d[i].Pre_Meaning=s_d[i].Meaning;
		if(d_y>0)
		{
		  setcolor(s_d[i].colour);//draw diagrame[i];
		  Draw_Block(s_d[i].y2-Pre_Y,s_d[i].x2+2,s_d[i].y2-Delta_Y,
			   s_d[i].x0-2,s_d[i].colour,1);
		}
		if(d_y<0)
		{
		   setcolor(0);// clear diagrame[i]
		   Draw_Block(s_d[i].y2-Delta_Y,s_d[i].x2+1,s_d[i].y2-Pre_Y,
					  s_d[i].x0-1,0,1);
		}
	  }
	}//for
  }//for
}//end


void TAsodu::Poll()
{
  int i;
  for(i=0; i < Functions_Number; i++)
  {
	Curr_Count[i] ++;
	if( Curr_Count[i] == Max_Count[i] )
	{
	  Curr_Count[i] = 0;//when the turn comes - reset it!
	  switch(i)
	  {
	    case 0: if (flWait_for_Address) break ;
		    Integrate();
		    break;

	    case 1:  if (flWait_for_Address) break;
		     Archive();
		     break;

	    case 2:
		    if (flCurrents && !flWait_for_Address)
			Modify_Panel();
			break;

	    case 3: if(flSlide && !flWait_for_Address )
			 Modify_Slide();
			 break;

	    case 4: if(flGraf && flUpdate )
			  Modify_Graph();
			  flUpdate = False;
			  break;

	    case 5:   if (flWait_for_Address == True) break ;
			   reservate();
			   break;

	    case 6 :       navigate();
			   break;

	    default:       break;
	  }

	}//if
  }
  return;
}
