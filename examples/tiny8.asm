; 8 KiB mapperless example.
.include "../scs.inc"
.org $E000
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
