#define _POSIX_C_SOURCE 200809L
#include "scs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static SCS machine;
int main(void) {
    char path[]="/tmp/scs-state-test-XXXXXX";
    int fd=mkstemp(path);
    if(fd<0) return 1;
    close(fd);

    init(&machine);
    machine.vsize=8192;
    machine.cart=1; machine.mapper=1; machine.prgsize=16384; machine.chrsize=32768;
    machine.min_vram=8; machine.r[0]=3; machine.r[0x15]=1;
    machine.pc=0x9234; machine.a=0x31; machine.x=0x42; machine.y=0x53;
    machine.ram[0x123]=0xa5; machine.vram[0x1234]=0x5a;
    machine.prg[0]=0x11; machine.prg[16383]=0x22; machine.rom[321]=0x9c;
    machine.chr[0]=0x33; machine.chr[32767]=0x44;
    machine.tape[0]=0x55; machine.tape[1]=0x66; machine.tape[2]=0x77;
    machine.tsize=3; machine.tpos=2; machine.tmounted=1; machine.trecord=1; machine.tdirty=1;
    machine.sas.reg[0]=0x78; machine.sas.phase[3]=4321; machine.frames=1234;
    machine.depth[100]=17; machine.pix[200]=0x12345678;

    if(!state_save(&machine,path)) { unlink(path); return 2; }
    machine.pc=0; machine.a=0; machine.ram[0x123]=0; machine.vram[0x1234]=0;
    machine.prg[0]=0; machine.chr[0]=0; machine.rom[321]=0; machine.tape[0]=0; machine.sas.reg[0]=0;
    machine.tsize=0; machine.frames=0; machine.depth[100]=0; machine.pix[200]=0;
    if(!state_load(&machine,path)) { unlink(path); return 3; }
    if(machine.pc!=0x9234 || machine.a!=0x31 || machine.x!=0x42 || machine.y!=0x53
       || machine.ram[0x123]!=0xa5 || machine.vram[0x1234]!=0x5a
       || machine.prg[0]!=0x11 || machine.prg[16383]!=0x22 || machine.rom[321]!=0x9c
       || machine.chr[0]!=0x33 || machine.chr[32767]!=0x44
       || machine.tsize!=3 || machine.tpos!=2 || machine.tape[0]!=0x55 || machine.tape[2]!=0x77
       || machine.sas.reg[0]!=0x78 || machine.sas.phase[3]!=4321 || machine.frames!=1234
       || machine.depth[100]!=17 || machine.pix[200]!=0x12345678) { unlink(path); return 4; }

    FILE *f=fopen(path,"r+b");
    if(!f) { unlink(path); return 5; }
    if(fseek(f,-1,SEEK_END)!=0) { fclose(f); unlink(path); return 6; }
    int c=fgetc(f);
    if(c==EOF || fseek(f,-1,SEEK_END)!=0 || fputc(c^0x80,f)==EOF) { fclose(f); unlink(path); return 7; }
    fclose(f);
    uint16_t before=machine.pc;
    if(state_load(&machine,path) || machine.pc!=before) { unlink(path); return 8; }
    unlink(path);

    /* Mapperless cartridges execute from the raw-ROM window, not PRG banks. */
    init(&machine);
    machine.vsize=8192; machine.mapper=0; machine.prgsize=0; machine.chrsize=0;
    machine.rom[0x1234]=0x6d;
    if(!state_save(&machine,path)) { unlink(path); return 9; }
    machine.rom[0x1234]=0;
    if(!state_load(&machine,path) || machine.rom[0x1234]!=0x6d || machine.mapper!=0) {
        unlink(path); return 10;
    }
    unlink(path);
    puts("PASS: save-state round trip, CPU/RAM/VRAM, mapper PRG/CHR, raw ROM, tape, SAS, video/raster state and CRC rejection");
    return 0;
}
