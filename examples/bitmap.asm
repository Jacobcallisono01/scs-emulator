.include "../scs.inc"
.org $F800
reset:
    SEI
    CLD
    LDA #6
    STA SCREEN
    LDA #$E0
    STA BITMAP_PALETTE+1
    LDA #$9A
    STA BITMAP_PALETTE+2
    LDA #$12
    LDX #0
fill:
    STA $2000,X
    INX
    BNE fill
    STP
.org $FFFA
.word reset,reset,reset
