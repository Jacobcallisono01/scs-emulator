#define _POSIX_C_SOURCE 200809L
#include "scs.h"
#include "link.h"
#include <stdio.h>
#include <time.h>
static SCS m;
int main(void){
 init(&m);
 if(rd(&m,0x3fef)!=0||!loadrom(&m,"examples/link_echo.scs"))return 1;
 if(!link_open("127.0.0.1","127.0.0.1"))return 2;
 if(rd(&m,0x3fd5)!=64||rd(&m,0x3fef)!=2)return 3;
 m.r[7]=255;if(rd(&m,0x3fc7)!=0)return 4;
 wr(&m,0x3fd6,0x8a);if(rd(&m,0x3fd6)!=0x8a)return 5;
 wr(&m,0x4000,0);wr(&m,0x3fee,0x11);if(rd(&m,0x3fee)!=0x11)return 6;wr(&m,0x4000,1);
 puts("READY");fflush(stdout);
 for(int i=0;i<4000;i++){
  for(int j=0;j<100;j++)step(&m);
  struct timespec t={0,1000000};nanosleep(&t,0);
 }
 link_close();if(rd(&m,0x3fc7)!=255||rd(&m,0x3fef)!=0)return 7;
 return 0;
}
