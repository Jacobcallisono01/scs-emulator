#define _POSIX_C_SOURCE 200809L
#include "scs.h"
#include "link.h"
#include "gamepad.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include <math.h>
static SCS m;
static int is_heart_key(KeySym ks){return ks==XK_c;}

static int viewport(int ww,int hh,int *x,int *y,int *w,int *h){if(ww<1||hh<1)return 0;*w=ww;*h=hh;if((long)ww*H>(long)hh*W)*w=hh*W/H;else *h=ww*H/W;if(*w<1)*w=1;if(*h<1)*h=1;*x=(ww-*w)/2;*y=(hh-*h)/2;return 1;}
static unsigned long component(unsigned c,unsigned long mask){if(!mask)return 0;unsigned shift=0;while(!(mask&1)){mask>>=1;shift++;}return ((c*mask+127)/255)<<shift;}
static int extra_test(void){
 init(&m);demo(&m,0);m.vram[0]=65;m.vram[1]=224;m.vram[2]=0;render(&m);FILE*f=fopen("scs1.bin","rb");if(!f)return 10;unsigned char raw[2048];int ok=fread(raw,1,2048,f)==2048;fclose(f);if(!ok)return 11;for(int c=0;c<256;c++){m.vram[c*4]=c;m.vram[c*4+1]=224;m.vram[c*4+2]=0;}render(&m);for(int c=0;c<256;c++)for(int y=0;y<8;y++)for(int x=0;x<8;x++)if(m.pix[(c/32*8+y)*W+c%32*8+x]!=m.pal[(raw[c*8+y]&(128>>x))?224:0])return 12;
 setmode(&m,1);f=fopen("scs1-narrow.bin","rb");if(!f)return 21;ok=fread(raw,1,2048,f)==2048;fclose(f);if(!ok)return 22;for(int c=0;c<256;c++){m.vram[c*4]=c;m.vram[c*4+1]=224;}render(&m);for(int c=0;c<256;c++)for(int y=0;y<8;y++)for(int x=0;x<6;x++)if(m.pix[(c/40*8+y)*W+8+c%40*6+x]!=m.pal[(raw[c*8+y]&(128>>x))?224:0])return 23;
 setmode(&m,6);for(int i=1;i<16;i++)if(m.r[0x30+i]<=m.r[0x30+i-1])return 13;
 /* Two overlapping sprites: first is behind opaque BG; second must not leak through. */
 setmode(&m,3);m.vram[0]=0xff;m.vram[16]=0xff;m.vram[32]=0xff;m.vram[0x1e41]=224;m.vram[0x1e59]=32;m.vram[0x1e5c]=160;uint8_t sp[]={0,0,1,5,0,0,2,33};memcpy(m.vram+0x1800,sp,8);render(&m);if(m.pix[0]!=m.pal[224])return 14;
 setmode(&m,3);for(int y=0;y<8;y++)m.vram[16+y*2]=255;m.vram[0x1e59]=224;for(int i=0;i<400;i++){uint8_t*a=m.vram+0x1800+4*i;a[0]=(i%16)*8;a[1]=i/16*8;a[2]=1;a[3]=1;}render(&m);for(int y=0;y<H;y++)for(int x=0;x<128;x++)if(m.pix[y*W+x]!=m.pal[224])return 24;
 m.vram[0x1800+16*4]=128;m.vram[0x1800+16*4+1]=0;render(&m);if(m.pix[128]!=m.pal[0])return 25;
 if(!loadrom(&m,"examples/beam.rom"))return 15;
 runframe(&m);runframe(&m);if(m.completed[0]!=m.pal[0xe0]||m.completed[W/2]!=m.pal[0x9a]||m.completed[W-1]!=m.pal[0x9a])return 16;
 raster_reset(&m);m.r[0x11]=2;m.r[0x13]=3;tick(&m,2*LINE_CYCLES);if(!m.irq||m.line!=2)return 17;wr(&m,0x3fd4,0);if(m.irq)return 18;tick(&m,(H-2)*LINE_CYCLES);if(!m.nmi||m.line!=H)return 19;
 raster_reset(&m);tick(&m,10);wr(&m,0x3fce,0);tick(&m,4);if(m.line!=1||m.phase!=0)return 20;
 puts("PASS: both font ROMs, palette ramp, sprite priority and limits, beam cartridge, raster IRQ/NMI, WSYNC");return 0;
}
static int newtest(void){
 init(&m);
 SCSGamepadLogical testpad={.up=1,.down=1,.left=1,.right=1,.a=1,.b=1,.x=1,.start=1,.select=1};
 uint8_t testbits=0,testheart=0;
 if(!is_heart_key(XK_c)||is_heart_key(XK_x))return 82;
 scs_gamepad_encode(&testpad,0,&testbits,&testheart);
 if(testbits!=0xff||testheart!=1)return 76;
 scs_gamepad_encode(&testpad,1,&testbits,&testheart);
 if(testbits!=0xff||testheart!=0)return 77;
 testpad=(SCSGamepadLogical){.a=1,.b=1};
 scs_gamepad_encode(&testpad,0,&testbits,&testheart);
 if(testbits!=(16|32)||testheart)return 78;
 m.r[0x1e]=1;if(rd(&m,0x3fde)!=1)return 79;
 wr(&m,0x3fde,0);if(rd(&m,0x3fde)!=1)return 80;
 m.r[0x1e]=0;if(rd(&m,0x3fde)!=0)return 81;
 m.vsize=8192;
 setmode(&m,6);
 setmode(&m,7);
 if(m.r[0]!=6||!m.mode_error||rd(&m,0x3fd5)!=8)return 30;
 wr(&m,0x3fc1,7);
 if(m.r[1])return 31;
 
 if(!loadrom(&m,"examples/hello.scs"))return 32;
 runframe(&m);
 if(!m.halt||m.vram[0]!='H'||m.vram[3]!=2)return 33;
 render(&m);
 if(m.pix[7*W+8]!=m.pal[0xe2])return 34;
 m.vram[3]=3;
 m.frames=30;
 render(&m);
 if(m.pix[7*W+8]!=m.pal[0])return 35;
 
 if(!loadrom(&m,"examples/mapper-test.scs"))return 36;
 if(rd(&m,0x4000)!=0||rd(&m,0x8000)!=1||rd(&m,0xc000)!=3)return 37;
 wr(&m,0x3fd9,2);
 if(rd(&m,0x4000)!=2||rd(&m,0x3fd8)!=0x12||rd(&m,0x3fd8)!=0x34||rd(&m,0x3fd8)!=255)return 38;
 if(loadrom(&m,"examples/bad-test.scs"))return 39;
 
 tape_new(&m);
 if(!loadrom(&m,"examples/tape.scs"))return 40;
 runframe(&m);
 if(m.tsize!=18||memcmp(m.tape,"SAKURIEL TAPE TEST",18))return 41;
 char tmp[]="/tmp/scs-cas-XXXXXX";
 int fd=mkstemp(tmp);
 if(fd<0)return 42;
 close(fd);
 int ok=tape_save(&m,tmp)&&tape_load(&m,tmp);
 unlink(tmp);
 if(!ok||m.trecord||m.tpos||m.tsize!=18)return 43;
 if(!loadrom(&m,"examples/tape.scs"))return 44;
 runframe(&m);
 if(m.vram[0]!='S'||m.vram[4]!='A')return 45;
 
 if(!loadrom(&m,"examples/maxia.scs"))return 46;
 runframe(&m);
 if(!m.halt||m.busy||m.depth[30*128+60]!=20||!(m.vram[(30*128+60)/2]&0xf0))return 47;
 
 m.vsize=65536;
 demo(&m,16);
 memset(m.vram,0,64000);
 m.vram[0]=0xe0>>2;
 m.vram[1]=(0xe0&3)<<6;
 render(&m);
 if(m.pix[0]!=m.pal[0xe0])return 48;
 m.bw=1;
 palette(&m);
 for(int i=0;
 i<256;
 i++)if(m.pal[i]!=m.pal[i&224])return 49;
 
 puts("PASS: .scs boot/CRC, mapper banks/CHR, 8 KiB limit, controller heart input, text attributes, raw .cas, Maxia triangle, MIM direct color, B/W");
 return 0;
 
}
static int chrtest(void){
 init(&m);m.vsize=8192;setmode(&m,3);m.chrsize=32768;
 memset(m.chr,0,m.chrsize);
 /* Tile $12C (300) in bank 0 uses x=0; bank 1 uses x=1. */
 m.chr[(300-256)*16]=0x80;
 m.chr[16384+(300-256)*16]=0x40;
 /* Tile $2BC (700) in the same shared bank uses x=1 for a sprite. */
 m.chr[(700-256)*16]=0x40;
 m.vram[0x1000]=300&255;m.vram[0x1001]=0x08; /* 10-bit BG tile ID 300 */
 m.vram[0x1e41]=224;m.vram[0x1e59]=160;
 uint8_t *sp=m.vram+0x1800;sp[0]=16;sp[1]=0;sp[2]=700&255;sp[3]=1;
 m.vram[0x1e80]=2; /* sprite 0 high tile bits = 2 -> tile 700 */
 render(&m);
 if(m.pix[0]!=m.pal[224]||m.pix[1]!=m.pal[0])return 90;
 if(m.pix[16]!=m.pal[0]||m.pix[17]!=m.pal[160])return 91;
 /* Both high tile bits are available: ID $3FF (1023). */
 m.vram[0x1000]=255;m.vram[0x1001]=0x18;m.chr[(1023-256)*16]=0x20;render(&m);
 if(m.pix[2]!=m.pal[224])return 97;
 m.vram[0x1000]=300&255;m.vram[0x1001]=0x08;
 /* Bank register is write-only; VRAM_SIZE remains readable at the same port. */
 wr(&m,0x3fd5,1);if(rd(&m,0x3fd5)!=8||m.r[0x15]!=1)return 92;
 render(&m);
 if(m.pix[0]!=m.pal[0]||m.pix[1]!=m.pal[224])return 93;
 /* Banks wrap by the number of 16 KiB pages in the cartridge CHR ROM. */
 wr(&m,0x3fd5,5);if(m.r[0x15]!=1)return 94;
 /* The legacy 256-tile writable pattern area is still functional. */
 m.chrsize=0;setmode(&m,3);m.vram[0]=0x80;m.vram[0x1000]=0;m.vram[0x1001]=0;m.vram[0x1e41]=224;render(&m);
 if(m.pix[0]!=m.pal[224])return 95;
 /* Mode 2 uses the same extended IDs with its 1-bpp, 8-byte pattern size. */
 m.chrsize=16384;m.r[0x15]=0;memset(m.chr,0,m.chrsize);m.chr[(300-256)*8]=0x80;setmode(&m,2);
 m.vram[0x1000]=44;m.vram[0x1001]=8;m.vram[0x1e41]=224;render(&m);
 if(m.pix[0]!=m.pal[224])return 96;
 puts("PASS: shared 10-bit Mode 2/3 character IDs, VRAM+CHR patterns, sprite high-ID table and CHR banking");
 return 0;
}
static int tinytest(void){
 for(int k=2;k<=8;k*=2)for(int raw=0;raw<=1;raw++){
  char path[80];snprintf(path,sizeof path,"examples/tiny%d.%s",k,raw?"rom":"scs");
  m.vsize=8192;if(!loadrom(&m,path))return 50;
  unsigned base=65536-k*1024;
  if(m.pc!=base||rd(&m,base-1)!=255||rd(&m,base)!=0x78||rd(&m,0xfffc)!=(base&255)||rd(&m,0xfffd)!=(base>>8))return 51;
  runframe(&m);if(!m.halt||m.ram[0x10]!=0x5a||m.r[0]!=1||m.vram[0]!='T')return 52;
 }
 puts("PASS: 2, 4 and 8 KiB raw ROM and .scs cartridges boot on 8 KiB VRAM");return 0;
}
static void sr(unsigned i,unsigned v){wr(&m,0x3feb,i);wr(&m,0x3fec,v);}
static int sastest(void){init(&m);uint32_t orig[256];memcpy(orig,m.pal,sizeof orig);m.inner=0;palette(&m);for(int i=0;i<256;i++){if((i&31)>=16&&m.pal[i]!=orig[i])return 60;if((i&31)<16&&m.pal[i]!=orig[i&224])return 61;}m.inner=.42;m.outer=0;palette(&m);for(int i=0;i<256;i++)if((i&31)<16&&m.pal[i]!=orig[i])return 62;
 sas_reset(&m);sr(20,0x80);sr(21,0xbb);sr(22,4);sr(23,128);sr(24,15);sr(25,3);sr(26,0x1b);if(rd(&m,0x3fed)!=63)return 63; sas_tick(&m,292);if(m.sas.level!=116)return 64;sas_tick(&m,292);if(m.sas.level!=112)return 65;sas_tick(&m,292);if(m.sas.level!=116)return 66;sas_tick(&m,292);if(m.sas.level!=128||rd(&m,0x3fed)!=64)return 67;sas_tick(&m,292);sr(27,0);if(rd(&m,0x3fec)!=2)return 68;sas_tick(&m,292);if(rd(&m,0x3fec)!=3)return 69;
 tape_new(&m);wr(&m,0x3fdc,42);if(!m.tdirty||m.tsize!=1)return 70;char tmp[]="/tmp/scs-dirty-XXXXXX";int fd=mkstemp(tmp);if(fd<0)return 71;close(fd);int ok=tape_save(&m,tmp);unlink(tmp);if(!ok||m.tdirty)return 72;
 if(!loadrom(&m,"examples/sas.scs"))return 73;
 runframe(&m);if(m.sas.count<790||m.sas.count>810)return 74;int min=0,max=0;for(unsigned i=0;i<m.sas.count;i++){if(m.sas.pcm[i]<min)min=m.sas.pcm[i];if(m.sas.pcm[i]>max)max=m.sas.pcm[i];}if(min>=0||max<=0||!m.sas.used)return 75;puts("PASS: independent saturation, SAS DPCM exact codes and FIFO, mixed six-channel audio, cassette dirty tracking");return 0;}
static int test(void){init(&m);for(int i=0;i<20;i++){demo(&m,i);render(&m);int diff=0;for(int j=1;j<W*H;j++)if(m.pix[j]!=m.pix[0]){diff=1;break;}if(!diff){printf("mode %X blank\n",i);return 1;}}wr(&m,0x3fc1,7);wr(&m,0x2000,0x57);if(m.vram[0xe000]!=0x57)return 2;wr(&m,0x4000,0);wr(&m,0x3fff,0x98);if(m.vram[0xffff]!=0x98)return 3;wr(&m,0x4000,1);uint8_t code[]={0xa9,0x12,0x69,0x34,0x85,0x10,0xa2,0x03,0xca,0xd0,0xfd,0x64,0x11,0xa9,0x05,0x1a,0x85,0x12,0xdb};memcpy(m.rom,code,sizeof code);reset(&m);for(int i=0;i<100&&!m.halt;i++)step(&m);if(m.ram[0x10]!=0x46||m.ram[0x12]!=6||m.x||!m.halt)return 4;if(!loadrom(&m,"examples/demo.rom"))return 5;for(int i=0;i<100000&&!m.halt;i++)step(&m);if(!m.halt||m.r[0]!=15||m.vram[0x100]!=1||m.vram[0x1eff]!=30)return 6;puts("PASS: 20 mode previews, VRAM bank and overlay, CPU smoke test, cartridge boot and pixel writes");int rc=extra_test();if(rc)return rc;rc=chrtest();if(rc)return rc;rc=newtest();if(rc)return rc;rc=tinytest();return rc?rc:sastest();}
static char cartpath[4096],pathbuf[4096],notice[160],cfgpath[4096];static char linkpeer[64]="127.0.0.1";
static int quickstate_path(char *out,size_t cap){const char *base=cartpath[0]?cartpath:"scs-quick";int n=snprintf(out,cap,"%s.state",base);return n>0&&(size_t)n<cap;}
static int menu=0,prompt=0,pause_settings=1,host_sound=1,discard=0,quit_warning=0;
static void config_load(void){const char *base=getenv("XDG_CONFIG_HOME"),*home=getenv("HOME");int n;if(base&&*base)n=snprintf(cfgpath,sizeof cfgpath,"%s/scs-emulator.conf",base);else if(home&&*home)n=snprintf(cfgpath,sizeof cfgpath,"%s/.config/scs-emulator.conf",home);else return;if(n<0||n>=(int)sizeof cfgpath){cfgpath[0]=0;return;}FILE*f=fopen(cfgpath,"r");if(!f)return;unsigned v,b;double i,o;int pause,sound;if(fscanf(f,"SCS04 %u %u %lf %lf %d %d",&v,&b,&i,&o,&pause,&sound)==6&&(v==8||v==16||v==32||v==64)&&b<=1&&isfinite(i)&&isfinite(o)&&i>=0&&i<=1&&o>=0&&o<=1&&(pause==0||pause==1)&&(sound==0||sound==1)){m.vsize=v*1024;m.bw=b;m.inner=i;m.outer=o;pause_settings=pause;host_sound=sound;palette(&m);}fclose(f);}
static void config_save(void){if(!cfgpath[0])return;char dir[4096],tmp[4120];snprintf(dir,sizeof dir,"%s",cfgpath);char*slash=strrchr(dir,'/');if(slash){*slash=0;if(*dir)mkdir(dir,0700);}snprintf(tmp,sizeof tmp,"%s.XXXXXX",cfgpath);int fd=mkstemp(tmp);if(fd<0)return;FILE*f=fdopen(fd,"w");if(!f){close(fd);unlink(tmp);return;}int ok=fprintf(f,"SCS04 %u %u %.2f %.2f %d %d\n",m.vsize/1024,m.bw,m.inner,m.outer,pause_settings,host_sound)>0;ok=fclose(f)==0&&ok;if(ok&&rename(tmp,cfgpath)==0)return;unlink(tmp);}
static void recolor(void){palette(&m);if(!(m.r[0x10]&1))render(&m);}
static void eject(void){if(m.tdirty&&!discard){discard=1;snprintf(notice,sizeof notice,"Unsaved tape! Save .cas or click Eject again to discard.");return;}m.tmounted=m.trecord=m.tdirty=0;m.tpos=m.tsize=0;discard=0;snprintf(notice,sizeof notice,"Tape ejected");}

static void cyclemode(int dir){int k=m.r[0];for(int i=0;i<20;i++){k=(k+20+dir)%20;if(modebytes(k)<=m.vsize){demo(&m,k);return;}}}
static void change_vram(unsigned n){if(n==m.vsize)return;if(m.cart&&n<m.min_vram*1024){snprintf(notice,sizeof notice,"Cartridge requires %u KiB",m.min_vram);return;}unsigned old=m.vsize;m.vsize=n;if(m.cart&&cartpath[0]){if(!loadrom(&m,cartpath)){m.vsize=old;snprintf(notice,sizeof notice,"Cannot restart cartridge");return;}}else demo(&m,modebytes(m.r[0])<=n?m.r[0]:0);snprintf(notice,sizeof notice,"VRAM: %u KiB (reset)",n/1024);}
static int connect_link(const char *peer){
 const char *bindip=getenv("SCS_LINK_BIND");
 if(!bindip)bindip=!strcmp(peer,"127.0.0.1")?"127.0.0.1":"0.0.0.0";
 if(strlen(peer)>=sizeof linkpeer||!link_open(bindip,peer)){snprintf(notice,sizeof notice,"Cannot open link: check IPv4 address / UDP port 40405");return 0;}
 snprintf(linkpeer,sizeof linkpeer,"%s",peer);m.r[7]=0;snprintf(notice,sizeof notice,"SPS link configured (controller 2 reserved)");return 1;
}
static int menukey(KeySym ks,const char*b,int n){if(ks!=XK_e)discard=0;if(ks==XK_F8){prompt=0;menu=!menu;return 1;}if(prompt){size_t len=strlen(pathbuf);if(ks==XK_Escape){prompt=0;return 1;}if(ks==XK_BackSpace){if(len)pathbuf[len-1]=0;return 1;}if(ks==XK_Return){if(prompt==4){connect_link(pathbuf);prompt=0;return 1;}if(prompt==2&&m.tdirty){snprintf(notice,sizeof notice,"Save or eject the unsaved tape first");prompt=0;return 1;}int ok=prompt==1?loadrom(&m,pathbuf):prompt==2?tape_load(&m,pathbuf):tape_save(&m,pathbuf);if(ok&&prompt==1){snprintf(cartpath,sizeof cartpath,"%s",pathbuf);}snprintf(notice,sizeof notice,"%s",ok?"Operation completed":"Operation failed: check path, format or VRAM");prompt=0;return 1;}if(n>0&&len+(size_t)n<sizeof pathbuf){memcpy(pathbuf+len,b,n);pathbuf[len+n]=0;}return 1;}if(!menu)return 0;if(ks==XK_Escape){menu=0;return 1;}if(ks>=XK_1&&ks<=XK_4)change_vram(8192u<<(ks-XK_1));else if(ks==XK_b){m.bw=!m.bw;recolor();}else if(ks==XK_i||ks==XK_k){m.inner+=ks==XK_i?.02:-.02;if(m.inner<0)m.inner=0;if(m.inner>1)m.inner=1;recolor();}else if(ks==XK_o||ks==XK_l){m.outer+=ks==XK_o?.02:-.02;if(m.outer<0)m.outer=0;if(m.outer>1)m.outer=1;recolor();}else if(ks==XK_d){m.bw=0;m.inner=.42;m.outer=.82;recolor();}else if(ks==XK_c||ks==XK_t||ks==XK_s){prompt=ks==XK_c?1:ks==XK_t?2:3;pathbuf[0]=0;}else if(ks==XK_n){if(m.tmounted){snprintf(notice,sizeof notice,"Eject current tape first (save if needed)");}else{tape_new(&m);snprintf(notice,sizeof notice,"New recording cassette");}}else if(ks==XK_r){m.tpos=0;}else if(ks==XK_w){if(m.tmounted)m.trecord=!m.trecord;}else if(ks==XK_e)eject();else if(ks==XK_p){pause_settings=!pause_settings;if(pause_settings)audio_pause();}else if(ks==XK_j){prompt=4;snprintf(pathbuf,sizeof pathbuf,"%s",linkpeer);}else if(ks==XK_u){link_close();snprintf(notice,sizeof notice,"SPS link disconnected; controller 2 available");}else if(ks==XK_m){host_sound=!host_sound;if(!host_sound)audio_pause();}return 1;}
/* Independent host-side settings window; never draws over the SVS screen. */
enum { SW=560, SH=510 };
static unsigned long gui_color(Display*d,const char*name){XColor c,exact;return XAllocNamedColor(d,DefaultColormap(d,DefaultScreen(d)),name,&c,&exact)?c.pixel:BlackPixel(d,DefaultScreen(d));}
static unsigned long bg,fg,muted,accent,buttonbg,white,outline;
static void gui_text(Display*d,Window w,GC g,int x,int y,const char*t,unsigned long col){XSetForeground(d,g,col);XDrawString(d,w,g,x,y,t,strlen(t));}
static void gui_rect(Display*d,Window w,GC g,int x,int y,int width,int height,unsigned long col){XSetForeground(d,g,col);XFillRectangle(d,w,g,x,y,width,height);}
static void gui_button(Display*d,Window w,GC g,int x,int y,int width,const char*t,int active){gui_rect(d,w,g,x,y,width,28,active?accent:buttonbg);XSetForeground(d,g,outline);XDrawRectangle(d,w,g,x,y,width-1,27);gui_text(d,w,g,x+8,y+18,t,active?white:fg);}
static void gui_slider(Display*d,Window w,GC g,int y,double val,const char*label){char t[64];snprintf(t,sizeof t,"%s  %.2f",label,val);gui_text(d,w,g,20,y+4,t,fg);gui_rect(d,w,g,222,y-3,306,6,outline);gui_rect(d,w,g,222,y-3,(int)(306*val),6,accent);gui_rect(d,w,g,217+(int)(306*val),y-10,11,20,accent);}
static void settings_draw(Display*d,Window w,GC g){
 char t[180];gui_rect(d,w,g,0,0,SW,SH,bg);
 gui_text(d,w,g,20,25,"SCS SETTINGS",fg);gui_text(d,w,g,340,25,pause_settings?"Emulation paused while open":"Emulation continues live",muted);
 gui_text(d,w,g,20,52,"Video RAM (changes reset cartridge)",fg);
 for(int i=0;i<4;i++){snprintf(t,sizeof t,"%u KiB",8u<<i);gui_button(d,w,g,20+130*i,61,120,t,m.vsize==(8192u<<i));}
 gui_text(d,w,g,20,114,"Output",fg);gui_button(d,w,g,100,94,100,"Color",!m.bw);gui_button(d,w,g,210,94,100,"B/W",m.bw);gui_button(d,w,g,360,94,180,"Factory defaults",0);
 gui_slider(d,w,g,145,m.inner,"Inner saturation");gui_slider(d,w,g,175,m.outer,"Outer saturation");
 gui_text(d,w,g,20,209,"Cartridge and raw cassette",fg);
 gui_button(d,w,g,20,220,166,"Open cartridge...",0);gui_button(d,w,g,196,220,166,"Load .cas...",0);gui_button(d,w,g,372,220,168,"Save .cas...",0);
 gui_button(d,w,g,20,258,120,"New tape",0);gui_button(d,w,g,150,258,120,m.trecord?"Recording ON":"Protected",m.trecord);gui_button(d,w,g,280,258,120,"Rewind",0);gui_button(d,w,g,410,258,130,"Eject",0);
 snprintf(t,sizeof t,"Tape: %s | %s | %u / %u bytes",m.tmounted?"inserted":"empty",m.tdirty?"UNSAVED":m.trecord?"record enabled":"protected",m.tpos,m.tsize);gui_text(d,w,g,20,306,t,muted);
 gui_text(d,w,g,20,330,notice,fg);
 if(prompt){gui_text(d,w,g,20,352,prompt==1?"Cartridge path (.scs / .rom):":prompt==2?"Load cassette path (.cas):":prompt==4?"SPS peer IPv4 (trusted LAN or 127.0.0.1):":"Save cassette path (.cas):",fg);gui_rect(d,w,g,20,359,520,27,white);XSetForeground(d,g,accent);XDrawRectangle(d,w,g,20,359,519,26);size_t len=strlen(pathbuf),fit=82;const char*tail=pathbuf+(len>fit?len-fit:0);gui_text(d,w,g,26,377,tail,fg);XSetForeground(d,g,accent);int cursor=26+(int)strlen(tail)*6;XDrawLine(d,w,g,cursor,364,cursor,380);gui_button(d,w,g,20,400,120,"Confirm",1);gui_button(d,w,g,150,400,120,"Cancel",0);}
 else {gui_button(d,w,g,20,345,240,pause_settings?"Pause in settings: ON":"Pause in settings: OFF",pause_settings);gui_button(d,w,g,280,345,260,host_sound?"Host audio: ON":"Host audio: OFF",host_sound);gui_text(d,w,g,20,390,"F8 or Escape closes settings. P: pause option, M: mute.",muted);}
 gui_button(d,w,g,420,400,120,"Close",0);
 snprintf(t,sizeof t,"SPS Rev. E link: %s",link_enabled()?linkpeer:"disconnected");gui_text(d,w,g,20,454,t,fg);
 if(!prompt){gui_button(d,w,g,20,465,240,"Connect / change SPS peer...",link_enabled());gui_button(d,w,g,280,465,260,"Disconnect (restore pad 2)",0);}

}
static int inrect(int x,int y,int a,int b,int w,int h){return x>=a&&x<a+w&&y>=b&&y<b+h;}
static void gui_set_slider(int x,int which){double v=(x-222)/306.0;if(v<0)v=0;if(v>1)v=1;v=(int)(v*100+.5)/100.0;if(which==1)m.inner=v;else m.outer=v;recolor();}
static int drag=0;
static void settings_click(int x,int y){
 KeySym k=NoSymbol;
 if(inrect(x,y,420,400,120,28)){prompt=0;menu=0;return;}
 if(prompt){if(inrect(x,y,20,400,120,28))k=XK_Return;else if(inrect(x,y,150,400,120,28))k=XK_Escape;else return;}
 else if(y>=61&&y<89){for(int i=0;i<4;i++)if(inrect(x,y,20+130*i,61,120,28))k=XK_1+i;}
 else if(inrect(x,y,100,94,100,28)){if(m.bw)k=XK_b;}
 else if(inrect(x,y,210,94,100,28)){if(!m.bw)k=XK_b;}
 else if(inrect(x,y,360,94,180,28))k=XK_d;
 else if(x>=211&&x<=540&&((y>=133&&y<=157)||(y>=163&&y<=187))){drag=y<160?1:2;gui_set_slider(x,drag);}
 else if(inrect(x,y,20,465,240,28))k=XK_j;else if(inrect(x,y,280,465,260,28))k=XK_u;
 else if(inrect(x,y,20,220,166,28))k=XK_c;
 else if(inrect(x,y,196,220,166,28))k=XK_t;
 else if(inrect(x,y,372,220,168,28))k=XK_s;
 else if(inrect(x,y,20,258,120,28))k=XK_n;
 else if(inrect(x,y,150,258,120,28))k=XK_w;
 else if(inrect(x,y,280,258,120,28))k=XK_r;
 else if(inrect(x,y,410,258,130,28))k=XK_e;else if(inrect(x,y,20,345,240,28))k=XK_p;else if(inrect(x,y,280,345,260,28))k=XK_m;
 if(k!=NoSymbol)menukey(k,"",0);
}
static void settings_visibility(Display*d,Window sw,Window mainwin,int show){if(show){if(pause_settings)audio_pause();XMapRaised(d,sw);XFlush(d);}else{config_save();drag=0;XUnmapWindow(d,sw);XMapRaised(d,mainwin);}}
static void lewrite(FILE*f,unsigned n,unsigned size){while(size--){fputc(n&255,f);n>>=8;}}
static int export_audio(const char*cart,const char*frames,const char*out){char*end;long n=strtol(frames,&end,10);if(*end||n<1||n>36000){fprintf(stderr,"Frame count must be 1–36000\n");return 1;}init(&m);if(!loadrom(&m,cart)){fprintf(stderr,"Invalid cartridge\n");return 1;}FILE*f=fopen(out,"wb");if(!f)return 1;fwrite("RIFF",1,4,f);lewrite(f,0,4);fwrite("WAVEfmt ",1,8,f);lewrite(f,16,4);lewrite(f,1,2);lewrite(f,1,2);lewrite(f,48000,4);lewrite(f,96000,4);lewrite(f,2,2);lewrite(f,16,2);fwrite("data",1,4,f);lewrite(f,0,4);unsigned count=0;while(n--){runframe(&m);for(unsigned i=0;i<m.sas.count;i++)lewrite(f,(uint16_t)m.sas.pcm[i],2);count+=m.sas.count;m.sas.count=0;}int ok=!ferror(f)&&fseek(f,4,SEEK_SET)==0;if(ok){lewrite(f,36+2*count,4);ok=fseek(f,40,SEEK_SET)==0;if(ok)lewrite(f,2*count,4);}ok=!ferror(f)&&ok;return fclose(f)==0&&ok?0:1;}
int main(int argc,char**argv){if(argc==5&&!strcmp(argv[1],"--wav"))return export_audio(argv[2],argv[3],argv[4]);if(argc>1&&!strcmp(argv[1],"--test"))return test();if(argc>1&&!strcmp(argv[1],"--list-gamepads"))return scs_gamepad_list();init(&m);config_load();const char *peer=getenv("SCS_LINK_PEER");if(peer&&!connect_link(peer)){fprintf(stderr,"%s\n",notice);return 1;}if(argc>1){if(!loadrom(&m,argv[1])){fprintf(stderr,"Invalid cartridge or insufficient VRAM\n");return 1;}snprintf(cartpath,sizeof cartpath,"%s",argv[1]);}Display*d=XOpenDisplay(NULL);if(!d){fprintf(stderr,"No X11 display (run on desktop or XWayland).\n");return 1;}int s=DefaultScreen(d),ww=768,hh=600;Window win=XCreateSimpleWindow(d,RootWindow(d,s),0,0,ww,hh,0,0,0);XSelectInput(d,win,ExposureMask|KeyPressMask|KeyReleaseMask|StructureNotifyMask|FocusChangeMask|PointerMotionMask|ButtonPressMask|ButtonReleaseMask);Atom wm_close=XInternAtom(d,"WM_DELETE_WINDOW",False);XSetWMProtocols(d,win,&wm_close,1);XMapWindow(d,win);GC gc=XCreateGC(d,win,0,NULL);
 bg=gui_color(d,"#f4f5f7");fg=gui_color(d,"#20242a");muted=gui_color(d,"#59636e");accent=gui_color(d,"#a04479");buttonbg=gui_color(d,"#e8ebef");white=WhitePixel(d,s);outline=gui_color(d,"#9ba4af");
 Window sw=XCreateSimpleWindow(d,RootWindow(d,s),100,100,SW,SH,0,outline,bg);
 XStoreName(d,sw,"SCS 0.7.1 - Settings");XSetWMProtocols(d,sw,&wm_close,1);XSetTransientForHint(d,sw,win);
 XSizeHints hints={0};hints.flags=PMinSize|PMaxSize;hints.min_width=hints.max_width=SW;hints.min_height=hints.max_height=SH;XSetWMNormalHints(d,sw,&hints);
 XSelectInput(d,sw,ExposureMask|KeyPressMask|ButtonPressMask|ButtonReleaseMask|Button1MotionMask|StructureNotifyMask);
 GC sgc=XCreateGC(d,sw,0,NULL);if(!getenv("SCS_NO_AUDIO")&&!audio_open())fprintf(stderr,"SAS: audio device unavailable; emulation continues silently.\n");
 SCSGamepadSystem gamepads;scs_gamepad_init(&gamepads);
 XImage*im=NULL;int running=1,paused=0,frame=0;struct timespec next;clock_gettime(CLOCK_MONOTONIC,&next);int vx=0,vy=0,vw=ww,vh=hh;uint8_t kb[2]={0},heart_key=0,gamepad_bits[2]={0},gamepad_heart=0;while(running){while(XPending(d)){XEvent e;XNextEvent(d,&e);
 if(e.xany.window==sw){
  if(e.type==ClientMessage&&(Atom)e.xclient.data.l[0]==wm_close){menu=prompt=0;}
  else if(e.type==KeyPress){KeySym ks;char b[64];int n=XLookupString(&e.xkey,b,sizeof b,&ks,NULL);menukey(ks,b,n);}
  else if(e.type==ButtonPress&&e.xbutton.button==Button1)settings_click(e.xbutton.x,e.xbutton.y);
  else if(e.type==ButtonRelease)drag=0;
  else if(e.type==MotionNotify&&drag)gui_set_slider(e.xmotion.x,drag);
  if(menu)settings_draw(d,sw,sgc);else if(e.type!=UnmapNotify&&e.type!=ConfigureNotify)settings_visibility(d,sw,win,0);
  continue;
 }
 if(e.xany.window!=win)continue;
 if(e.type==ClientMessage&&(Atom)e.xclient.data.l[0]==wm_close){if(m.tdirty&&!quit_warning){quit_warning=1;menu=1;heart_key=0;snprintf(notice,sizeof notice,"Unsaved cassette: save or close main window again to discard");settings_visibility(d,sw,win,1);settings_draw(d,sw,sgc);}else running=0;}else if(e.type==ConfigureNotify){ww=e.xconfigure.width;hh=e.xconfigure.height;if(im){XDestroyImage(im);im=NULL;}}else if(e.type==FocusOut){kb[0]=kb[1]=m.r[10]=heart_key=0;}else if(e.type==KeyPress||e.type==KeyRelease){KeySym ks;char b[16];int n=XLookupString(&e.xkey,b,sizeof b,&ks,NULL),down=e.type==KeyPress;if(down&&ks==XK_F8){menu=!menu;prompt=0;kb[0]=kb[1]=m.r[10]=heart_key=0;settings_visibility(d,sw,win,menu);continue;}if(menu)continue;KeySym base=XLookupKeysym(&e.xkey,0);if(is_heart_key(base))heart_key=down;int bit=base==XK_Up?1:base==XK_Down?2:base==XK_Left?4:base==XK_Right?8:base==XK_z?16:base==XK_x?32:base==XK_Return?64:base==XK_Shift_R?128:0;if(bit){if(down)kb[0]|=bit;else kb[0]&=~bit;}int bit2=base==XK_w?1:base==XK_s?2:base==XK_a?4:base==XK_d?8:base==XK_f?16:base==XK_g?32:base==XK_t?64:base==XK_r?128:0;if(bit2){if(down)kb[1]|=bit2;else kb[1]&=~bit2;}if(!down)continue;if(ks==XK_Escape){if(m.tdirty&&!quit_warning){quit_warning=1;menu=1;heart_key=0;snprintf(notice,sizeof notice,"Unsaved cassette: save or close main window again to discard");settings_visibility(d,sw,win,1);settings_draw(d,sw,sgc);}else running=0;}else if(ks==XK_F1)cyclemode(-1);else if(ks==XK_F2)cyclemode(1);else if(ks==XK_F3)demo(&m,m.r[0]);else if(ks==XK_F4&&cartpath[0]){if(loadrom(&m,cartpath)){paused=0;audio_pause();}else fprintf(stderr,"Cannot restart cartridge\n");}else if(ks==XK_F5){paused=!paused;if(paused)audio_pause();}else if(ks==XK_F6&&m.cart){paused=1;step(&m);memcpy(m.pix,m.scan,sizeof m.pix);}else if(ks==XK_F7&&m.cart){paused=1;runframe(&m);}else if(ks==XK_F9){char sp[4200];if(quickstate_path(sp,sizeof sp)&&state_save(&m,sp))snprintf(notice,sizeof notice,"Quick state saved");else snprintf(notice,sizeof notice,"Quick state save failed");fprintf(stderr,"%s\n",notice);}else if(ks==XK_F10){char sp[4200];if(quickstate_path(sp,sizeof sp)&&state_load(&m,sp)){audio_pause();snprintf(notice,sizeof notice,"Quick state loaded");}else snprintf(notice,sizeof notice,"Quick state load failed");fprintf(stderr,"%s\n",notice);}else if(n>0)key(&m,b[0]);}else if(e.type==MotionNotify){viewport(ww,hh,&vx,&vy,&vw,&vh);int x=(e.xmotion.x-vx)*256/vw,y=(e.xmotion.y-vy)*200/vh;m.r[8]=x<0?0:x>255?255:x;m.r[9]=y<0?0:y>199?199:y;}else if(e.type==ButtonPress||e.type==ButtonRelease){int b=e.xbutton.button;if(b>=1&&b<=3){if(e.type==ButtonPress)m.r[10]|=1<<(b-1);else m.r[10]&=~(1<<(b-1));}}}if(!running)break;if(!m.tdirty)quit_warning=0;scs_gamepad_poll(&gamepads,gamepad_bits,&gamepad_heart);for(int i=0;i<2;i++)m.r[6+i]=(menu||(i==1&&link_enabled()))?0:(uint8_t)(kb[i]|gamepad_bits[i]);m.r[0x1e]=(!menu&&(heart_key||gamepad_heart))?1:0;link_poll();if(!menu||!pause_settings){if(m.cart&&!paused)runframe(&m);else if(!m.cart){m.frames++;render(&m);}}audio_flush(&m,host_sound&&!paused&&(!menu||!pause_settings));viewport(ww,hh,&vx,&vy,&vw,&vh);if(!im){im=XCreateImage(d,DefaultVisual(d,s),DefaultDepth(d,s),ZPixmap,0,NULL,ww,hh,32,0);if(!im){fprintf(stderr,"Cannot allocate image\n");break;}im->data=calloc(im->bytes_per_line,hh);if(!im->data){fprintf(stderr,"Cannot allocate framebuffer\n");break;}}for(int y=0;y<hh;y++)for(int x=0;x<ww;x++){uint32_t p=(x>=vx&&x<vx+vw&&y>=vy&&y<vy+vh)?m.pix[((y-vy)*H/vh)*W+(x-vx)*W/vw]:0;if(im->bits_per_pixel==32&&im->byte_order==LSBFirst&&im->red_mask==0xff0000&&im->green_mask==0xff00&&im->blue_mask==0xff)((uint32_t*)(im->data+y*im->bytes_per_line))[x]=p;else XPutPixel(im,x,y,component((p>>16)&255,im->red_mask)|component((p>>8)&255,im->green_mask)|component(p&255,im->blue_mask));}XPutImage(d,win,gc,im,0,0,0,0,ww,hh);if(frame%15==0){char title[128];snprintf(title,sizeof title,"SCS 0.7.1 | Mode %X | %s | PC %04X | F8 Settings | F9/F10 State",m.r[0],m.cart?(paused?"paused":m.halt?"CPU stopped":"cartridge"):"preview",m.pc);XStoreName(d,win,title);}XFlush(d);frame++;next.tv_nsec+=16655714;if(next.tv_nsec>=1000000000){next.tv_sec++;next.tv_nsec-=1000000000;}clock_nanosleep(CLOCK_MONOTONIC,TIMER_ABSTIME,&next,NULL);}if(im)XDestroyImage(im);XFreeGC(d,sgc);XDestroyWindow(d,sw);XFreeGC(d,gc);XDestroyWindow(d,win);XCloseDisplay(d);config_save();audio_close();scs_gamepad_shutdown(&gamepads);link_close();return 0;}
