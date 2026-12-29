#ifndef AS_BTR_H
  #define AS_BTR_H
  #pragma option -Vo-
  #if defined( __BCOPT__ )
   #pragma option -po-
  #endif
#include"mscbfdsk.h"
//c2.btr-текущие значения наблюдаемых аналоговых параметров
//( аналог  в ТЗ есть VS01c02 - частично)
class  Tc2
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[4];
  union
  {
	unsigned char buf[24];
	struct
	{
	  unsigned char  otdel_n;
	  unsigned char  agreg_n;
	  unsigned int   otchet_var_n;
	  float cov;  //Текущее значение
	  long  c_t ; //текущее время в секундах
	  unsigned char  flags; // Koнтрольный байт
	  int   c_count; //текущий счетчик обработки
	  int   cn_ar_c; //текущий счетчик архивирования
	  int   init_arch; //текущий счетчик обработки
	  unsigned char  c_pos;     //  текущая   позиция в арх файле
	  float chear_acp; // Показания для диаграмммы
	}var;
  } dat;

public:
  Tc2(unsigned char *v_drive);//constructor;
  void  open(void);
  void action(int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};

//______________________________________________________________________
// с3.btr-дискретныя
class       Tc3
{
public:
  unsigned char pos[128];
  unsigned char key[4];
  int st;
  unsigned char name[15] ;
  int  len;
  union
  {
	unsigned char buf[9];
	struct
	{
	  unsigned char  otdel_n;
	  unsigned char  agreg_n;
	  unsigned int   otchet_var_n;
	  unsigned char  c_cur;//Текущее значение
	  long  c_time; //текущее время в секундах
	} var;
  } dat;
public:
  Tc3(unsigned char* v_drive);
  void  open(void) ;
  void action(int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};







//_____________________________________________________________________
//с4.btr-вспомогательный   - отчетные переменные ;
class    Tc4
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[4];
  union
  {
	unsigned char buf[23];
	struct
	{
	  unsigned char  otdel_n;  // koд агрег линии отделения
	  unsigned char  agreg_n;  //код агр апп блока
	  unsigned int   otchet_var_n;
	  float cov;     // текущее ея значение
	  long  c_t ;     //текущ  время в сек
	  unsigned char  flags;    //Контрольный байт
	  int   c_count;  //Текушмй счетчик обработки
	  int   cn_ar_c;  // Текушмй счетчик  архивирования
	  long  average_n; //Кол-во усредняемых значений
	  int   c_pos;     //Teкущая поз  в арх  файле
	}var;
  } dat;
public:
  Tc4(unsigned char* v_drive);
  void  open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};




//_____________________________________________________________________
// с5.btr-архив текущих значений аналоговых параметров
//	      (хранятся истории изменения значений с момента начала
//       наблюдения, но не более количества точек, указанных для каждого
//	       из архивируемых параметров при настройке)

class    Tc5
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[6];
  union
  {
	unsigned char buf[15];
	struct
	{
	  unsigned char  otdel_n; //  кoд агрег линии отделения
	  unsigned char  agreg_n;  // код агр апп блока
	  unsigned int   otchet_var_n;
	  float cov ;    //    текущее ея значение
	  long  c_time;   //  текущ время в сек
	  unsigned char  flags;  //  Контрольный байт
	  int   c_pos;  //    Teкущая поз в арх файле
	}var;
  } dat;

public:
  Tc5(unsigned char* v_drive);
  void  open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};





//____________________________________________________________________
//с6.btr-значения отчетных параметров (ТЗ не соотв)
//       (фиксируются для каждой закончившейся смены и хранятся не более
//	указанного при настройке количества дней)
//	Отчетным параметром является,например, расход чего-либо за смену.

class    Tc6
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[8];
  union
  {
	unsigned char buf[12];
	struct
	{
	  unsigned char  year;
	  unsigned char  month;
	  unsigned char  day;
	  unsigned char  smena_n;
	  unsigned char  otdel_n;
	  unsigned char  agreg_n;
	  int   var_n;
	  float cov;   //Отчетный параметр
	}var;
  } dat;
public:
  Tc6(unsigned char* v_drive);
  void  open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};




//____________________________________________________________________


//D03.btr   словарь цехов, линий ;
class    Td03
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[1];
  union
  {
	unsigned char buf[13];
	struct
	{
	  unsigned char  cod;  //code
	  unsigned char  name[11]; // name
	}var;
  } dat;

public:
  Td03(unsigned char* v_drive);
  void  open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};



//____________________________________________________________________


//D04.btr   словарь агрегатов       ,  аппаратов ;
class    Td04
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[2];
  union
  {
	unsigned char buf[19];
	struct
	{
	  unsigned char  cod;
	  unsigned char  comm;
	  unsigned char  name[16];
	}var;
  } dat;
public:
  Td04(unsigned char* v_drive);
  void open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};




//____________________________________________________________________

//D05.btr   словарь аналоговых переменных
class    Td05
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[2];
  union
  {
	unsigned char buf[24];
	struct
	{
	  unsigned char  nol;
	  unsigned char  cod;
	  unsigned char  name[21];
	}var;
  } dat;

public:
  Td05(unsigned char* v_drive);
  void open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};



//____________________________________________________________________
//D06.btr   словарь discret    переменных
class    Td06
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[2];
  union
  {
	unsigned char buf[24];
	struct
	{
	  unsigned char  nol;
	  unsigned char  cod;
	  unsigned char  name[21];
	}var;
  } dat;
public:
  Td06(unsigned char* v_drive);
  void open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};




//____________________________________________________________________

//D07.btr  Lсловарь панелей    переменных
class    Td07
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[2];
  union
  {
    unsigned char buf[19];
    struct
    {
/*0*/ unsigned char  p_kod[2];//##
/*2*/ unsigned char  p_name[16];//
    }var;
  } dat;
public:
  Td07(unsigned char* v_drive);
  void open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};



//____________________________________________________________________

//g1.btr-настроечный файл(часы начала/окончания смен, частоты выпол-
//      нения различных действий программы по обработке и отображению
//      информации)

class    Tg1
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[1];
  union
  {
    unsigned char buf[104];
    struct
    {
      int  days;
      int  shifts;
      int  s_b_m[5];
      int  s_t_m[5];
      int  h_b[5]; //hour_begin
      int  m_b[5];
      int  h_t[5];
      int  m_t[5];//minute_termiinate
      int  integr;//Интегрированиe/усреднениe;
      int  arch  ;//Архивированиe
      int  curr  ;//Отображениe текущих значений
      int  mnemo ;//Отображения мнемосхем
      int  graf  ; //Отображения графиков
      int  a_r_copy;//Создания резервной копии БД;
      int  navigate;// опрос АЦП
      int  report_drive_n;//#дисковода для рапорта
      char flSave[6];
      int  RESERVED[6];
    }var;
  } dat;
public:
  Tg1(unsigned char* v_drive);
  void open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};

//____________________________________________________________________
//G4_BTR(аналогов в ТЗ нет)
//       g4.btr-список имеющихся мнемосхем

class    Tg4
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[2];
  union
  {
	unsigned char buf[31];
	struct
	{
	  unsigned char sld_name[20];
	  unsigned char file_name[8];
	  int color;
	  int back_gr;
	}var;
  } dat;
public:
  Tg4(unsigned char* v_drive);
  void open(void);
  void action (int operation,int k_num = 0)
  {
	st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};





//____________________________________________________________________

//G6_BTR ( аналог в ТЗ - VS01G06 (но там длина 9 bytes, а здесь 8)
//g6.btr-состав панелей текущих значений аналоговых параметров
//(какие параметры отображаются на каждой из определенных	панелей)

class    Tg6
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[2];
  union
  {
	unsigned char buf[8];
	struct
	{
	  unsigned int   panel_cod;//  кoд панели <=127 текущая >127 тренд
	  unsigned char  otdel_n;  //  кoд агрег линии отделения
	  unsigned char  agreg_n;  //  код агр апп блока
	  unsigned int   chan;     //  код  переменной
	  unsigned char  all_nums; //  всего знаков
	  unsigned char  dec_nums; //  после запятой
	}var;
  } dat;
public:
  Tg6(unsigned char* v_drive);
  void open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};

//____________________________________________________________________
//g7.btr-данные о подключенных коммутаторах( полный аналог в ТЗ - VS01G07)

class    Tg7
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[2];
  union
  {
	unsigned char buf[5];
	struct
	{
	  unsigned char port;
	  unsigned char comm;
	  unsigned char on_off;
	  int  tries;
	}var;
  } dat;
public:
  Tg7(unsigned char* v_drive);
  void open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};










//____________________________________________________________________

//g8.btr-паспорта аналоговых параметров (частичный аналог в ТЗ - VS01G08)

class    Tg8
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[4];
  union
  {
	unsigned char buf[98];
	struct
	{
	  unsigned char otdel_n; // ...
	  unsigned char agreg_n; //...
	  unsigned char on_off;  //признак вкл/выкл..
	  unsigned char tries;   //число попыток чтения.

	  unsigned char port;    // # порта..
	  unsigned char comm;   // # коммутатора.
	  unsigned char chan;   // # канала
	  unsigned char flags;  //  признак обработки по битам
	  float lbc;   //  нижняя  гр достоверности
	  float hbc;   //  верхняя гр достоверности
	  float lrb;   //  нижняя  регламентная гр
	  float hrb;   //  верхняя регламентная гр
	  float lsb;   //  нижняя  гр скорости
	  float hsb;   //  верхняя гр скорости
	  float lbk;   //  нижняя  гр кодовой шкалы
	  float hbk;   //  верхняяя гр кодовой шкалы
	  float hbe;  //   верхняяя шкалы датчика
	  float lbe;  //   нижняя шкалы датчика
	  float bkb;   //  koeff B scale
	  float bkc;   //  koeff C scale
	  float bkd;   //  koeff D scale
	  float bke;   //  koeff E scale
	  float cr_t;  //  координаты давления для коррекции
	  float cr_p;  //  коэффициент в формуле коррекции
	  float acor;  //  коэффициент в формуле коррекции
	  float bcor;  //  коэффициент в формуле коррекции
	  float ccor;  //  коэффициент в формуле коррекции
	  float dcor;  //  коэффициент в формуле коррекции
	  float k_ftr; //  коэффициент  фильтрации
	  int count_max;      // кратность  архивирования
	  int archive_max;    // период  арх.
	  int archive_depth;  // gлубина  архивирования
	}var;
  } dat;
public:
  Tg8(unsigned char* v_drive);
  void open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};










//____________________________________________________________________

//g10.btr-вспомогательный(полный аналог в ТЗ - VS01G10)

class    Tg10
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[4];
  union
  {
	unsigned char buf[23];
	struct
	{
	  unsigned char  otdel_n;
	  unsigned char  agreg_n;
	  unsigned int   otchet_var_n;
	  unsigned char  base_otdel_n;
	  unsigned char  base_agreg_n;
	  int   analog_var_n;
	  int   count_obr;
	  unsigned char  flags;
	  float lrb;
	  float hrb;
	  int   count_arc;
	  int   depth_arc;
	}var;
  } dat;
public:
  Tg10(unsigned char* v_drive);
  void open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};





//____________________________________________________________________
//g11.btr-содержит сведения об отображаемых на мнемосхемах параметрах
//(столбиковые диаграммы)



class    Tg11
{
public:
  int st;
  unsigned char name[15] ;
  unsigned char pos[128];
  int  len;
  unsigned char key[2];
  union
  {
	unsigned char buf[22];
	struct
	{
/*0*/     int  bckg_color;  //цвет фона для слайда
/*2 */    unsigned char  port;
/*3 */	  unsigned char  comm;
/*4 */	  unsigned char  chan;
/*5 */	  unsigned char  sign; // flags??
/*6*/     unsigned char  type;
/*7 */	  int   x_d0;      // left-low point diagr
/*9 */	  int   y_d0;      //
/*11*/	  int   x_d2;      //  right -high point diagr
/*13*/	  int   y_d2;      //
/*15*/	  int   col_diag;
/*17*/	  unsigned char  r_meaning;
	}var;
  } dat;
public:
  Tg11(unsigned char* v_drive);
  void open(void);
  void action (int operation,int k_num = 0)
  {
    st = BTRV(operation,pos,dat.buf,&len,key,k_num);
  }
};

#endif
