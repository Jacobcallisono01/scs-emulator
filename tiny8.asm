; 8 KiB mapperless example.
.include "rscs.inc"
.org $E000
reset:
    SEI
    CLD
    LDA #0
    STA SCREEN
    LDA #'T'
    STA $2000
    LDA #$B1
    STA $2001
    LDA #'e'
    STA $2004
    LDA #$B2
    STA $2005
    LDA #'s'
    STA $2008
    LDA #$B3
    STA $2009
    LDA #'t'
    STA $200C
    LDA #$B4
    STA $200D
    LDA #$20
    STA $2010
    LDA #$B0
    STA $2011
    LDA #'m'
    STA $2014
    LDA #$B5
    STA $2015
    LDA #'e'
    STA $2018
    LDA #$B6
    STA $2019
    LDA #'!'
    STA $201C
    LDA #$B7
    STA $201D
    LDA #$02
    STA $2100
    LDA #$B0
    STA $2101
    LDA #$30
    STA $2102
    LDA #$5A
    STA $10
    STP
.org $FFFA
.word reset,reset,reset
