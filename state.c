#define _POSIX_C_SOURCE 200809L
#include "scs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

#define STATE_VERSION 1u
#define STATE_HEADER_SIZE 48u
#define OFF_PRG ((uint32_t)offsetof(SCS, prg))
#define OFF_CHR ((uint32_t)offsetof(SCS, chr))
#define OFF_TAPE ((uint32_t)offsetof(SCS, tape))
#define OFF_SUFFIX ((uint32_t)offsetof(SCS, depth))
#define SIZE_PRG ((uint32_t)sizeof(((SCS *)0)->prg))
#define SIZE_CHR ((uint32_t)sizeof(((SCS *)0)->chr))
#define SIZE_TAPE ((uint32_t)sizeof(((SCS *)0)->tape))

static void put32(uint8_t *p, uint32_t v) {
    p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); p[2]=(uint8_t)(v>>16); p[3]=(uint8_t)(v>>24);
}
static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
static uint32_t crc_update(uint32_t crc, const uint8_t *p, size_t n) {
    while (n--) {
        crc ^= *p++;
        for (unsigned i=0;i<8;i++) crc=(crc>>1) ^ (0xedb88320u & (uint32_t)-(int32_t)(crc&1));
    }
    return crc;
}
static int write_part(FILE *f, const void *p, size_t n) {
    return !n || fwrite(p,1,n,f)==n;
}

int state_save(const SCS *m, const char *path) {
    if (!m || !path || !*path || m->prgsize>SIZE_PRG || m->chrsize>SIZE_CHR || m->tsize>SIZE_TAPE)
        return 0;
    uint32_t prg_len=m->mapper?m->prgsize:0;
    uint32_t chr_len=m->chrsize;
    uint32_t tape_len=m->tsize;
    uint32_t prefix=OFF_PRG;
    uint32_t suffix=(uint32_t)sizeof(SCS)-OFF_SUFFIX;
    uint64_t total=(uint64_t)prefix+prg_len+chr_len+tape_len+suffix;
    if (total>UINT32_MAX) return 0;

    uint32_t crc=~0u;
    crc=crc_update(crc,(const uint8_t *)m,prefix);
    crc=crc_update(crc,m->prg,prg_len);
    crc=crc_update(crc,m->chr,chr_len);
    crc=crc_update(crc,m->tape,tape_len);
    crc=crc_update(crc,(const uint8_t *)m+OFF_SUFFIX,suffix);
    crc=~crc;

    uint8_t h[STATE_HEADER_SIZE]={0};
    memcpy(h,"SCSS",4);
    put32(h+4,STATE_VERSION);
    put32(h+8,(uint32_t)sizeof(SCS));
    put32(h+12,OFF_PRG); put32(h+16,OFF_CHR); put32(h+20,OFF_TAPE); put32(h+24,OFF_SUFFIX);
    put32(h+28,prg_len); put32(h+32,chr_len); put32(h+36,tape_len);
    put32(h+40,(uint32_t)total); put32(h+44,crc);

    size_t path_len=strlen(path);
    char *tmp=malloc(path_len+16);
    if (!tmp) return 0;
    snprintf(tmp,path_len+16,"%s.tmp.XXXXXX",path);
    int fd=mkstemp(tmp);
    if (fd<0) { free(tmp); return 0; }
    FILE *f=fdopen(fd,"wb");
    if (!f) { close(fd); unlink(tmp); free(tmp); return 0; }
    int ok=write_part(f,h,sizeof h)
        && write_part(f,m,prefix)
        && write_part(f,m->prg,prg_len)
        && write_part(f,m->chr,chr_len)
        && write_part(f,m->tape,tape_len)
        && write_part(f,(const uint8_t *)m+OFF_SUFFIX,suffix);
    if (ok) ok=fflush(f)==0 && fsync(fileno(f))==0;
    if (fclose(f)!=0) ok=0;
    if (ok && rename(tmp,path)!=0) ok=0;
    if (!ok) unlink(tmp);
    free(tmp);
    return ok;
}

int state_load(SCS *m, const char *path) {
    if (!m || !path || !*path) return 0;
    FILE *f=fopen(path,"rb");
    if (!f) return 0;
    uint8_t h[STATE_HEADER_SIZE];
    if (fread(h,1,sizeof h,f)!=sizeof h || memcmp(h,"SCSS",4) || get32(h+4)!=STATE_VERSION
        || get32(h+8)!=sizeof(SCS) || get32(h+12)!=OFF_PRG || get32(h+16)!=OFF_CHR
        || get32(h+20)!=OFF_TAPE || get32(h+24)!=OFF_SUFFIX) {
        fclose(f); return 0;
    }
    uint32_t prg_len=get32(h+28),chr_len=get32(h+32),tape_len=get32(h+36),payload_len=get32(h+40);
    uint32_t prefix=OFF_PRG,suffix=(uint32_t)sizeof(SCS)-OFF_SUFFIX;
    uint64_t expected=(uint64_t)prefix+prg_len+chr_len+tape_len+suffix;
    if (prg_len>SIZE_PRG || chr_len>SIZE_CHR || tape_len>SIZE_TAPE || expected!=payload_len) {
        fclose(f); return 0;
    }
    uint8_t *payload=malloc(payload_len?payload_len:1);
    if (!payload) { fclose(f); return 0; }
    int ok=fread(payload,1,payload_len,f)==payload_len && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!ok || ~crc_update(~0u,payload,payload_len)!=get32(h+44)) { free(payload); return 0; }

    SCS *next=calloc(1,sizeof *next);
    if (!next) { free(payload); return 0; }
    size_t at=0;
    memcpy(next,payload,prefix); at+=prefix;
    if (next->prgsize>SIZE_PRG || next->chrsize!=chr_len
        || (next->mapper && next->prgsize!=prg_len) || (!next->mapper && prg_len!=0)
        || (next->vsize!=8192 && next->vsize!=16384 && next->vsize!=32768 && next->vsize!=65536)
        || next->mapper>5 || next->min_vram>64 || next->chrsize>SIZE_CHR) {
        free(next); free(payload); return 0;
    }
    memcpy(next->prg,payload+at,prg_len); at+=prg_len;
    memcpy(next->chr,payload+at,chr_len); at+=chr_len;
    memcpy(next->tape,payload+at,tape_len); at+=tape_len;
    memcpy((uint8_t *)next+OFF_SUFFIX,payload+at,suffix);
    free(payload);

    if (next->tsize!=tape_len || next->tsize>SIZE_TAPE || next->tpos>SIZE_TAPE || next->mode_error>1
        || next->r[0]>=20 || modebytes(next->r[0])>next->vsize
        || (next->min_vram && next->min_vram!=8 && next->min_vram!=16 && next->min_vram!=32 && next->min_vram!=64)
        || (next->min_vram && next->vsize<next->min_vram*1024u)
        || (next->chrsize && next->r[0x15] >= (next->chrsize+16383u)/16384u)
        || (!next->chrsize && next->r[0x15]!=0)) {
        free(next); return 0;
    }
    *m=*next;
    free(next);
    return 1;
}
