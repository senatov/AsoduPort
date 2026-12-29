//позволяет БЫСТРО бегать по дереву директорий и БЫСТРО куда и как
// НАДО копировать файлы не прибегая к помощи DOS - написано на чистом С
// ради прикола

#include <stdlib.h>
#include <sys\stat.h>
#include <stdio.h>
#include <conio.h>
#include <io.h>
#include <dos.h>
#include <dir.h>
#include <string.h>
#include <fcntl.h>
#include "copy_to.h"
struct ffblk*   fn_edir(char wildcard[3][10],
			  int num_wildcard,
			  struct ffblk *files,
			  int *num_files)
{
  int n = 50;
  unsigned int blk_size = sizeof(struct ffblk);
  int i, j, k, nomatch, not_unique, found;
  struct ffblk *ptr;
  files = (struct ffblk*) calloc(n, blk_size);
  ptr = (struct ffblk*) calloc(n, blk_size);
  *num_files = 0;
  for (i = 0; i < num_wildcard; i++)
  {
	nomatch = findfirst(*(wildcard+i),ptr,0);
	while (!nomatch)
	{
	  not_unique = 0;
	  if (*num_files > 0)
	  not_unique = 0;
	  if (!not_unique)
	  {
		(*num_files)++;
		if (*num_files > n)
		{
		  n +=25;
		  files = (struct ffblk *) realloc(files, n * blk_size);
		}
		if (*num_files > 1)
		{
		  found = 0;
		  k = *num_files - 1;
		  for (j = 0; (j < k) && (!found); j++)
		  {
			if (strcmp(ptr->ff_name,(files+j)->ff_name) < 0)
			{
			  found = 1;
			  memmove((files+j+1),(files+j),(k-j)*blk_size);
			  *(files+j) = *ptr;
			}
		  }
		  if (!found)
		  *(files + k) = *ptr;
		}
		else  *files = *ptr;
	  }
	  nomatch = findnext(ptr);
	}
  }
  free(ptr);
  return files;
}


void copy(char* destination,char wildcard[3][10],int num_wildcard)
{
   int  num_files, i;
   volatile int num_bytes;
   struct ffblk *files;
   signed char path[65];
   unsigned char buffer[8000];
   int infile, outfile;
   unsigned int const BUF_SIZE = 8000;
   files = fn_edir(wildcard, num_wildcard, files, &num_files);
   if (num_files > 0)
   {
	  for (i = 0; i < num_files; i++)
	  {
		strcpy(path, destination);
		strcat(path, (files+i)->ff_name);
		infile = open((files+i)->ff_name, O_RDONLY | O_BINARY);
		outfile = open(path, O_WRONLY | O_CREAT | O_BINARY, S_IWRITE);
		if ((infile > 0) && (outfile > 0))
		{
		  while ((num_bytes = read(infile, buffer, BUF_SIZE)) > 0)
		  {
			write(outfile, buffer, num_bytes);
		  }
		  close(infile);
		  close(outfile);
		}
		else
		{
		  if (infile  > 0) close(infile);
		  if (outfile > 0) close(outfile);
		}
	  }
	  free(files);
	  return ;
	}
	else
	return ;
}



