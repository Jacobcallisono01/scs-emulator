#ifndef SCS_H
#define SCS_H
#include <stdint.h>
#include <stddef.h>
#define W 256
#define H 200
#define LINE_CYCLES 890
#define ACTIVE_CYCLES 640
#define FRAME_LINES 262
#define FRAME_CYCLES (LINE_CYCLES*FRAME_LINES)
#define C 1
#define Z 2
#define I 4
#define D 8
#define B 16
#define U 32
#define V 64
#define N 128
typedef struct {uint8_t reg[28],index,fifo[64];unsigned head,used,sub,underrun,level,dphase,phase[5],lfsr,count;uint64_t clock;int16_t pcm[2048];} SAS;
typedef struct { SAS sas; unsigned vsize,prgsize,chrsize,mapper,flags,min_vram,legacy,mode_error; uint8_t prg[4194304],chr[4194304],tape[4194304],depth[51200],job[10]; unsigned tsize,tpos,tmounted,trecord,tdirty,busy,command,bw; double inner,outer; uint8_t ram[8192],vram[65536],rom[49152],r[64]; uint8_t a,x,y,s,p,io,halt,wait,cart,irq,nmi; uint16_t pc; uint64_t cycles; uint32_t pix[W*H],pal[256]; uint8_t keys[32],kh,kt; uint16_t line,phase; uint64_t frames; uint8_t raster_on, pending_beam, pending_color, pending_sync, pending_control; uint32_t scan[W*H], completed[W*H]; } SCS;
uint8_t rd(SCS*,uint16_t); void wr(SCS*,uint16_t,uint8_t); void reset(SCS*); int step(SCS*); void init(SCS*); void render(SCS*); void demo(SCS*,int); int loadrom(SCS*,const char*); void key(SCS*,uint8_t); void setmode(SCS*,uint8_t);
void tick(SCS*,unsigned); void raster_reset(SCS*); void runframe(SCS*); void render_line(SCS*,int,uint32_t*);
void palette(SCS*); unsigned modebytes(unsigned); void maxia_tick(SCS*,unsigned); int tape_load(SCS*,const char*); int tape_save(SCS*,const char*); void tape_new(SCS*);
void sas_reset(SCS*); void sas_tick(SCS*,unsigned); uint8_t sas_read(SCS*,unsigned); void sas_write(SCS*,unsigned,uint8_t);
void audio_close(void); int audio_open(void); void audio_flush(SCS*,int); void audio_pause(void);
int state_save(const SCS*,const char*); int state_load(SCS*,const char*);
#endif
