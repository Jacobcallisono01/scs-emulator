#include "scs.h"
#include <stdio.h>
#include <string.h>

static SCS machine;
static int read_exact(const char *path, unsigned char *out, size_t n) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int ok = fread(out, 1, n, f) == n;
    fclose(f);
    return ok;
}
int main(void) {
    unsigned char pixels[6400], palette_data[16];
    init(&machine);
    if (!loadrom(&machine, "examples/image_mode6.scs")) {
        puts("FAIL: could not load image example cartridge"); return 1;
    }
    for (unsigned i=0; i<500000 && !machine.halt; ++i) step(&machine);
    if (!machine.halt || machine.r[0] != 6) {
        printf("FAIL: cartridge did not finish in Mode 6 (halt=%u mode=%u PC=%04X)\n",
               machine.halt, machine.r[0], machine.pc); return 2;
    }
    if (!read_exact("examples/jacobcallisono-logo-mode6.bin", pixels, sizeof pixels)) {
        puts("FAIL: missing raw image data"); return 3;
    }
    if (memcmp(machine.vram, pixels, sizeof pixels)) {
        puts("FAIL: VRAM image bytes differ from converted asset"); return 4;
    }
    if (!read_exact("examples/jacobcallisono-logo-mode6.pal", palette_data, sizeof palette_data)) {
        puts("FAIL: missing image palette"); return 5;
    }
    for (unsigned i=0; i<sizeof palette_data; ++i) {
        if (machine.r[0x30+i] != palette_data[i]) {
            printf("FAIL: bitmap palette mismatch at entry %u\n", i); return 6;
        }
    }
    puts("PASS: Mode 6 image cartridge boots, loads 6400 image bytes and 16 palette entries, then halts");
    return 0;
}
