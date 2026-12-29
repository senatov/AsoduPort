#ifndef AS_BTR_H
  #define AS_BTR_H
  #pragma option -Vo-
  #if defined( __BCOPT__ )
   #pragma option -po-
  #endif
#include"mscbfdsk.h"
//c2.btr-current values of monitored analog parameters
//( counterpart in the spec: VS01c02 - partial)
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
	  float cov;  //Current value
	  long  c_t ; //current time in seconds
	  unsigned char  flags; // Check byte
	  int   c_count; //current processing counter
	  int   cn_ar_c; //current archiving counter
	  int   init_arch; //current processing counter
	  unsigned char  c_pos;     //  current   position in arch file
	  float chear_acp; // Readings for the diagram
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
// c3.btr-discrete variables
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
	  unsigned char  c_cur;//Current value
	  long  c_time; //current time in seconds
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
//c4.btr-auxiliary   - report variables ;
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
	  unsigned char  otdel_n;  // code of shop unit line
	  unsigned char  agreg_n;  //code of unit device of block
	  unsigned int   otchet_var_n;
	  float cov;     // its current value
	  long  c_t ;     //current time in sec
	  unsigned char  flags;    //Check byte
	  int   c_count;  //Current processing counter
	  int   cn_ar_c;  // Current archiving counter
	  long  average_n; //Number of averaged values
	  int   c_pos;     //Current pos  in arch  file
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
// c5.btr-archive of current values of analog parameters
//	      (histories of value changes since the start of
//       monitoring are stored, but no more than the number of points specified for each
//	       of the archived parameters during setup)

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
	  unsigned char  otdel_n; //  code of shop unit line
	  unsigned char  agreg_n;  // code of unit device of block
	  unsigned int   otchet_var_n;
	  float cov ;    //    its current value
	  long  c_time;   //  current time in sec
	  unsigned char  flags;  //  Check byte
	  int   c_pos;  //    Current pos in arch file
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
//c6.btr-values of report parameters (does not match spec)
//       (recorded for each completed shift and stored no more than
//	the number of days specified during setup)
//	A report parameter is, for example, the consumption of something per shift.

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
	  float cov;   //Report parameter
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


//D03.btr   dictionary of shops, lines ;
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


//D04.btr   dictionary of units       ,  devices ;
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

//D05.btr   dictionary of analog variables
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
//D06.btr   dictionary of discrete variables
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

//D07.btr  Ldictionary of variable panels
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

//g1.btr-configuration file(shift start/end hours, frequencies of perfor-
//      ming various program actions for processing and displaying
//      information)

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
      int  integr;//Integration/averaging;
      int  arch  ;//Archiving
      int  curr  ;//Display of current values
      int  mnemo ;//Display of mimic diagrams
      int  graf  ; //Display of graphs
      int  a_r_copy;//Creation of DB backup copy;
      int  navigate;// ADC polling
      int  report_drive_n;//# of drive for report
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
//G4_BTR(no counterparts in the spec)
//       g4.btr-list of available mimic diagrams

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

//G6_BTR ( counterpart in the spec - VS01G06 (but there the length is 9 bytes, and here 8)
//g6.btr-contents of current value panels of analog parameters
//(which parameters are displayed on each of the defined	panels)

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
	  unsigned int   panel_cod;//  panel code <=127 current >127 trend
	  unsigned char  otdel_n;  //  code of shop unit line
	  unsigned char  agreg_n;  //  code of unit device of block
	  unsigned int   chan;     //  variable code
	  unsigned char  all_nums; //  total digits
	  unsigned char  dec_nums; //  after decimal point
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
//g7.btr-data on connected multiplexers( full counterpart in the spec - VS01G07)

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

//g8.btr-data sheets of analog parameters (partial counterpart in the spec - VS01G08)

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
	  unsigned char on_off;  //on/off flag..
	  unsigned char tries;   //number of read attempts.

	  unsigned char port;    // # of port..
	  unsigned char comm;   // # of multiplexer.
	  unsigned char chan;   // # of channel
	  unsigned char flags;  //  bit-wise processing flag
	  float lbc;   //  lower validity limit
	  float hbc;   //  upper validity limit
	  float lrb;   //  lower rated limit
	  float hrb;   //  upper rated limit
	  float lsb;   //  lower speed limit
	  float hsb;   //  upper speed limit
	  float lbk;   //  lower code scale limit
	  float hbk;   //  upper code scale limit
	  float hbe;  //   upper sensor scale
	  float lbe;  //   lower sensor scale
	  float bkb;   //  koeff B scale
	  float bkc;   //  koeff C scale
	  float bkd;   //  koeff D scale
	  float bke;   //  koeff E scale
	  float cr_t;  //  pressure coordinates for correction
	  float cr_p;  //  coefficient in the correction formula
	  float acor;  //  coefficient in the correction formula
	  float bcor;  //  coefficient in the correction formula
	  float ccor;  //  coefficient in the correction formula
	  float dcor;  //  coefficient in the correction formula
	  float k_ftr; //  filtering coefficient
	  int count_max;      // archiving ratio
	  int archive_max;    // archiving period
	  int archive_depth;  // archiving depth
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

//g10.btr-auxiliary(full counterpart in the spec - VS01G10)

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
//g11.btr-contains information on parameters displayed on mimic diagrams
//(bar charts)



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
/*0*/     int  bckg_color;  //background color for the slide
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
