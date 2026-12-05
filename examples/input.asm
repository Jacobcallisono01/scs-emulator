.include "../scs.inc"
.org $C000
reset:
    LDA #1
    STA SCREEN
    LDA #$E0
    STA $2001
    STA $2005
    STA $2009
    STA $200D
    LDA #'K'
    STA $2000
loop:
    LDA KEY_READY
    BEQ mouse
    LDA KEY
    STA $2004
mouse:
    LDA MOUSE_X
    STA $2008
    LDA MOUSE_Y
    STA $200C
    LDA #$E0
    ORA MOUSE_BUTTONS
    STA $200D
    STA WSYNC
    BRA loop
.org $FFFA
.word reset,reset,reset
