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
#include <graphics.h>
#include <conio.h>
#include <stdlib.h>
#include <process.h>
#include "beta.h"

void TAsodu::graphicsStart(void)
{
  suspend();
  int gdriver = DETECT, gmode, errorcode;
  setpath();
  errorcode = registerbgidriver(EGAVGA_driver);
  if (errorcode < 0)
  {
    printf("Графическая ошибка: %s\n", grapherrormsg(errorcode));
    printf("_________ПРОГРАММА НАКРЫЛАСЬ_________");
    getch();
    exit(1); /* terminate with an error code */
  }
  font = installuserfont("RLIT.CHR");
  if (font < 0)
  {
    printf("Не могу подгрузить файл RLIT.CHR  ошибка: %s\n", grapherrormsg(errorcode));
    printf("_________ПРОГРАММА НАКРЫЛАСЬ_________");
    getch();
    abort(); /* terminate with an error code */
  }
  initgraph(&gdriver, &gmode, "");
  settextstyle(font,HORIZ_DIR,4);
  y_screen = getmaxy();
  x_screen = getmaxx();
  graphActive = True;
}

void TAsodu :: graphicsStop(void)
{
  int i;
  closegraph();
  graphActive = False;
  if(flGraf)
  {
    for(i=0; i < all_graphs; i++)
    {
      delete Gr[i] ;
      Gr[i] = NULL;
    }
  }
  graphActive = flSlide=flCurrents=flGraf= False;//больше не обслуживать этих процессов в idle()
  TProgram::application -> redraw();//восстанавливаем все списки и очереди
  resume();
}



inline void TAsodu::Line(int x1,int y1,int x2,int y2,int color)
{
   setcolor(color);
   line(x1,y1,x2,y2);
}



int TAsodu::slide(unsigned char *file_name)
{
  int x_max, y_max;
  int writing_error_counter = 0;
  signed char R[60];
  Make_Name:
  if ( writing_error_counter++ > 4)
  {
	messageBox("Вы тут, что играть пришли?"
	 "Посмотрите куда эти файлы делись или спросите у начальника.Пока!.. ",
	  mfInformation | mfOKButton);
	fcloseall();
	exit(0);
  }
  if(Slide_Cat[0] != '\0')
  {
	strcpy(R,Slide_Cat);
	strcat(R,"\\");
	strcat(R,file_name);
  }
  else strcpy(R,file_name);
  strcat(R,".sld");
  if((Sld_File=fopen(R,"rb"))==NULL)
  {
	messageBox("Не могу найти нужный слайд в текущей директории."
	  "Дайте место где расположены ВСЕ слайд - файлы. ", mfError | mfOKButton);
	signed char Slide_Path[50];
	TDialog *d = new TDialog(TRect(0,0,35,8), "Путь до слайд-файлов");
	d->options |= ofCentered;
	// Buttons
	d->insert(new TButton( TRect(23,5,33,7), "Cancel", cmCancel, bfNormal) );
	d->insert(new TButton( TRect(12,5,22,7),"O~K~", cmOK, bfDefault) );
	// Input line, history list and label
	TInputLine *pathInput = new TInputLine( TRect(3,3,30,4), 68 );
	d->insert( pathInput );
	d->insert( new THistory(TRect(30,3,33,4), pathInput, 0 ) );
	fexpand(Slide_Cat);
	strcpy(Slide_Path,Slide_Cat);
	d->setData(Slide_Path);
	d = (TDialog *) validView(d);
	if (d != NULL)
	{
	  if (deskTop->execView(d) == cmOK)
	  {
	    d->getData(Slide_Path);
	    if ( (strlen(Slide_Path) > 0) && (Slide_Path[strlen(Slide_Path)-1] != '\\') )
	    strcat(Slide_Path,"\\");
	    strcpy(Slide_Cat, Slide_Path);
	  }
	  destroy( d );
	  delete Slide_Path;
	}
	goto Make_Name;
  }
  else
  graphicsStart();
  setpalette(BLUE,LIGHTGREEN);
  setpalette(DARKGRAY,LIGHTGRAY);
  setpalette(DARKGRAY,LIGHTGRAY);
  setpalette(LIGHTGRAY,WHITE);
  fread(R,23,1,Sld_File);
  memcpy((signed char *)&x_max,R+19,2);
  memcpy((signed char *)&y_max,R+21,2);
  e_y=y_screen;
  s_x=0;
  ys_ym=(float)y_screen/y_max;
  xs_xm=(float)640/x_max;
  fread(R,8,1,Sld_File);
  while(!feof(Sld_File))
  {
	 fread(Rec_Type,2,1,Sld_File);
	 switch(Rec_Type[1])
	{
	  case 0xfd: Fill_Region(); break;
	  case 0xff: Attribute = Rec_Type[0];break;
	  case 0xfc: goto Exit;
	  default  : Draw_Line();break;
	}
  }
  Exit: fcloseall();
  return -1;
}


void TAsodu :: Draw_Line(void)
{
  int From_X, From_Y, To_X, To_Y;
  signed char Record[8], Rec_0;
  Rec_0=Rec_Type[0];
  switch(Rec_Type[1])
  {
	 case 0xfb: fread(Record,3,1,Sld_File);
		From_X=Rec_0+Curr_X;
		From_Y=Record[0]+Curr_Y;
		To_X=Record[1]+Curr_X;
		To_Y=Record[2]+Curr_Y;
		Curr_X=From_X;
		Curr_Y=From_Y;
		break;

	 case 0xfe: fread(Record,1,1,Sld_File);
		From_X=Curr_X;
		From_Y=Curr_Y;
		To_X=Rec_0+Curr_X;
		To_Y=Record[0]+Curr_Y;
		Curr_X=To_X;
		Curr_Y=To_Y;
		break;

	 default:   fread(Record,6,1,Sld_File);
		memcpy((char *)&From_X,Rec_Type,2);
		memcpy((char *)&From_Y,Record,2);
		memcpy((char *)&To_X,Record+2,2);
		memcpy((char *)&To_Y,Record+4,2);
		Curr_X=From_X;
		Curr_Y=From_Y;
		break;
  }
  From_Y*=ys_ym;
  To_Y*=ys_ym;
  From_X*=xs_xm;
  To_X*=xs_xm;
  Line(s_x+From_X,e_y-From_Y,s_x+To_X,e_y-To_Y,Attribute);
  return;
}




void TAsodu::Fill_Region(void)
{
  int x[11];
  int y[11];
  unsigned char c_x_y[6];
  int Vertex, j, i;
  int x0, x1, y0, y1, incr, Edge;
  fread(c_x_y,4,1,Sld_File);
  memcpy((unsigned char *)&Vertex,c_x_y,2);
  i=0;
  while(!feof(Sld_File))
  {
	fread(c_x_y,6,1,Sld_File);
	memcpy((unsigned char *)&x[i],c_x_y+2,2);
	memcpy((unsigned char *)&y[i],c_x_y+4,2);
	if(y[i]<0) break;
	y[i]*=ys_ym; x[i]*=xs_xm;
	i++;
  }
  if(i!=Vertex) return;
  j=Vertex-1;
  for(i=0; i<j; i++) Line(x[i],e_y-y[i],x[i+1],e_y-y[i+1],Attribute);
  Line(x[0],e_y-y[0],x[Vertex-1],e_y-y[Vertex-1],Attribute);
  if(Vertex==4)
  {
	if((x[0]-x[1])==(x[1]-x[2])||(y[0]-y[1])==(y[1]-y[2])) return;
	if(Fill_Quatre(x,y,Attribute)) return;
	for(i=0,Edge=-1; i<3; i++)
	if(x[i]==x[i+1]) Edge=(Edge>=0)?Edge:i;
	else
	{
	  if(y[i]!=y[i+1]) return;
	}
   if(x[0]!=x[3]&&y[0]!=y[3]) return;
   y0=y[Edge];
   y1=y[Edge+1];
   x0=x[Edge];x1=x[Edge+2];
   incr=(y0<y1)?1:-1;
   for(i=y0; i!=y1; i+=incr) Line(x0,e_y-i,x1,e_y-i,Attribute);
 }
 return;
}


int TAsodu::Fill_Quatre(int x[],int y[],int c)
{
  int dx[2], i, j1, j2, cx, cy, cx1, cx2, cy1, cy2;
  unsigned char v='0', g='0';
  float tg0, tg1;
  if(x[0] == x[1] && x[2] == x[3])
  {
	j1=3;
	j2=1;
	v='v';
  }
  else
  {
	if(x[0]==x[3]&&x[1]==x[2])
	{
	  j1=1;
	  j2=3;
	  v='v';
	}
	else
	{
	  if(y[0]==y[1]&&y[2]==y[3])
	  {
		j1=3;
		j2=1;
		g='g';
	  }
	  else if(y[0]==y[3]&&y[1]==y[2])
		   {
			 j1=1;
			 j2=3;
			 g='g';
		   }
	}
  }
  if(v=='v'&&g=='g')   return 0; //Прямоугольник !
  if(v==g)             return 1; //Не трапеция и не прямоугольник !
  dx[0]=x[0]-x[j1];
  dx[1]=x[j2]-x[2];
  tg0=(dx[0]!=0)?((float)(y[0]-y[j1])/(float)dx[0]):0;
  tg1=(dx[1]!=0)?((float)(y[j2]-y[2])/(float)dx[1]):0;
  if(v=='v')
  {
	i=(x[0]>x[j1])?-1:1;
	for(cx=x[0]; cx!=x[j1]; cx+=i)
	{
	  if(tg0!=0) cy1=(cx-x[0])*tg0+y[0];
	  else cy1=y[0];
	  if(tg1!=0) cy2=(cx-x[0])*tg1+y[j2];
	  else cy2=y[j2];
	  Line(cx,e_y-cy1,cx,e_y-cy2,c);
	}
  }
  else
  if(g=='g')
  {
	i=(y[0]>y[j1])?-1:1;
	for( cy=y[0];cy!=y[j1];cy+=i )
	{
	  if(tg0!=0) cx1=(cy-y[0])/tg0+x[0];
	  else cx1=x[0];
	  if(tg1!=0) cx2=(cy-y[0])/tg1+x[j2];
	  else cx2=x[j2];
	  Line(cx1,e_y-cy,cx2,e_y-cy,c);
	}
  }
  return 1;   //Закрашено или нет параллельных сторон
}



