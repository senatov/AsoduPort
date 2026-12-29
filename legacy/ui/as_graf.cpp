 #define Uses_TEvent
#define Uses_TObject
#define Uses_TPoint
#define Uses_TRec
#define Uses_TCollection
#define Uses_TGraf
#include <tv.h>

#include <stdio.h>
#include <alloc.h>
#include <math.h>
#include <graphics.h>
#include <conio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <string.h>
#include <dir.h>

#include "beta.h"

//   lc,lr,rc,rr - гpаницы области вычеpчивания в пикселях
//    x_i, y_i,x_t, y_t  - гpаницы области вычеpчивания в см экрана
//   ct  - количество точек
//   title  - имя графика выводим сигнал
//   psy   - позиция по y в пикселях
//   smin,smax  -  минимум и максим сигнала
//   y     - позиция по у в мм



TGrafic::TGrafic( TRect &rect ,uchar name[80],
	 float min, float max,
	 float x_i, float y_i,
	 float x_t, float y_t,
	 int mx,float* sig=NULL , long *tim = NULL):
    TView(rect)
{
  int font = installuserfont("RLIT.CHR");
  settextstyle(font, HORIZ_DIR,4);
  time(&t);
  ct = base_ct = mx ;
  mx_points = base_ct * 1.5;
  len = x_t - x_i;
  smin = min;
  smax = max;
  if (sig == NULL && t==NULL){return;}
  else
  {
    for(i=0; i< base_ct;i++)
    {
      points[i].t =tim[i];
      points[i].s =sig[i];
    }
  }
  strcpy(title,name);
  // пеpеходим в выводе от точек  к милиметpам
  msx =(float)getmaxx() / 245.;
  msy =(float)getmaxy() / 190.;
  lc = (int)(x_i * msx);// опpеделяем гpаницы поля в пикселях
  lr = (int)(y_i * msy);
  rc = (int)(x_t * msx);
  rr = (int)(y_t * msy);
  moveto(lc,rr);
  lns = EGA_LIGHTGREEN;
  restore();
}
//////////////////////////////////
inline void TGrafic::emulate(long arg)//reserved for to use next time
{return;}

void TGrafic::set_array(void)
{return;}

void TGrafic::handleEvent(TEvent& event)
{return;}

///////////////////////////////////////



void TGrafic::gr_bar(void)
{
   setcolor(WHITE);
   setfillstyle(HATCH_FILL,EGA_BLUE);
   bar3d(lc, lr, rc, rr,1,1);
   setTitle();
   return;
}

uchar* TGrafic::hack_t(uchar* date )
{
   memcpy(curTime, date+11,9);// Extract time
   curTime[8] = '\0';
   return curTime;
}


void TGrafic::setTitle()
{
// выводим название&&текущие значения сигналов
  setfillstyle(1,EGA_WHITE);
  settextjustify(LEFT_TEXT,BOTTOM_TEXT);
  bar(lc+2,lr-21,rc+3,lr-11);//название
  setcolor(BLUE);
  outtextxy(lc+2,lr-13,title);
  refresh_curr();
}


void TGrafic::restore(void)
{
  curr = 0;
  int x_parts;
  if (len < 30)
  {
    x_parts = 1;
  }

  if (len < 40)
  {
    x_parts = 2;
  }
  if (len > 80)
  {
    x_parts = 5;
  }
  if (len > 100)
  {
    x_parts = 7;
  }
  if (len > 170)
  {
    x_parts = 10;
  }
  else x_parts = 3;
  end_t =(time_t)(1.5 * (points[ct-1].t - points[0].t));
  //конечное время на графике
  end_t +=points[0].t;
  gr_bar();
  // создаем массив сетки, чеpез шаг - стpоим и надписываем сетку
  setfillstyle(SOLID_FILL,BLACK);// ось abciss
  setcolor(BLACK);
  bar(lc-17,rr+1,rc+32,rr+17);
  stp_t =( 1.5 * (points[ct-1].t - points[0].t ))/x_parts;//запас в +1/3
  setcolor(WHITE);
  curr = 0;
  strcpy( buff,hack_t(ctime(&points[0].t)));
  outtextxy(lc - 14, rr + 8, buff);
  strcpy( buff,hack_t(ctime(&end_t)));
  outtextxy(rc - 14 , rr + 8, buff);
  j = 1.5 * (rc - lc) / x_parts;
  //надписи по оси абцисс
  setcolor(EGA_LIGHTGREEN);
  for (i = lc, xs = points[0].t + stp_t; ; )
  {
    setcolor(EGA_LIGHTCYAN);
    i += (rc-lc) / x_parts + (j > 0);
    if (i >= rc) break;

    line(i,lr,i,rr);
    strcpy(buff,hack_t(ctime(&xs)) );
    outtextxy(i - 14 , rr + 8, buff);
    j--;
    xs += stp_t;
  }
  // а теперь по оси ординат
  stp_s =( smax - smin) / 5;
  setcolor(EGA_LIGHTGREEN);
  sprintf(buff,"%.2f",smin);
  outtextxy( rc + 12,rr - 8,buff);
  sprintf(buff, "%.2f", smax);
  outtextxy(rc + 12, lr - 8, buff);
  setcolor(lns);
  j=(rr - lr) % 5;
  for (i=lr, ys = smin + stp_s * 4; ; )
  {
    i += (rr-lr) / 5 + (j > 0);
    if (i >= rr) break;
    line(lc,i,rc,i);
    setcolor(lns);
    sprintf(buff, "%.2f", ys);
    outtextxy(rc + 12,i - 8,buff);
    setcolor(lns);
    ys -= stp_s;
  }
}


void TGrafic::draw(void)
{
  int j;
  curr = 0;
  posx = oldx = lc;
  posy = oldy = rr;
  setlinestyle(0,0,1);// стpоим гpафик
  setcolor(EGA_WHITE);
  x_s =(float)((rc-lc)/(1.5 * (points[ct-1].t - points[0].t))) ;
  ys  =(float)( (rr-lr) / (fabs(smax) - smin) );
  for(j=0; j < ct-1; j++)
  {
    curr = j;
    refresh_curr();
    if (points[j].t != 0L)
    {
      posx = (int)((points[j].t - points[0].t) * x_s + lc );
      if (posx < oldx) posx = oldx ;
      if (posx < lc) posx = lc;
      if (posx > rc ) posx = rc;
      if(points[j].s > smax)///проверка на выход за пределы
      {
	setcolor(EGA_LIGHTRED);
	line(oldx,oldy,posx, lr);
	setcolor(EGA_YELLOW);
	oldx = posx; oldy = lr;
	setfillstyle(1,EGA_CYAN);
	refresh_curr();
	return;
      }
      if (points[j].s < smin)
      {
	setcolor(EGA_LIGHTRED);
	line(oldx,oldy,posx, rr);
	setcolor(EGA_YELLOW);
	oldx = posx; oldy = rr;
	setfillstyle(1,EGA_CYAN);
	refresh_curr();
	return;
      }
       //в нормальных случаях
      posy =(int)( rr -(points[j].s -smin)*ys );
      if (posy < lr) posy = lr;
      if (posy > rr) posy = rr ;
      if (j == 0 )
      {
	moveto(posx, posy);
	oldx = posx; oldy = posy;
      }
      else
      {
	setcolor(EGA_YELLOW);
	line(posx, posy,oldx,oldy);
	oldx = posx; oldy = posy;
	setfillstyle(1,EGA_CYAN);
	refresh_curr();
      }
    }
  }//for
  setfillstyle(1,EGA_CYAN);
  refresh_curr();
}

void TGrafic::redraw(void)
{
  curr= mx_points-ct;
  curr-=1;
  for(i=0; i<(ct-1); i++)
  {
    if ( (i+curr) < (mx_points-1) )
    {
      points[i] = points[i+curr];
    }
    else
    {
      printf("ЧОТО НЕ ТО............\n");
    }
  }
  curr = 0;
  restore();
  draw();
}



void TGrafic::refresh_curr(void)
{
  setfillstyle(1,EGA_BROWN);
  setcolor(EGA_WHITE);
  settextjustify(CENTER_TEXT,BOTTOM_TEXT);
  bar(lc+7,lr-9,lc-20+(rc/2-lc/2),lr-2); // current
  sprintf(buff,"%.2f",points[curr].s);
  outtextxy(lc+24,lr-2,buff);
  setfillstyle(1,EGA_CYAN);

  setcolor(YELLOW);
  bar(lc+(rc/2-lc/2)+20,lr-9,rc-8,lr-2); // TIME
  strcpy(buff,hack_t(ctime(&points[curr].t)) );
  outtextxy(rc-(rc-lc)/6,lr-2,buff);
  settextjustify(LEFT_TEXT,TOP_TEXT);
  setcolor(WHITE);
}

void TGrafic::update(p new_point)
{
  curr++;
  time(&t);
  points[curr] = new_point;
  if( (points[curr].t > t) ||
      (points[curr].t <= 5000000) ||
      (points[curr].s > 10*smax) || //if(^&#!&@ как Троцкий)
       (points[curr].s < smin-11*smin) )
  {
    points[curr].s = points[curr - 1].s;
    points[curr].t = points[curr - 1].t + 1;//оставим как есть
  }
  refresh_curr();
  posx =(int)((points[curr].t - points[0].t) * x_s + lc );
  if (posx < oldx) posx = oldx ;

  if (posx < lc ) posx = oldx;

  if (posx > rc ) posx = rc;

  if( (curr > mx_points-1) )
  {
    redraw();
    return;
  }

  if (points[curr].s > smax)///проверка на выход за пределы
  {
    setcolor(EGA_LIGHTRED);
    posy = lr;
    setcolor(EGA_LIGHTRED);
    line(oldx,oldy,posx,lr);
    setcolor(EGA_YELLOW);
    oldx = posx;oldy = lr;
    return;
  }

  if (points[curr].s < smin)
  {
    setcolor(EGA_LIGHTRED);
    line(oldx,oldy,posx,rr);
    oldx = posx; oldy = rr;
    return;
  }
   //в нормальных случаях
  posy =(int)(rr - (points[curr].s - smin) * ys );
  if (posy < lr) posy = lr;
  if (posy > rr) posy = rr ;
  setcolor(EGA_YELLOW);
  line(oldx,oldy,posx,posy);
  oldx = posx;  oldy = posy;
  return;
}
