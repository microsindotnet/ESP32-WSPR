#include <stdio.h>
#include "debug.h"

void dump (void *buf, uint32_t size)
{
   int i, portion;

   while (size)
   {
      portion = size > 16 ? 16 : size;
      for (i=0; i<portion; i++)
      {
         printf("%02X ", *(uint8_t*)buf);
         buf++;
      }
      printf("\n");
      size -= portion;
   }
}
