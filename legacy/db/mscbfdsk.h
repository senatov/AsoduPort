#ifndef MSCBFDSK_H
  #define MSCBFDSK_H
  #pragma option -Vo-
  #if defined( __BCOPT__ )
     #pragma option -po-
  #endif

#define LMODEL 1
#define BTR_ERR     20			  /* record manager not started */
#define BTR_INT     0x7B		    /* Btrieve interrupt vector */
#define BTR2_INT    0x2F		 /* multi-user interrupt vector */
#define BTR_VECTOR  BTR_INT * 4 		/* offset for interrupt */
#define BTR_OFFSET  0x33	       /* Btrieve offset within segment */
#define VARIABLE_ID 0x6176     /* id for variable length records - 'va' */
#define _2FCODE     0xAB00	 /* function code for int 2F to btrieve */

#ifdef __cplusplus
 extern "C" {
#endif

volatile int BTRV ( int OP,
	   unsigned char far *,
	   unsigned char far *,
	   int *,
	   void *,int );

#ifdef __cplusplus
 }
#endif
#endif






