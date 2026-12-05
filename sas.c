/* Provisional SAS digital synthesizer. Timing follows emulated CPU clocks. */
#include "scs.h"
#include <string.h>
#define RATE 48000u
#define CPUHZ 14000000u
void sas_reset(SCS*m){memset(&m->sas,0,sizeof m->sas);m->sas.lfsr=1;m->sas.reg[22]=4;m->sas.reg[23]=128;m->sas.level=128;}
uint8_t sas_read(SCS*m,unsigned r){SAS*s=&m->sas;if(r==0x2b)return s->index;if(r==0x2d)return 64-s->used;if(s->index==27)return (s->underrun?1:0)|((s->reg[25]&1)?2:0);return s->index<26?s->reg[s->index]:0;}
void sas_write(SCS*m,unsigned r,uint8_t v){SAS*s=&m->sas;if(r==0x2b){s->index=v;return;}if(r!=0x2c)return;unsigned i=s->index;if(i==26){if(s->used<64){s->fifo[(s->head+s->used)&63]=v;s->used++;}return;}if(i==27){s->underrun=0;return;}if(i>=26)return;if(i==25){if(v&2){s->head=s->used=s->sub=s->underrun=0;s->level=s->reg[23];s->dphase=0;}v&=1;}s->reg[i]=v;}
static void sample(SAS*s){int sum=0;for(unsigned ch=0;ch<5;ch++){uint8_t*r=s->reg+4*ch;unsigned freq=r[0]|(r[1]<<8),vol=r[2]&15;if(freq>RATE/2)freq=RATE/2;if(!(r[3]&1)||!freq)continue;unsigned p=s->phase[ch]+freq;if(p>=RATE){p-=RATE;if(ch==4){unsigned bit=(s->lfsr^(s->lfsr>>1))&1;s->lfsr=(s->lfsr>>1)|(bit<<14);}}s->phase[ch]=p;int val;if(ch<3){static const unsigned duty[]={6000,12000,24000,36000};val=p<duty[(r[3]>>1)&3]?127:-127;}else if(ch==3){val=p<RATE/2?(int)(p*254/(RATE/2))-127:127-(int)((p-RATE/2)*254/(RATE/2));}else val=(s->lfsr&1)?127:-127;sum+=val*(int)vol;}
 if(s->reg[25]&1){unsigned rate=s->reg[20]|(s->reg[21]<<8);if(rate>RATE)rate=RATE;s->dphase+=rate;if(s->dphase>=RATE){s->dphase-=RATE;if(s->used){static const int delta[]={-3,-1,1,3};unsigned code=(s->fifo[s->head]>>(6-2*s->sub))&3;int step=s->reg[22];if(step>85)step=85;int v=s->level+delta[code]*step;s->level=v<0?0:v>255?255:v;if(++s->sub==4){s->sub=0;s->head=(s->head+1)&63;s->used--;}}else{s->underrun=1;}}sum+=((int)s->level-128)*(s->reg[24]&15);}
 if(s->count<sizeof s->pcm/sizeof s->pcm[0])s->pcm[s->count++]=(int16_t)(sum*2);}
void sas_tick(SCS*m,unsigned cycles){SAS*s=&m->sas;uint64_t t=s->clock+(uint64_t)cycles*RATE;while(t>=CPUHZ){t-=CPUHZ;sample(s);}s->clock=t;}
