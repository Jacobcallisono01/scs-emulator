.include "../scs.inc"
.org $C000
reset:
    SEI
    CLD
    LDA #1
    STA SCREEN
    LDX #0
    LDY #0
loop:
    LDA text,X
    BEQ ready
    STA $2000,Y
    LDA #$E2
    STA $2001,Y
    LDA #0
    STA $2002,Y
    LDA #2
    STA $2003,Y
    INY
    INY
    INY
    INY
    INX
    BRA loop
ready:
    STP
text:
    .text "HELLO FROM THE SCS!"
    .byte 0
.org $FFFA
.word reset,reset,reset
