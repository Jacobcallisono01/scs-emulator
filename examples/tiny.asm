; 2 KiB mapperless example; can also be packaged in 4 or 8 KiB.
.include "../scs.inc"
.org $F800
reset:
    SEI
    CLD
    LDA #1
    STA SCREEN
    LDA #'T'
    STA $2000
    LDA #$E0
    STA $2001
    LDA #$5A
    STA $10
    STP
.org $FFFA
.word reset,reset,reset
