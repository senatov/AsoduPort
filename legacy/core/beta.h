/*
  К программе необходим компилятор Вorland С++& Tasm версий 3.1 или выше
  также Turbo Vision 1.0 или выше -  модел Large , оптимизация по скорости
  с выключенной jump optimization. Для отладки под TD286 используйте
  QEMM что даст вам под дебаггером, при трассировке программы около 220к
  свободной оперативной памяти.

  Сенатов Яков Владимирович для УСНТ, Москва (с) 1993-1995
  все права сохраняются за УСНТ(tm)
*/
#ifndef BETA_H
  #define BETA_H
  #pragma option -Vo-
  #if defined( __BCOPT__ )
  #pragma option -po-
  #endif

#define Uses_TApplication
#define Uses_TDialog
#define Uses_TKeys
#define Uses_TMenuBar
#define Uses_TSubMenu
#define Uses_TMenuItem
#define Uses_TStatusLine
#define Uses_TStatusItem
#define Uses_TStatusDef
#define Uses_TStaticText
#define Uses_TDeskTop
#define Uses_TMenuBox
#define Uses_TMenu
#define Uses_TWindow
#define Uses_TRect
#define Uses_TColoredText
#define Uses_MsgBox

#include <tv.h>
#include <stdio.h>
#include <time.h>

#include "gadgets.h"


extern unsigned char *virt_drive_name;//глобальное имя виртуального диска

// ASODU COMMANS
//********************************
const cmCloseGraph  = 101;
const cmInitMnemo   = 102;
const cmMsgAbout    = 103;
const cmTune        = 104;
const cmInitAddrMenu= 105;
const cmInitGrafics = 106;
const cmInitCurrent = 107;
const cmNotAllowed  = 108;
const cmReport      = 109;
//*********************************

struct report
{
  long year_b_v;   //TInputLong
  long mon_b_v;   //TInputLong
  long day_b_v;   //TInputLong
  long shift_b_v;   //TInputLong
};

struct Panel
{
  uchar Depart[11];
  uchar Block[16];
  uchar Variable[21];
  uchar Format[6];
  float Meaning;
  int  line;
  int  col;
  unsigned char Key[4];
};


struct Slide_Diag
{
  int x0;
  int x2;
  int y0;
  int y2;
  int x_num;
  int y_num;
  int colour;
  float Meaning;
  float Pre_Meaning;
  float R_Meaning;
  float R_Pre_Meaning;
  unsigned char Kod[4];
  unsigned char Type;
} ;

struct Pass
{
  unsigned char Port;
  unsigned char Comm;
  unsigned char Chan;
  unsigned char Sign;
  float lbc;
  float hbc;
  float lrb;
  float hrb;
  float lsb;
  float hsb;
  float lbk;
  float hbk;
  float hbe;
  float lbe;
  float bkb;
  float bkc;
  float bkd;
  float bke;
  float cr_t;
  float cr_p;
  float acor;
  float bcor;
  float ccor;
  float dcor;
  float k_ftr;
  int Count_Mx;
  int  Archive_Max;
  int  Archive_Depth;
} ;



class TGrafic;
class TAsodu;

//   lc,lr,rc,rr - гpаницы области вычеpчивания в пикселях
//    x_i, y_i,x_t, y_t  - гpаницы области вычеpчивания в mm экрана
//   ct  - количество точек
//   title  - имя графика выводим сигнал
//   psy   - позиция по y в пикселях
//   smin,smax  -  минимум и максим сигнала
//   y     - позиция по у в мм

typedef struct//структура сигнала
{
  float s;//текущее значение ;
  time_t t;//текущее время в секундах
}p;

class TGrafic:public TView
{
protected:
  //fields
  int T ;
  int len;
  int mx_points;
  int i;
  time_t t, end_t;
  p points[450];
  uchar curTime[9];
  int lns ;
  float current;
  float ys,stp_s,stp_t;
  long  xs;
  float j;
  float x_s;
  uchar title[80];
  float smin, smax;
  int lc,lr, rc, rr;
  int posy,posx,oldx,oldy;
  float msx,msy;
  int ct,base_ct;
  int curr;//текущая точка
  uchar buff[80]; // буфер
public:
 //methods
   inline void refresh_curr(void);// освежение панелей текущих значений
   virtual void handleEvent(TEvent& event);
   inline void emulate(long arg);
   void set_array(void);
   void redraw(void);
   void update(p new_point);
   void restore(void);
   void setTitle(void);
   uchar* hack_t(uchar*);
   void draw(void);
   void gr_bar(void);
   TGrafic( TRect& ,uchar name[80],
		  float min,float max,float x_i,
		  float y_i,float x_t,float y_t,
		  int mx,float* sig , long *tim );
};




class TAsodu:public TApplication
{
protected:
    long rec_par[22];
    int i_p;
public:
    void Current(void);
    class TColoredText *curr_table[22];
public: // members-variables
  Boolean graphActive,flSlide,flGraf,flCurrents,flWait_for_Address ;//глобальные флаги
  float Y;
  p point[4];
  int e_y,s_x,Curr_X,Curr_Y;
  float ys_ym,xs_xm;
  unsigned char Attribute;
  unsigned char Slide_Cat[50];
  int all_graphs, x_screen, y_screen;
  float real_value[8];
  long time_max[4];
  long x_g[4][241];
  float y_g[4][241];
  int y_1[4][241];
  int x_1[4][241];
  int s_x_1[4][241];
  int s_y_1[4][241];
  int s_P[4];
  long time_min[4];
  int x_t[4];
  int x_i[4];
  unsigned char Kod[4][4];
  unsigned char P_Kod[2];
  int  All_Graph , vz;
  int  P[4], All_Points[4], y_t[4], y_i[4];
  float y_max[4],  y_min[4];
  long i_time, i_hour , i_min,  i_sec;
  int g_min;
  int Curr_Sm;//
  unsigned int Curr_Count[7],Max_Count[7];
  int Curr_Port, Port_Address,First_Channel,First_Comm, Filter ;
  int Tries, Shift,On_Off, Comm;
  uchar data_dir[35];
  int All_Addr ;
  float Shear_Acp;
  int Active_Slide, Active_Panel , Active_Graph ;
  int Active_Diagrams;
  int Functions_Number;
  int  Acp_Base_Address;//базовый адрес на котором сидит АЦП(для демо режима 0x0000)
  Panel pnl[22];
  Slide_Diag s_d[10];
  Pass Pass_Rec;
  FILE *Sld_File;
  uchar Rec_Type[2];
  int font;
  int m_slides;
  uchar  Var_Names[4][12];
  uchar Aggr_Names[4][16];
  uchar Deps_Names[4][11];
  uchar P_Name[16];
  uchar File_Name[11][9];
  uchar Sld_Code[11];
  uchar Sld_Name[11][21];//массив имен слайд файлов
  class TMenuB* MainMnu;//main menu
  class Tc2* c2; // об[екты БД btrieve    см as_btr.h as_btr.cpp
  class Tc3* c3; // об[екты БД btrieve
  class Tc4* c4; // об[екты БД btrieve
  class Tc5* c5; // об[екты БД btrieve
  class Tc6* c6; // об[екты БД btrieve
  class Td03* d03; // об[екты БД btrieve
  class Td04* d04; // об[екты БД btrieve
  class Td05* d05; // об[екты БД btrieve
  class Td06* d06; // об[екты БД btrieve
  class Td07* d07; // об[екты БД btrieve
  class Tg1*  g1 ; // об[екты БД btrieve
  class Tg4*  g4;  // об[екты БД btrieve
  class Tg6*  g6;  // об[екты БД btrieve
  class Tg7*  g7;  // об[екты БД btrieve
  class Tg8*  g8;  // об[екты БД btrieve
  class Tg10* g10; // об[екты БД btrieve
  class Tg11* g11; // об[екты БД btrieve
  class TMenuBox *Mnemo_Menu;
  class THeapView  *heap;//показ свободной оперативной памяти
  class TClockView *clock;// показ текущего времени
  class TDialog* AddrDialog;
  class TGrafic *Gr[4];//array of objects for trends drawing
  TCommandSet command;
  struct report ar;//internal structure for reports creations
  char t0[8],dt[8];/* для рeпорта 1) начало t0 2)конец dt*/
  char home_path[145];
public://member-methods
  TAsodu ( int argc, unsigned char *argv[] );// основной конструктор программы
  ~TAsodu();// деструктор
  virtual void idle();//основной цикл программы
  static TStatusLine *initStatusLine( TRect r );
  static TMenuBar    *initMenuBar( TRect r );
  static TDeskTop    *initDeskTop( TRect r );
  TMenuBox *mainmnu(void);// главное меню
  void navigate(void);
  void  graficsMnu(void);//выбор трендов
  void  Modify_Graph(void);//
  void  Show_Graphics(void);//показ трендов
  void  reservate(void);//перенос бд обратно с вирт диска
  void  check_and_move(void);//перенос бд на вирт диск
  void  open_data_files(void);//открытие и инициализация об[ектов баз данных
  void  handleEvent(TEvent& event);
  void  init_DB(char rej);
  void  tune(void);//настройка очередей заданий
  void  Poll(void);
  void  Init_Comm(void);
  int   Form_Current_Value(int Tries,int Shift);
  void  Integrate(void);
  int   Archive(void);
  int   getshift(unsigned char *, unsigned char *);
  float Obtain_Signal(int ,int ,int ,int );
  int   Archivate_Current_Variable(void);
  int   Archivate_Report(void);
  void  tune_ACP(void);//настройка очередей
  void  Modify_Panel(void);
  // графические рутины
  void TAsodu::Draw_Block(int,int,int,int,int,int);
  void Init_Diagrams(void);
  void Get_Current_Diagrams(void);
  void Get_Schemes(void);
  void Modify_Slide(void);//модификация показаний на мнемосхемах
  void Show_Slides(void);// показ мнемосхем
  void graphicsStop(void);// выкл гр режима возврат в норм состояние применяется только во взаимодействии с другими функ
  void graphicsStart(void);//инициализация гр режима и соотв флагов
  inline void Line(int ,int,int ,int ,int);
  int   slide(unsigned char *);//рисует из *.sld
  void  Draw_Line(void);
  void  Fill_Region(void);
  inline int Fill_Quatre(int x[],int y[],int c);
  void Put_V_Str(unsigned char *,int ,int,int,int,int);
  void Put_G_Str(unsigned char *,int, int,int,int,int);
  void Draw_Base(int);
  void Draw_Scale(int);
  //конец гр рутин;
  void mnemoMnu(void);// выбор мнемосхем для показа
  void currentMnu(void);// выбор панелей текущих для показа
  void rep_dlg(void);// диалог для задания временного промежутка генерации рапорта
  //относится к рапорту;
  void generate_report(void);//непоср генерит рапорт пред почистив БД от "старых" записей
  void change_dir();
  int  write_report(char* );//по данному ключу к генерит строку отчета и добавляет оную в report.txt
  void TAsodu::setpath(void);
  void TAsodu::getpath(void);
};



class TMenuB:public TMenuBox
{
public:
  inline  void* return_current(void)  { return current; };
  TMenuB::TMenuB(const TRect& bounds, TMenu *aMenu, TMenuView*aParentMenu=0);
};

#endif