.include "../scs.inc"
.org $C000
reset:
    LDA #1
    STA SCREEN
    LDX #0
loop:
    LDA TAPE_STATUS
    AND #4
    BEQ read
    LDA message,X
    BEQ stop
    STA TAPE_DATA
    INX
    BRA loop
read:
    LDY #0
next:
    LDA TAPE_STATUS
    AND #2
    BEQ stop
    LDA TAPE_DATA
    STA $2000,Y
    LDA #$E0
    STA $2001,Y
    INY
    INY
    INY
    INY
    BNE next
stop:
    STP
message:
    .text "SAKURIEL TAPE TEST"
    .byte 0
.org $FFFA
.word reset,reset,reset
