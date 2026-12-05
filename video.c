#include "scs.h"
#include "link.h"
#include "font.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "palette.h"
static int clamp(double x){return x<0?0:x>1?255:(int)(x*255+.5);}
static uint32_t rgb(double y,double angle,double sat){double i=cos(angle)*sat,q=sin(angle)*sat;return (clamp(y+.956*i+.621*q)<<16)|(clamp(y-.272*i-.647*q)<<8)|clamp(y-1.106*i+1.703*q);}
/* Preserve the supplied factory palette independently for each wheel. */
void palette(SCS*m){for(int i=0;i<256;i++){int c=i&31,k=(i&224)*3;double gain=m->bw||!c?0:c<16?m->inner/.42:m->outer/.82;uint32_t out=0;for(int j=0;j<3;j++){double gray=master_rgb[k+j],v=gray+(master_rgb[3*i+j]-gray)*gain;out=(out<<8)|clamp(v/255.);}m->pal[i]=out;}}
static void geom(unsigned mode,int*w,int*h,int*b){if(mode>=16){*w=mode<18?256:128;*h=(mode&1)?100:200;*b=10;}else{*w=mode>=12?256:128;*h=mode<8?100:200;*b=1<<(mode&3);}}
unsigned modebytes(unsigned mode){int w,h,b;if(mode<2)return mode?4000:3200;if(mode<4)return 8192;if(mode>=20)return 0;geom(mode,&w,&h,&b);return w*h*b/8;}
void init(SCS*m){memset(m,0,sizeof *m);m->vsize=65536;m->inner=.42;m->outer=.82;palette(m);memset(m->rom,0xea,sizeof m->rom);m->rom[0]=0xdb;m->rom[0xbffc]=0;m->rom[0xbffd]=0x40;reset(m);demo(m,0);}
void setmode(SCS*m,uint8_t mode){unsigned bytes=modebytes(mode);if(!bytes||bytes>m->vsize){m->mode_error=1;return;}m->mode_error=0;m->r[0]=mode;memset(m->vram,0,bytes);m->busy=0;memset(m->depth,255,sizeof m->depth);m->r[2]=m->r[3]=0;if(mode>=4&&mode<16&&((mode&3)!=3)){int n=1<<(1<<(mode&3));for(int i=0;i<n;i++){m->r[0x30+i]=(uint8_t)(i*224/(n-1));if(m->legacy&&m->vsize==65536)m->vram[0xff00+i]=m->r[0x30+i];}}}
void key(SCS*m,uint8_t k){uint8_t n=(m->kt+1)&31;if(n!=m->kh){m->keys[m->kt]=k;m->kt=n;}}
uint8_t rd(SCS*m,uint16_t a){if(a<0x2000)return m->ram[a];if(a<0x4000){if(m->io&&a>=0x3fc0){int r=a&63;if(r==4){if(m->kh==m->kt)return 0;uint8_t k=m->keys[m->kh];m->kh=(m->kh+1)&31;return k;}if(r==5)return m->kh!=m->kt; if(r==0x0b)return m->phase<ACTIVE_CYCLES?m->phase*W/ACTIVE_CYCLES:255; if(r==0x0c)return m->line&255; if(r==0x0d)return (m->line>>8)|((m->phase>=ACTIVE_CYCLES)?2:0)|((m->line>=H)?4:0)|(m->mode_error?64:0)|(m->irq?128:0);if(r==0x07&&link_enabled())return 0;if(r==0x1e)return m->r[0x1e]&1;if(r==0x2e)return link_read();if(r==0x2f)return link_status();if(r==0x15)return m->vsize/1024;if(r==0x18){unsigned k=m->r[0x16]|(m->r[0x17]<<8)|(m->r[0x1f]<<16);uint8_t v=k<m->chrsize?m->chr[k]:255;k++;m->r[0x16]=k;m->r[0x17]=k>>8;m->r[0x1f]=k>>16;return v;}if(r==0x1b)return (m->tmounted?1:0)|(m->tmounted&&m->tpos<m->tsize?2:0)|(m->trecord?4:0);if(r==0x1c)return m->tmounted&&m->tpos<m->tsize?m->tape[m->tpos++]:0;if(r>=0x2b&&r<=0x2d)return sas_read(m,r);if(r==0x20)return (m->flags&1)|(m->busy?128:0);return m->r[r];}return m->vram[((m->r[1]&7)*8192+(a&8191))%m->vsize];}if(m->mapper){unsigned banks=m->prgsize/16384,b=a<0x8000?m->r[0x19]:a<0xc000?m->r[0x1a]:banks-1;return m->prg[(b%banks)*16384+(a&16383)];}return m->rom[a-0x4000];}
void wr(SCS*m,uint16_t a,uint8_t v){if(a<0x2000){m->ram[a]=v;return;}if(a==0x4000){m->io=v&1;return;}if(a>=0x4000)return;if(m->io&&a>=0x3fc0){int r=a&63;if(r==0x2e)link_send(v);else if(r==0x2f){if(v&4)link_clear();}else if(r==0)setmode(m,v);else if(r==1)m->r[r]=v%(m->vsize/8192);else if(r==0x0e)m->pending_sync=1; else if(r==0x0f){m->pending_beam|=1;m->pending_color=v;} else if(r==0x10){m->pending_beam|=2;m->pending_control=v&1;} else if(r==0x13){m->r[r]=v&3;if(!(v&1))m->irq=0;} else if(r==0x14)m->irq=0;else if(r==0x1c){if(m->tmounted&&m->trecord&&m->tpos<sizeof m->tape){m->tdirty=1;m->tape[m->tpos++]=v;if(m->tpos>m->tsize)m->tsize=m->tpos;}}else if(r==0x1e){/* PAD1_HEART is a read-only host input. */}else if(r==0x1d){if(v&1)m->tpos=0;}else if(r>=0x2b&&r<=0x2d)sas_write(m,r,v);else if(r==0x15){unsigned banks=(m->chrsize+16383u)/16384u;m->r[r]=banks?v%banks:0;}else if(r==0x20){if((m->flags&1)&&!m->busy&&(v==1||v==2)){m->command=v;memcpy(m->job,m->r+0x21,10);m->busy=v==1?256:2048;}}else if(r!=4&&r!=5&&r!=0x0b&&r!=0x0c&&r!=0x0d&&r!=0x18&&r!=0x1b)m->r[r]=v;return;}m->vram[((m->r[1]&7)*8192+(a&8191))%m->vsize]=v;}
/* The logical character set is shared by backgrounds and sprites. Tiles 0-255
 * are writable pattern RAM in VRAM. Tiles 256-1023 are read directly from the
 * selected 16 KiB CHR ROM bank (768 extra 8x8 patterns in Mode 3). */
static uint8_t pattern_byte(SCS*m,unsigned tile,unsigned row,unsigned plane,unsigned bits){
 if(tile<256){unsigned n=tile*8*bits+row*bits+plane;return m->vram[n];}
 if(tile>=1024)return 0;
 size_t n=((size_t)m->r[0x15]<<14)+(size_t)(tile-256)*(8u*bits)+row*bits+plane;
 return n<m->chrsize?m->chr[n]:0;
}
static int tilepixel(SCS*m,unsigned tile,int x,int y,int bits){
 int b=(pattern_byte(m,tile,y,0,bits)>>(7-x))&1;
 if(bits==2)b|=((pattern_byte(m,tile,y,1,bits)>>(7-x))&1)<<1;
 return b;
}
void render_line(SCS*m,int y,uint32_t*p){
 int mode=m->r[0];uint8_t*v=m->vram;
 if(mode<2){int cols=mode?40:32,cw=mode?6:8,border=mode?8:0;for(int x=0;x<W;x++){int xx=x-border;if(xx<0||xx>=cols*cw){p[x]=m->pal[0];continue;}int i=(y/8*cols+xx/cw)*(m->legacy?3:4);uint8_t glyph=mode?font6[v[i]][y%8]:font[v[i]][y%8];if(!m->legacy){if((v[i+3]&2)&&y%8==7)glyph=255;if((v[i+3]&1)&&(m->frames/30&1))glyph=0;}p[x]=m->pal[v[i+((glyph&(128>>(xx%cw)))?1:2)]];}return;}
 if(mode<4){int bits=mode==2?1:2;uint8_t *pal=v+0x1e40,solid[W],occupied[W]={0};for(int x=0;x<W;x++){int xx=(x+m->r[2])&255,yy=(y+m->r[3])&255,i=0x1000+2*(yy/8*32+xx/8),tile=v[i]|((v[i+1]&0x18)<<5),b=tilepixel(m,tile,xx&7,yy&7,bits);solid[x]=b!=0;p[x]=m->pal[pal[b?1+3*(v[i+1]&7)+b-1:0]];}int n=0;for(int i=0;i<400&&n<16;i++){uint8_t*a=v+0x1800+4*i;if(!(a[3]&1)||y<a[1]||y>=a[1]+8)continue;n++;int attr=a[3],yy=y-a[1];if(attr&16)yy=7-yy;unsigned hi=(v[0x1e80+(i>>2)]>>((i&3)*2))&3,tile=a[2]|(hi<<8);for(int xx=0;xx<8;xx++){int x=a[0]+xx;if(x>=W||occupied[x])continue;int b=tilepixel(m,tile,attr&8?7-xx:xx,yy,bits);if(b){occupied[x]=1;if(!(attr&4)||!solid[x])p[x]=m->pal[pal[25+3*(attr>>5)+b-1]];}}}return;}
 int w,h,bits;geom(mode,&w,&h,&bits);int yy=y*h/H;
 if(bits==10){int l=0,ph=0,sat=0;for(int x=0;x<w;x++){unsigned k=(yy*w+x)*10,off=k/8,shift=16-10-(k&7);unsigned q=(((unsigned)v[off]<<8)|v[off+1])>>shift&1023,d=q&255,op=q>>8;uint32_t c;if(!op){int ch=d&31;l=((d>>5)*63+3)/7;ph=ch?(int)round((ch-(ch<16?1:16))*32./(ch<16?15:16))&31:0;sat=ch?ch<16?16:31:0;c=m->pal[d];}else{if(op==1)l=d&63;else if(op==2)ph=d&31;else sat=d&31;c=rgb(l/63.,ph*6.28318530718/32,m->bw?0:sat/31.*m->outer);}for(int j=0;j<W/w;j++)p[x*(W/w)+j]=c;}return;}
 int mask=(1<<bits)-1;for(int x=0;x<W;x++){int k=(yy*w+x*w/W)*bits;int c=(v[k/8]>>(8-bits-(k&7)))&mask;p[x]=m->pal[bits==8?c:(m->legacy&&m->vsize==65536?v[0xff00+c]:m->r[0x30+c])];}
}
void render(SCS*m){for(int y=0;y<H;y++)render_line(m,y,m->pix+y*W);}
static void txt(SCS*m,int row,int col,const char*s,int fg,int bg){int cols=m->r[0]?40:32;while(*s&&col<cols){int k=(row*cols+col++)*4;m->vram[k]=*s++;m->vram[k+1]=fg;m->vram[k+2]=bg;}}
void demo(SCS*m,int mode){if(mode<0||!modebytes(mode)||modebytes(mode)>m->vsize)return;m->cart=0;sas_reset(m);m->legacy=0;m->halt=1;m->raster_on=0;memset(m->vram,0,sizeof m->vram);setmode(m,mode);mode=m->r[0];uint8_t*v=m->vram;if(mode<2){int cols=mode?40:32;for(int i=0;i<cols*25;i++){v[4*i]=32;v[4*i+1]=224;}txt(m,1,1,"SAKURIEL COMPUTER SYSTEM",247,0);txt(m,3,1,"SakuBASIC ROM not installed",224,0);txt(m,4,1,"Display preview - not BASIC",224,0);txt(m,6,1,"256-color text mode",245,0);for(int i=0;i<256;i++){int row=9+i/cols,col=i%cols,k=(row*cols+col)*4;v[k]=219;v[k+1]=i;}txt(m,20,1,"F1/F2: change mode",224,0);txt(m,21,1,"F3: load demo again",224,0);return;}if(mode<4){int b=mode==2?1:2;for(int i=0;i<256;i++)for(int y=0;y<8;y++){v[i*8*b+y*b]=(i&1)?0xaa:0x55;if(b==2)v[i*8*b+y*b+1]=(y&2)?0xff:0;}for(int i=0;i<1024;i++){v[0x1000+2*i]=i;v[0x1001+2*i]=(i/4+i/32)&7;}for(int i=0;i<49;i++)v[0x1e40+i]=i?96+i*3:0;for(int i=0;i<400;i++){uint8_t*a=v+0x1800+4*i;a[0]=i%16*16+4;a[1]=i/16*8;a[2]=i;a[3]=1|((i%8)<<5);}return;}int w,h,bits;geom(mode,&w,&h,&bits);if(bits==10){for(int y=0;y<h;y++)for(int x=0;x<w;x++){unsigned k=(y*w+x)*10,q=x%4==0?((y*8/h)<<5)|(x*32/w):x%4==1?256+(y*63/h):x%4==2?512+(x*32/w):768+(x*31/w);unsigned off=k/8,shift=6-(k&7);unsigned val=q<<shift;v[off]|=val>>8;v[off+1]|=val;}return;}int mask=(1<<bits)-1;for(int i=0;i<=mask&&bits<8;i++)m->r[0x30+i]=i*224/mask;for(int y=0;y<h;y++)for(int x=0;x<w;x++){int c=bits==8?((y*8/h)<<5)|(x*32/w):((x*(mask+1)/w)^(y/(h/8)))&mask;int k=(y*w+x)*bits;v[k/8]|=c<<(8-bits-(k&7));}}
