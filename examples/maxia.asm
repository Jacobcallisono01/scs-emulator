.include "../scs.inc"
.org $C000
reset:
    LDA #6
    STA SCREEN
    LDA #$C2
    STA BITMAP_PALETTE+1
    LDX #0
copy:
    LDA vertices,X
    STA MAXIA_VERTEX0,X
    INX
    CPX #10
    BNE copy
    LDA #2
    STA MAXIA_COMMAND
wait:
    LDA MAXIA_STATUS
    BMI wait
    STP
vertices:
    .byte 10,10,20,110,20,20,65,90,20,1
.org $FFFA
.word reset,reset,reset
