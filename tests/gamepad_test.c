#include "gamepad.h"
#include <stdio.h>

static int check(const char *name, int ok) {
    if (!ok) { fprintf(stderr, "FAIL: %s\n", name); return 1; }
    printf("PASS: %s\n", name);
    return 0;
}

int main(void) {
    int failed = 0;
    SCSGamepadLogical p = {0};
    uint8_t bits = 0, heart = 0;

    p.a = 1; p.b = 1;
    scs_gamepad_encode(&p, 0, &bits, &heart);
    failed |= check("physical A and B map to SCS A/B", bits == 0x30 && heart == 0);

    p = (SCSGamepadLogical){.up=1,.down=1,.left=1,.right=1,
                           .a=1,.b=1,.start=1,.select=1,.x=1};
    scs_gamepad_encode(&p, 0, &bits, &heart);
    failed |= check("D-pad, A/B, Start/Select and X-heart map to their SCS inputs",
                    bits == 0xff && heart == 1);

    scs_gamepad_encode(&p, 1, &bits, &heart);
    failed |= check("player-two X does not assert the player-one heart register",
                    bits == 0xff && heart == 0);

    p = (SCSGamepadLogical){.start=1,.select=1};
    scs_gamepad_encode(&p, 0, &bits, &heart);
    failed |= check("Start and Select retain distinct SCS bits", bits == 0xc0);

    return failed ? 1 : 0;
}
