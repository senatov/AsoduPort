#include <process.h>
#include <string.h>
#include "as_btr.h"
#include "mscbfdsk.h"
//   Classes for working with databases


Tc2::Tc2(unsigned char *v_drive)//constructor;
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 24;
  strcpy(name,v_drive);
  strcat(name,"c2.btr\0");
};


Tc3::Tc3(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 9;
  strcpy(name,v_drive);
  strcat(name,"c3.btr");
};

Tc4::Tc4(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 23;
  strcpy(name,v_drive);
  strcat(name,"c4.btr");
};


Tc5::Tc5(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 15;
  strcpy(name,v_drive);
  strcat(name,"c5.btr");
};

Tc6::Tc6(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 12;
  strcpy(name,v_drive);
  strcat(name,"c6.btr");
};


Td03::Td03(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 11;
  strcpy(name,v_drive);
  strcat(name,"d03.btr");
};

Td04::Td04(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 17;
  strcpy(name,v_drive);
  strcat(name,"d04.btr");
};


Td05::Td05(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 22;
  strcpy(name,v_drive);
  strcat(name,"d05.btr");
};


Td06::Td06(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 22;
  strcpy(name,v_drive);
  strcat(name,"d06.btr");
};



Td07::Td07(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 17;
  strcpy(name,v_drive);
  strcat(name,"d07.btr");
};

Tg1::Tg1(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 104;
  strcpy(name,v_drive);
  strcat(name,"g1.btr");
}

Tg4::Tg4(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 31;
  strcpy(name,v_drive);
  strcat(name,"g4.btr");
}



Tg6::Tg6(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 8;
  strcpy(name,v_drive);
  strcat(name,"g6.btr");
};


Tg7::Tg7(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 5;
  strcpy(name,v_drive);
  strcat(name,"g7.btr");
};
Tg8::Tg8(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len =98;
  strcpy(name,v_drive);
  strcat(name,"g8.btr");
};

Tg10::Tg10(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 23;
  strcpy(name,v_drive);
  strcat(name,"g10.btr");
};

Tg11::Tg11(unsigned char* v_drive)
{
  memset(dat.buf,'\0',sizeof(dat.buf) );
  memset(pos,'\0',sizeof(pos) );
  memset(key,'\0',sizeof(key) );
  len = 22;
  strcpy(name,v_drive);
  strcat(name,"g11.btr");
};


void Tc2::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};



void  Tc3::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};

void  Tc4::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};


void  Tc5::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};


void  Tc6::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};

void  Td03::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};

void  Td04::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};

void  Td05::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};
void  Td06::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};

void  Td07::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};

void  Tg1::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};


void  Tg4::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};

void  Tg6::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};
void  Tg7::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};

void  Tg8::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};

void  Tg10::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};


void  Tg11::open(void)
{
  st = BTRV(0,pos,dat.buf,&len,name,0);
};


