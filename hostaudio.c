/* Optional ALSA or SDL2 runtime backend; no audio development headers needed. */
#include "scs.h"
#include <dlfcn.h>
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static void *lib,*pcm;
static int (*openpcm)(void**,const char*,int,int),(*params)(void*,int,int,unsigned,unsigned,int,unsigned),(*prepare)(void*),(*closepcm)(void*),(*recover)(void*,int,int),(*drop)(void*);
static long (*writepcm)(void*,const void*,unsigned long);
/* SDL2's public SDL_AudioSpec ABI. Callback=NULL selects queued audio. */
typedef struct {int freq;uint16_t format;uint8_t channels,silence;uint16_t samples,padding;uint32_t size;void (*callback)(void*,uint8_t*,int);void *userdata;} AudioSpec;
static uint32_t dev;
static int sdl_inited;
static int (*sinit)(uint32_t),(*squeue)(uint32_t,const void*,uint32_t);
static void (*squit)(uint32_t),(*sclose)(uint32_t),(*spause)(uint32_t,int),(*sclear)(uint32_t);
static uint32_t (*sopen)(const char*,int,const AudioSpec*,AudioSpec*,int),(*ssize)(uint32_t);
void audio_close(void){if(dev){sclose(dev);dev=0;}if(sdl_inited){squit(16);sdl_inited=0;}if(pcm){closepcm(pcm);pcm=NULL;}if(lib){dlclose(lib);lib=NULL;}}
#define GET(var,name) do{*(void**)(&var)=dlsym(lib,name);if(!var)goto fail;}while(0)
static int alsa_open(void){lib=dlopen("libasound.so.2",RTLD_NOW);if(!lib)return 0;
 GET(openpcm,"snd_pcm_open");GET(params,"snd_pcm_set_params");GET(prepare,"snd_pcm_prepare");GET(closepcm,"snd_pcm_close");GET(recover,"snd_pcm_recover");GET(drop,"snd_pcm_drop");GET(writepcm,"snd_pcm_writei");
 if(openpcm(&pcm,"default",0,1)<0){pcm=NULL;goto fail;}
 if(params(pcm,2,3,1,48000,1,80000)<0)goto fail;
 return 1;
fail:audio_close();return 0;}
static int sdl_open(void){const char*names[]={"libSDL2-2.0.so.0","libSDL2.so","libSDL2-2.0.so",NULL};for(int i=0;names[i]&&!lib;i++)lib=dlopen(names[i],RTLD_NOW);if(!lib)return 0;
 GET(sinit,"SDL_InitSubSystem");GET(squit,"SDL_QuitSubSystem");GET(sopen,"SDL_OpenAudioDevice");GET(sclose,"SDL_CloseAudioDevice");GET(spause,"SDL_PauseAudioDevice");GET(squeue,"SDL_QueueAudio");GET(ssize,"SDL_GetQueuedAudioSize");GET(sclear,"SDL_ClearQueuedAudio");
 if(sinit(16)<0)goto fail;
 sdl_inited=1;
 AudioSpec spec={0};spec.freq=48000;spec.format=0x8010;spec.channels=1;spec.samples=512;
 dev=sopen(NULL,0,&spec,NULL,0);if(!dev)goto fail;spause(dev,0);return 1;
fail:audio_close();return 0;}
#undef GET
int audio_open(void){const char *backend=getenv("SCS_AUDIO_BACKEND");audio_close();if(backend&&!strcmp(backend,"sdl"))return sdl_open();if(backend&&!strcmp(backend,"alsa"))return alsa_open();return alsa_open()||sdl_open();}
void audio_flush(SCS*m,int enabled){if(enabled&&m->sas.count){if(pcm){unsigned done=0;while(done<m->sas.count){long n=writepcm(pcm,m->sas.pcm+done,m->sas.count-done);if(n<=0){if(n<0&&n!=-EAGAIN)recover(pcm,(int)n,1);break;}done+=(unsigned)n;}}else if(dev){/* bound latency, discard stale audio rather than blocking the GUI */if(ssize(dev)>9600)sclear(dev);squeue(dev,m->sas.pcm,m->sas.count*2);}}m->sas.count=0;}
void audio_pause(void){if(pcm){drop(pcm);prepare(pcm);}if(dev)sclear(dev);}
