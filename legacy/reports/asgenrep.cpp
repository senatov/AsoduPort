#define Uses_TEvent
#include <tv.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dos.h>
#include <dir.h>
#include <ctype.h>
#include "tcolortx.h"
#include "beta.h"
#include "btr.def"
#include "as_btr.h"

FILE *ptr;

union report_struct
{
   unsigned char b[12];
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
   }s;
};


int TAsodu::getshift(unsigned char *smen,unsigned char *tim)
{
  volatile int a,b,c,d,e;
  int i, minutes, sm ;
  long ltim;
  tm *t ;
  g1->action(B_GETLOWEST);
  if( g1->dat.var.shifts <= 0 )
  {
    return 1;
  }
  time(&ltim);
  t = localtime(&ltim);
  minutes = (t -> tm_hour * 60) + t->tm_min;//determine the current time of day
  for(i = 0; i < g1->dat.var.shifts; i++)//in minutes
  {
    a = minutes >= g1->dat.var.s_b_m[i];
    b = minutes < g1->dat.var.s_t_m[i];
    c = g1->dat.var.s_b_m[i] > g1->dat.var.s_t_m[i];
    d = minutes <  g1->dat.var.s_t_m[i];
    e = minutes >= g1->dat.var.s_b_m[i];
    if( ( a&&b) || (c && (d || e )))
    { //Looks like a new shift has started, this needs to be noted
      sm=i+1;
      if((Curr_Sm != sm) && (Curr_Sm != 0))
      {
	init_DB('c');
	time(&i_time);
	t=localtime(&i_time);
	i_hour= t->tm_hour;
	i_min = t->tm_min;
	i_sec = t->tm_sec;
	memset(t0,0,sizeof(t0));
	if(!g1->dat.var.flSave[i])
	{
	  t0[3]   = (char)sm;
	  t0[2] = (char)t->tm_mday;
	  t0[1] = (char)t->tm_mon +1;
	  t0[0]   = (char)t->tm_year;
	  g1->dat.var.flSave[i] = 1;
	  if((i-1) >= 0)
	  {
	    g1->dat.var.flSave[i-1] = 0;
	  }
	  if((i+1)<=sizeof(g1->dat.var.flSave))
	  {
	    g1->dat.var.flSave[i+1] = 0;
	  }
	  g1->action(B_UPDATE);
	  generate_report();
	}

      }
      Curr_Sm=sm;
      if(g1->dat.var.s_b_m[i] > g1->dat.var.s_t_m[i]
	 && minutes < g1->dat.var.s_t_m[i])
      {
	ltim -= 76000;
      }
      memcpy(smen,(char *)&sm,2);
      memcpy(tim, (char *)&ltim,4);
      return 0;
    }
  }
  return 1;
}


int TAsodu::Archive(void)
{
  int st, i1 = 0, I, A, Ins, sm;
  float Cov;
  long Average_Count, ltim;
  tm *t;
  if(getshift((unsigned char*)&sm,(unsigned char*)&ltim))
  {
    return 0;
  }
  t=localtime(&ltim);
  t->tm_mon++;
  g10->action(B_GETLOWEST);
  while(!st)
  {
    memcpy(c4->key,g10->dat.buf,4);
    c4->action(B_GET_EQ);
    if(!c4->st)
    {
      i1 = g10->dat.var.flags;
      A=i1 & 0x40;
      I=i1 & 0x08;
      Cov = c4->dat.var.cov;
      Average_Count = c4->dat.var.average_n;
      if((A != 0) && (Average_Count < 1) ) goto Next_G10;
      memcpy(c6->key+4,g10->dat.buf,4);
      memcpy(c6->key,(char*)&t->tm_year,1);
      memcpy(c6->key+1,(char*)&t->tm_mon,1);
      memcpy(c6->key+3,(char*)&sm,1);
      memcpy(c6->key+2,(char*)&t->tm_mday,1);
      c6->action(B_GET_EQ);
      Ins = c6->st;
      if (Ins)
      {
	memcpy(c6->dat.buf,c6->key,8);
      }
      if(A)
      {
	Cov =(float)Cov/Average_Count;
      }
      c6->dat.var.cov = Cov;
      if(Ins)
      {
	c6->action(B_INSERT);
      }
      else
      {
	c6->action(B_UPDATE);
      }
      st = c6->st;
    }
    Next_G10:
    g10->action(B_GETNEXT);
    st = g10 -> st;
  }//while;
  return 0;
}

void TAsodu::init_DB(char rej)
{
  int st;
  int Init_Arch = -1;
  float f = 0.;
  long tm = 0;
  c2->action(B_GETLOWEST);
  st = c2->st;
  while(!st && rej == 'i')
  {
    c2->dat.var.cov = f;
    c2->dat.var.c_t = tm;
    c2->dat.var.flags = 0;
    c2->dat.var.c_count = 0;
    c2->dat.var.cn_ar_c = 0;
    c2->dat.var.init_arch = Init_Arch;
    c2->action(B_UPDATE);//editing
    c2->action(B_GETNEXT);
    st = c2->st;
  }//st is now = 9, and rej="i"(0x69)!;
  g10->action(B_GETLOWEST);
  st = g10->st;
  while(!st)
  {
    memcpy(c4->key,g10->dat.buf,4);
    c4->action(B_GET_EQ);
    st = c4->st;
    c4->dat.var.cov = f;
    c4->dat.var.c_t = tm;
    c4->dat.var.average_n = tm;
    if(rej=='i')
    {
      c4->dat.var.flags   = 0;
      c4->dat.var.c_count = 0;
      c4->dat.var.cn_ar_c = 0;
      c4->dat.var.c_pos   = Init_Arch;
    }
    if(st!=0)
    {
      memcpy(c4->dat.buf,g10->dat.buf,4);//otdel_n+agregat_n+otchet_var_n
      c4->action(B_INSERT);
      st = c4->st;
    }
    else
    {
      c4->action(B_UPDATE);
      st = c4->st;
      g10->action(B_GETNEXT);
      st=g10->st;
    }
  }
  Get_Schemes();
  return;
}


void TAsodu::generate_report(void)
{
  char key[8];
  time_t t;
  tm ct;
  int st,result,disk;
  long sec_savings;//information retention time in seconds
  long tmp;//
  //cleaning the DB of old report variables
  t = time(NULL);
  g1->action(B_GETLOWEST);//it contains a single record anyway
  st = g1->st;
  if(!st)
  {
    sec_savings =(long)g1->dat.var.days * 24L * 60L * 60L;
    t -= sec_savings;//the latest information retention deadline
  }//if
  c6->action(B_GETLOWEST);
  while(!c6->st)
  {
    /*  load the time_check structure with the data */
    ct.tm_year  = c6->dat.var.year;
    ct.tm_mon   = c6->dat.var.month - 1;
    ct.tm_mday  = c6->dat.var.day;
    ct.tm_hour  = 1;
    ct.tm_min   = 1;
    ct.tm_sec   = 1;
    ct.tm_isdst = -1;
    tmp = mktime( &ct );
    if(tmp < t)
    {
      c6->action(B_DELETE);
    }//if
    c6->action(B_GETNEXT);
  }// while end of cleaning the DB of old report variables
  /*/////////////////////////////
   writing the header into the report :
  *//////////////////////////////*

  g1->action(B_GETLOWEST);
  disk = g1->dat.var.report_drive_n;
  setdisk(disk);
  chdir("\\");
  ptr = fopen("report.txt","at");
  fprintf(ptr,"%s",
  "\n\t********************************************");

  fprintf(ptr,"\n\tРапорт за %u-ю смену\t на <%u/%u/%u>",t0[3],t0[2],t0[1],t0[0]);

  fprintf(ptr,"%s",
  "\n\t********************************************");
  fclose(ptr);
  /*//////////////////////////////////////////////////////////
    building key sequences for the report
     and passing them for conversion into a report line
  ///////////////////////////////////////////////////////////*/
  c6->st = 0;
  memcpy(c6->key,t0,sizeof(t0));//key: year+month+day+shift ,the rest are zeros
  c6->action( B_GETGRTorEQUAL);//get with the key =>
  if(strncmp(t0, c6->dat.buf, 4)) // if there is nothing right away for the requested date+shift
  {
    c6->st = 9;
  }
  switch(c6->st)
  {
    case 0:
    {
      while((!c6->st)&&(!strncmp(t0, c6->dat.buf, 4)))
      {
	 memcpy(key,c6->dat.buf,8);
	 result = write_report(key);
	 if (result != 1)
	 {
	   messageBox("\3Неприятность при записи файла report.txt",mfError | mfOKButton);
	   break;
	 }
	 memcpy(c6->key,key,8);
	 c6->action( B_GETGRT);
      }//while strcmp....
      messageBox("\3В файл report.txt произведена запись рапорта",
				   mfInformation | mfOKButton);
      break;
    }
    case 4:
    case 9:
    {
      messageBox("\3В архиве,к сожалению, нет данных на эту смену",
				   mfInformation | mfOKButton);
      break;
    }
    default:// if the error is not 4, not 9, but a different one
    {
	messageBox(strcpy("\3Ошибка чтения БД при попытке формирования рапорта",itoa(c6->st,NULL,10))
	   ,mfInformation | mfOKButton);
	 break;
    }
  }
  setpath();
}

int TAsodu::write_report(char* k)//ret 0-error database
{                               //       1-ok
  char key[8];                 //        2 - I/O error in report.txt
  char fl[15];
  report_struct r;
  int disk;
  memcpy(key,k,8);
  memcpy(c6->key,key,8);
  c6->action( B_GET_EQ);
  if (c6->st)
  {
    return 0;
  }
  memcpy( r.b,c6->dat.buf,sizeof(r.b) );
  d04->key[0] = c6->dat.var.otdel_n;
  d04->key[1] = c6->dat.var.agreg_n;
  d04->action(B_GET_EQ);//device
  if(d04->st)
  {
    return 0 ;
  }
  memcpy(d05->key,c6->dat.buf+6,2);
  d05->action(B_GET_EQ);
  if(d04->st)
  {
    return 0;
  }
  g1->action(B_GETLOWEST);
  disk = g1->dat.var.report_drive_n;
  if(disk != getdisk())
  {
    return 2;
  }
  if((ptr = fopen("report.txt","at")) == NULL)
  {
    return 2;
  }
  // the report line is formed as follows:
  sprintf(fl, "%.3f", c6->dat.var.cov);
  if (EOF==fprintf(ptr,"\n\t%s %s %s",d04->dat.var.name,d05->dat.var.name,fl))
  {
    return 2;
  }
  int i=fclose(ptr);
  if (i != NULL)
  {
    return 2;
  }
  return 1;
}

void TAsodu::setpath(void)
{
  if( home_path[1] == ':' )
  setdisk( toupper(home_path[0]) - 'A' );
  chdir( home_path );
}


void TAsodu::getpath(void)
{
  strcpy(home_path, "X:\\");      /* fill string with form of response: X:\ */
  home_path[0] = 'A' + getdisk();    /* replace X with current drive letter */
  getcurdir(0, home_path+3);  /* fill rest of string with current directory */
}




