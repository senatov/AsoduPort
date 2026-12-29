#define Uses_TScroller
#define Uses_TScrollBar
#define Uses_TDialog
#define Uses_TButton
#define Uses_TSItem
#define Uses_TCheckBoxes
#define Uses_TRadioButtons
#define Uses_TLabel
#define Uses_TInputLine
#define Uses_TNSCollection
#define Uses_THistory
#define Uses_THistoryWindow
#define Uses_TListBox
#define Uses_TStringCollection
#define Uses_TMemo
#define Uses_TColoredText
#define Uses_TInputLong


#define Uses_TProgram
#include <tv.h>

#if !defined( __STRING_H )
#include <string.h>
#endif  // __STRING_H

#if !defined( __FSTREAM_H )
#include <fstream.h>
#endif  // __FSTREAM_H

#if !defined( __STRSTREA_H )
#include <strstrea.h>
#endif  // __STRSTREA_H

#if !defined( __IO_H )
#include <io.h>
#endif  // __IO_H

#include <conio.h>
#include <graphics.h>
#include <ctype.h>
#include <graphics.h>
#include <stdlib.h>

#include "beta.h"
#include "tcolortx.h"
#include "as_btr.h"
#include "btr.def"

void TAsodu::Draw_Scale(int Diag_Num)
{
  int y, d_y, i, cl=WHITE, dis;
  d_y=(s_d[Diag_Num].y2-s_d[Diag_Num].y0)>>2;
  Line(s_d[Diag_Num].x_num,s_d[Diag_Num].y0,
			  s_d[Diag_Num].x_num,s_d[Diag_Num].y2,cl);
  for(i=0,y=s_d[Diag_Num].y0; i<5; i++,y+=d_y)
  {
    dis=(i==1||i==3)?4:8;
    if(i==4) y=(i==4)?s_d[Diag_Num].y2:y;
    Line(s_d[Diag_Num].x_num,y,s_d[Diag_Num].x_num+dis,y,cl);
  }
}


void TAsodu::Put_G_Str(unsigned char *ptr,int x,int y,int xs,int ys,int color)
{
 setcolor(color);
 settextstyle(font,0,4);
 setusercharsize(10,xs,10,ys);
 outtextxy(x,y,ptr);
}

void TAsodu::Put_V_Str(unsigned char *ptr,int x,int y,int xs,int ys,int color)
{
 setcolor(color);
 settextstyle(font,1,4);
 setusercharsize(10,xs,10,ys);
 outtextxy(x,y,ptr);
}




void TAsodu::graficsMnu(void)// graph selection menu
{
  int id = 0;
  TStringCollection *txt = new TStringCollection( 6 , 1 );
  d07 -> action(B_GETLOWEST);
  while (!d07 -> st)
  {                 ////// dynamic list initialization //////
    if (d07->dat.var.p_kod[1] == 0x003)
    {
      txt -> atInsert(id,newStr( d07->dat.var.p_name) );
      id++;
    }
    d07 -> action(B_GETNEXT);
  }
  TDialog *td = new TDialog( TRect( 11, 1, 41, 16 ), NULL );
  if (!td) return ;
  TColoredText* m_h =new TColoredText(TRect(2,0,28,1), "\003Список графиков", 0x1C);
  m_h -> eventMask = 0x0000;
  td -> insert(m_h);
  TScrollBar *sb = new TScrollBar( TRect( 24, 1, 25, 12 ) );
  td -> insert( sb );
  TListBox *c = new TListBox( TRect( 3, 1, 24, 12 ), 1, sb);
  c->newList( txt );
  td -> insert( c );
  td -> insert( new TButton( TRect( 10, 12, 17, 14 ), "~O~K", cmOK,  bfDefault ) );
  td -> selectNext(False);
  if ( validView(td) )
  {
    if ( deskTop->execView( td ) == cmCancel )
    {
      vz = -1;
      destroy(txt);
      destroy( td );
      return ;
    }
    else
    {
      id = 0;
      vz =( c->focused );
      destroy(txt);
      destroy( td );
      return ;
    }
  }
}



void TAsodu::Show_Graphics(void) // selection made via global var vz
{                               //  now all that remains is to draw the selected one
  int st, poi, Archive_Position, j, ig ;
  uchar title[4][80];
  float s_yg;
  long c_time;
  flGraf = True;
  vz++;// index in the database is 1 greater!
  d07->key[0] = (char)vz;
  d07->key[1] = (char)3;
  d07->action(B_GET_EQ);
  if (d07->st) return;
  memcpy(P_Kod,  d07->dat.var.p_kod, sizeof(d07->dat.var.p_kod) );
  memcpy(P_Name, d07->dat.var.p_name, sizeof(d07->dat.var.p_name) );
  st = d07->st;
  memcpy(g6->key,P_Kod,2);
  all_graphs=0;
  g6->action(B_GET_EQ);//get: panel code, shop code, unit code, variable code, total digit count, digits after decimal point
  st = g6->st;
  while(  (!st) && (!memcmp(g6->key,P_Kod,2)) && (all_graphs<4) )
  {
    memcpy(c2->key,g6->dat.buf+2,4);
    c2->action(B_GET_EQ);
    st = c2->st;
    if(st!=0) return;
    memcpy(g8->key,c2->dat.buf,4);
    memcpy(Kod[all_graphs],c2->dat.buf,4);
    g8->action(B_GET_EQ);
    st = g8->st;
    if(st!=0) return;
    memcpy((unsigned char *)&Pass_Rec,g8->dat.buf+4,sizeof(Pass_Rec));
    y_min[all_graphs]=Pass_Rec.lbe;
    y_max[all_graphs]=Pass_Rec.hbe;//  Min&Max along the 'Y' axis
    All_Points[all_graphs]=
    (Pass_Rec.Archive_Depth<241)?Pass_Rec.Archive_Depth:240;
    Archive_Position = c2->dat.var.init_arch;
    Deps_Names[all_graphs][0]=Aggr_Names[all_graphs][0]=Var_Names[all_graphs][0]='\0';
    *d03->key=g6->dat.buf[2];
    d03->action(B_GET_EQ);
    st = d03->st;
    if(!st)
    {
      *d04->key=g6->dat.buf[2];
      d04->key[1]=g6->dat.buf[3];
      d04->action(B_GET_EQ);
      st = d04->st;

      if(!st)
      {
	memcpy(d05->key,g6->dat.buf+4,2);
	d05->action(B_GET_EQ);
	st = d05->st;

	if(!st)
	{//OFF TO THE DICTIONARIES, YOU BASTARD, for the various panel & unit names
	  memcpy(Deps_Names[all_graphs],d03->dat.var.name,10);
	  memcpy(Aggr_Names[all_graphs],d04->dat.var.name,15);
	  memcpy(Var_Names[all_graphs],d05->dat.var.name,20);
	  memcpy(title[all_graphs],Deps_Names[all_graphs],10);
	  memcpy(title[all_graphs]+10,"::",2);
	  memcpy(title[all_graphs]+12,Aggr_Names[all_graphs],15);
	  memcpy(title[all_graphs]+27,"::",2);
	  memcpy(title[all_graphs]+29,Var_Names[all_graphs],20);
	  memcpy(title[all_graphs]+49,"\0\0\0",3);
	}
      }
    }
    poi  = Archive_Position - All_Points[all_graphs] + 1;
    st = (poi<0)?0:poi;
    P[all_graphs]  = 0;
    st = Archive_Position + 1;
    st = (st<All_Points[all_graphs])?st:0;
    if( st >= 0 )
    {
      memcpy(c5->key,c2->dat.buf,4);
      memcpy(c5->key+4,(unsigned char *)&st,2);
      c5->action(B_GET_EQ);                          //  starting to collect data
      st = c5 ->st;
      while(!st &&(!memcmp(c5->key,Kod[all_graphs],4)) //data for plotting the graph
	       &&(P[ all_graphs ] < All_Points[ all_graphs ]))
      {
	y_g[all_graphs][P[all_graphs]]  = c5->dat.var.cov;
	x_g[all_graphs][P[all_graphs]]  = c5->dat.var.c_time;
	if(P[all_graphs]==0) time_min[all_graphs]=x_g[all_graphs][0];
	else
	if (x_g[all_graphs][P[all_graphs]] < x_g[all_graphs][P[all_graphs]-1])
	{
	  time_min[all_graphs]=(long)1;
	}
	++P[all_graphs];
	c5->action(B_GETNEXT);
	st = c5->st;
      }
    }

    if(P[all_graphs]<All_Points[all_graphs] && Archive_Position>=0)
    {
      st=All_Points[all_graphs]+poi;
      st=0;
      memcpy(c5->key,c2->dat.buf,4);
      memcpy(c5->key+4,(unsigned  char *)&st,2);
      c5->action(B_GET_EQ);
      st = c5->st;
      while((!st) && (!memcmp(c5->key,Kod[all_graphs],4))
		  && (P[all_graphs]<All_Points[all_graphs]))
      {
	y_g[all_graphs][P[all_graphs]] = c5->dat.var.cov;
	x_g[all_graphs][P[all_graphs]] = c5->dat.var.c_time;
	if(P[all_graphs]==0) time_min[all_graphs]=x_g[all_graphs][0];
	else
	if(x_g[all_graphs][P[all_graphs]] < x_g[all_graphs][P[all_graphs]-1])
	{
	 time_min[all_graphs]=(long)1;
	}
	++P[all_graphs];
	if(!memcmp(c5->key+4,(unsigned char *)&Archive_Position,2)) break;
	c5->action(B_GETNEXT);
	st = c5->st;
      }
    }
    time_max[all_graphs]=x_g[all_graphs][P[all_graphs]-1];
    g6->action(B_GETNEXT);
    st = g6->st;
    ++all_graphs;
   }
  //_ _____ ____ ___ _ Actual drawing of the graphs__ ___ _____ ______
  all_graphs=(all_graphs>4)?4:all_graphs;
  graphicsStart();   // restoring palette from drawing slide where palette was changed (SEE!)
  for(ig=0; ig<all_graphs; ig++)
  {
    if(time_min[ig]== 1L)
    {
      setcolor(LIGHTGREEN);
      circle( 7,7,7);
      setcolor(LIGHTMAGENTA);
      line(7,7,9,9);
      line(7,7,4,10);
      for(st=0;  st<P[ig];st++)
      for(j=st+1;j<P[ig] ;j++)
      if(x_g[ig][st]>x_g[ig][j])
      {
	c_time=x_g[ig][st];
	s_yg=y_g[ig][st];
	x_g[ig][st]=x_g[ig][j];
	y_g[ig][st]=y_g[ig][j];
	x_g[ig][j]=c_time;
	y_g[ig][j]=s_yg;
      }
      time_min[ig]=x_g[ig][0];
      time_max[ig]=x_g[ig][P[ig]-1];
    }
  }

  for(ig=0; ig<all_graphs; ig++)
  {
    if(P[ig]>1)
    {
      switch(all_graphs)
      {
		      //cooord. for 1 Gr. on the screen
	case 1:
		TRect rect0(7,15,220,180);
		Gr[0] = new TGrafic(rect0, title[0],y_min[0],y_max[0],7,15,220,180,P[0],y_g[0],x_g[0]);
		break;

	case 2:       //cooord. for 2 Gr. on the screen
		switch(ig)
		{
		  case 0:    /// 1th
		      TRect rect0(5,15,225,80);
		      Gr[0] = new TGrafic(rect0, title[0],y_min[0],y_max[0],5,15,225,80,P[0],y_g[0],x_g[0]);
		      break;
		  case 1: //2th
		      TRect rect1(5,110,225,180);
		      Gr[1] = new TGrafic(rect1,title[1],y_min[1],y_max[1],5,110,225,180,P[1],y_g[1],x_g[1]);
		      break;
		}
		break;

	case 3: // 3 Gr on the screen
	       switch(ig)
	       {
		  case 0:
			  TRect rect0(5,15,105,80);
			  Gr[0] = new TGrafic(rect0,title[0],y_min[0],y_max[0],5,15,105,80,P[0],y_g[0],x_g[0]);
			  break;

		  case 1:
			  TRect rect1(125,15,225,80);
			  Gr[1] = new TGrafic(rect1, title[1],y_min[1],y_max[1],125,15,225,80,P[1],y_g[1],x_g[1]);
			  break;
		  case 2:
			  TRect rect2(5,110,225,180);
			  Gr[2] = new TGrafic(rect2,title[2],y_min[2],y_max[2],5,110,225,180,P[2],y_g[2],x_g[2]);
			  break;
	       }
	       break;

		// 3 Gr on the screen
	case 4: switch(ig)
		{
		  case 0:
			  TRect rect0(5,15,105,80);
			  Gr[0] = new TGrafic(rect0, title[0],y_min[0],y_max[0],5,15,105,80,P[0],y_g[0],x_g[0]);
			  break;

		  case 1:
			  TRect rect1(120,15,225,80);
			  Gr[1] = new TGrafic(rect1, title[1],y_min[1],y_max[1],120,15,225,80,P[1],y_g[1],x_g[1]);
			  break;
		  case 2:
			  TRect rect2(5,110,105,180);
			  Gr[2] = new TGrafic(rect2, title[2],y_min[2],y_max[2],5,110,105,180,P[2],y_g[2],x_g[2]);
			  break;

		  case 3:
			  TRect rect3(125,110,225,180);
			  Gr[3] = new TGrafic(rect3, title[3],y_min[3],y_max[3],125,110,225,180,P[3],y_g[3],x_g[3]);
			  break;

		}
		break;

      }//switch
    }//if
  }//for
  for(ig=0; ig < all_graphs;ig++)
  {
    Gr[ig]->draw();
  }
}



void TAsodu::Init_Diagrams(void)
{
  int st;
  memcpy(g11->key,(unsigned char *)&Active_Slide,2);
  Active_Diagrams=0;
  g11->action(B_GET_EQ);
  st = g11->st;
  while(!st && !memcmp(g11->key,(unsigned char *)&Active_Slide,2))
  {
	 s_d[Active_Diagrams].x0 = g11->dat.var.x_d0;
	 s_d[Active_Diagrams].y0 = g11->dat.var.y_d0;
	 s_d[Active_Diagrams].x2 = g11->dat.var.x_d2;
	 s_d[Active_Diagrams].y2 = g11->dat.var.y_d2;
	 memcpy( s_d[Active_Diagrams].Kod , g11->dat.buf+2,4);

	 s_d[Active_Diagrams].Type = g11->dat.var.type;
	 s_d[Active_Diagrams].Pre_Meaning = 0.;
	 s_d[Active_Diagrams].colour = 0;
	 s_d[Active_Diagrams].y_num = -1;
	 s_d[Active_Diagrams].x_num = s_d[Active_Diagrams].x0+4;
	 s_d[Active_Diagrams].colour =g11->dat.var.col_diag;
	 s_d[Active_Diagrams].R_Meaning=(*(g11->dat.buf+17) > (unsigned char)15) ? -1.:0;
	 Active_Diagrams++;
	 g11->action(B_GETNEXT);
	 st = g11->st;
  }
  Get_Current_Diagrams();
  return;
}            // init_diagrams



void TAsodu :: Get_Current_Diagrams(void)
{
  int i, st;
  for(i=0; i<Active_Diagrams; i++)
  {
    if(s_d[i].Type=='a')
    {
      memcpy(c2->key,s_d[i].Kod,4);
      c2->action(B_GET_EQ);
      st =c2 -> st;
      if(!st)
      {
	s_d[i].Meaning = c2->dat.var.chear_acp;
	if(s_d[i].R_Meaning >= 0.)
	s_d[i].R_Meaning = c2->dat.var.cov;
      }
      else
     {
       s_d[i].Meaning=s_d[i].R_Meaning=0.;
     }
   }
 }
 return;
}

void TAsodu::Show_Slides(void)
{
   slide(File_Name[vz-1]);
   Active_Slide=Sld_Code[vz-1];
   Init_Diagrams();
   flSlide = True;
   Modify_Slide();
}

void TAsodu::mnemoMnu(void)
{
  int id = 0;
  TStringCollection *txt = new TStringCollection( 20 , 1 );
  g4->action(B_GETLOWEST);
  while (!g4->st)
  {/// dynamic list initialization
	txt->atInsert(id,newStr( g4->dat.var.sld_name) );
	g4->action(B_GETNEXT);
	id++;
  }
  TDialog *td = new TDialog( TRect( 11, 1, 41, 16 ), NULL );
  if (!td) return ;

  TColoredText* m_h =new TColoredText(TRect(2,0,28,1), "\003Список мнемосхем", 0x1C);
  m_h -> eventMask = 0x0000;
  td -> insert(m_h);

  TScrollBar *sb = new TScrollBar( TRect( 24, 1, 25, 12 ) );
  td -> insert( sb );

  TListBox *c = new TListBox( TRect( 3, 1, 24, 12 ), 1, sb);
  c->newList( txt );
  td -> insert( c );

  td -> insert( new TButton( TRect( 10, 12, 17, 14 ), "~O~K", cmOK,  bfDefault ) );
  td -> selectNext(False);
  if ( validView(td) )
  {
    if ( deskTop->execView( td ) == cmCancel )
    {
      vz = -1;
      destroy(txt);
      destroy( td );
      return ;
    }
    else
    {
      vz =(c->focused + 1);
      destroy(txt);
      destroy( td );
      return ;
    }
  }
}


void TAsodu::currentMnu(void)
{
  int id = 0;
  TStringCollection *txt = new TStringCollection( 6 , 1 );
  d07 -> action(B_GETLOWEST);
  while (!d07 -> st)
  {                 ////// dynamic list initialization //////
    if (d07->dat.var.p_kod[0] == 0)
    {
      txt -> atInsert(id,newStr( d07->dat.var.p_name) );
      id++;
    }
    d07 -> action(B_GETNEXT);
  }
  TDialog *td = new TDialog( TRect( 11, 1, 41, 16 ), NULL );
  if (!td) return ;
  TColoredText* m_h =new TColoredText(TRect(2,0,28,1), "\003Список текущих", 0x1C);
  m_h -> eventMask = 0x0000;
  td -> insert(m_h);
  TScrollBar *sb = new TScrollBar( TRect( 24, 1, 25, 12 ) );
  td -> insert( sb );
  TListBox *c = new TListBox( TRect( 3, 1, 24, 12 ), 1, sb);
  c->newList( txt );
  td -> insert( c );
  td -> insert( new TButton( TRect( 10, 12, 17, 14 ), "~O~K", cmOK,  bfDefault ) );
  td -> selectNext(False);
  if ( validView(td) )
  {
    if ( deskTop->execView( td ) == cmCancel )
    {
      vz = -1;
      destroy(txt);
      destroy( td );
      return ;
    }
    else
    {
      id = 0;
      vz =( c->focused );
      destroy(txt);
      destroy( td );
      return ;
    }
  }
}


