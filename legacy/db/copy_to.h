#ifndef COPY_TO_H
  #define COPY_TO_H
  #pragma option -Vo-
  #if defined( __BCOPT__ )
    #pragma option -po-
  #endif

extern void copy(char* destination,char wildcard[3][10],int num_wildcard);

#endif