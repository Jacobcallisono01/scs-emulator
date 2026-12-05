#include "scs.h"
#include <string.h>
/* Provisional line timing: 890 CPU clocks, 640 active, 262 lines.
 * Normal graphics sampled once per line. Beam register writes latch at instruction end. */
static void beginline(SCS*m){
 if(m->line<H)render_line(m,m->line,m->scan+m->line*W);
 if((m->r[0x13]&1)&&m->line==(unsigned)(m->r[0x11]|((m->r[0x12]&1)<<8)))m->irq=1;
 if((m->r[0x13]&2)&&m->line==H)m->nmi=1;
}
void raster_reset(SCS*m){m->line=m->phase=0;m->frames=0;m->pending_beam=m->pending_sync=0;m->r[0x0f]=m->r[0x10]=m->r[0x13]=0;m->raster_on=m->cart;memset(m->scan,0,sizeof m->scan);memset(m->completed,0,sizeof m->completed);if(m->raster_on)beginline(m);}
static void advance(SCS*m,unsigned n){
 m->cycles+=n;maxia_tick(m,n);sas_tick(m,n);if(!m->raster_on)return;
 while(n){unsigned end=m->phase+n;if(end>LINE_CYCLES)end=LINE_CYCLES;unsigned len=end-m->phase;
 if(m->line<H&&(m->r[0x10]&1)&&m->phase<ACTIVE_CYCLES){unsigned x0=(m->phase*W+ACTIVE_CYCLES-1)/ACTIVE_CYCLES,x1=(end*W+ACTIVE_CYCLES-1)/ACTIVE_CYCLES;if(x1>W)x1=W;for(unsigned x=x0;x<x1;x++)m->scan[m->line*W+x]=m->pal[m->r[0x0f]];}
 m->phase=end;n-=len;
 if(end==LINE_CYCLES){m->phase=0;if(++m->line==FRAME_LINES){m->line=0;m->frames++;memcpy(m->completed,m->scan,sizeof m->scan);}beginline(m);}
 }
}
void tick(SCS*m,unsigned n){advance(m,n);if(m->pending_beam&1)m->r[0x0f]=m->pending_color;if(m->pending_beam&2)m->r[0x10]=m->pending_control;m->pending_beam=0;if(m->pending_sync){m->pending_sync=0;if(m->phase)advance(m,LINE_CYCLES-m->phase);}}
void runframe(SCS*m){uint64_t f=m->frames+1;while(m->frames<f){if(m->halt){tick(m,LINE_CYCLES-m->phase);}else step(m);}memcpy(m->pix,m->completed,sizeof m->pix);}
