; Six-channel SAS demonstration, using 8 KiB VRAM and a 2 KiB cart.
.include "../scs.inc"
.org $F800
reset:
    SEI
    CLD
    LDA #1
    STA SCREEN
    LDA #'S'
    STA $2000
    LDA #$E0
    STA $2001
    LDX #0
init_sound:
    STX SAS_INDEX
    LDA sound,X
    STA SAS_DATA
    INX
    CPX #25
    BNE init_sound
    LDA #SAS_DPCM_CONTROL
    STA SAS_INDEX
    LDA #3
    STA SAS_DATA
    LDA #SAS_DPCM_FIFO
    STA SAS_INDEX
feed:
    LDA SAS_FREE
    BEQ feed
    LDA #$E4
    STA SAS_DATA
    BRA feed
sound:
    ; freq low, high, volume, control (enable + duty)
    .byte <440,>440,6,5
    .byte <550,>550,4,3
    .byte <660,>660,3,7
    .byte <220,>220,5,1
    .byte <1200,>1200,1,1
    ; DPCM rate, step, initial, volume
    .byte <8000,>8000,4,128,3
.org $FFFA
.word reset,reset,reset
